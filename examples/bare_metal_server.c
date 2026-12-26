/*
 * examples/bare_metal_server.c
 *
 * Bare-metal RTU server example for modlet.
 *
 * This example demonstrates integrating modlet with a bare-metal UART driver
 * using idle-line frame detection. It uses only the core modlet API
 * (libmodlet.a): RTU framing, PDU codecs, CRC-16, and the server dispatcher.
 * No POSIX headers (termios, sys/socket, etc.) are used, so the example
 * cross-compiles for ARM Cortex-M targets with arm-none-eabi-gcc.
 *
 * The UART layer is a thin abstraction (function pointers) that the
 * implementer maps to the target's real UART registers, interrupt handler,
 * and optional DMA. Replace the stub implementations below with hardware
 * accessors for your MCU.
 *
 * Integration pattern:
 *
 *   1. UART ISR (or DMA) pushes received bytes into an RX ring buffer.
 *   2. The main loop drains the ring buffer and, when the line has been idle
 *      for at least 3.5 character times at the configured baud rate, treats
 *      the buffered bytes as one complete RTU frame.
 *   3. The frame is decoded with modlet_rtu_adu_decode(), processed with
 *      modlet_server_process(), and the reply is encoded with
 *      modlet_rtu_adu_encode() then transmitted byte by byte over the UART.
 *
 * Build (host, for compile checking):
 *
 *   cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
 *   cmake --build build --target modlet_example_bare_metal_server
 *
 * Build (ARM Cortex-M0+ cross-compile, compile only):
 *
 *   arm-none-eabi-gcc -std=c99 -Wall -Wextra -Wpedantic -Werror \
 *     -mcpu=cortex-m0plus -mthumb \
 *     -DMODLET_ENABLE_RTU=1 -DMODLET_ENABLE_SERVER=1 \
 *     -I include -c examples/bare_metal_server.c -o /dev/null
 *
 * Target assumptions:
 *   - A monotonic millisecond clock is available.
 *   - The UART can generate an interrupt (or DMA completion) per received byte.
 *   - The main loop runs frequently enough to service the RX ring buffer
 *     before it overflows.
 *   - RTU frame gap: 3.5 character times at the configured baud rate,
 *     clamped to a minimum of 2 ms (same as the POSIX serial port).
 */

#include "modlet/modlet.h"

#include <stddef.h>

/* ==================================================================== */
/* UART driver abstraction                                              */
/* ==================================================================== */

/*
 * Function-pointer interface so the implementer can plug in the target's
 * real UART driver. All fields are optional; a NULL pointer means "no-op".
 *
 * To port to a real MCU, implement these functions against the chip's UART
 * registers and assign them to a bare_metal_uart_t instance:
 *
 *   init(baud_rate): Configure baud rate, 8N1 framing, enable RX interrupt.
 *                    Called once at startup before the main loop.
 *
 *   write_byte(byte): Transmit one byte over UART. Block until the UART
 *                     transmitter is ready, write the byte, and return.
 *                     Used to send the modlet reply frame.
 *
 *   read_byte(byte): Non-blocking read of one received byte. Return 1 if a
 *                    byte was available and stored at *byte, 0 if none.
 *                    Called from the main loop to drain the UART after ISR
 *                    shadow-copy or directly from ISR context.
 *
 *   now_ms(): Return a monotonic millisecond timestamp. Used for RTU idle-line
 *             gap timing (3.5 character times). Wrap-around is handled by
 *             unsigned arithmetic in the caller.
 */
typedef struct bare_metal_uart {
    void (*init)(uint32_t baud_rate);
    void (*write_byte)(uint8_t byte);
    int  (*read_byte)(uint8_t *byte); /* 1 = a byte was read, 0 = none available */
    uint32_t  (*now_ms)(void);        /* monotonic millisecond clock */
} bare_metal_uart_t;

/*
 * Stub UART: does nothing. Useful for compile checking without hardware.
 * Each stub returns a neutral value so the example compiles and links on a
 * host but performs no real I/O. Replace with real hardware accessors.
 */
static void stub_uart_init(uint32_t baud_rate) {
    (void)baud_rate; /* no hardware to configure in the stub */
}

static void stub_uart_write_byte(uint8_t byte) {
    (void)byte; /* no UART transmitter in the stub */
}

static int stub_uart_read_byte(uint8_t *byte) {
    (void)byte; /* no UART receiver in the stub */
    return 0;
}

static uint32_t stub_uart_now_ms(void) {
    return 0u; /* stub clock always returns 0; real MCUs must provide monotonic time */
}

static const bare_metal_uart_t stub_uart = {
    stub_uart_init,
    stub_uart_write_byte,
    stub_uart_read_byte,
    stub_uart_now_ms,
};

/* ==================================================================== */
/* RX ring buffer                                                       */
/* ==================================================================== */

/*
 * The UART ISR writes received bytes into the ring buffer at rx_head; the
 * main loop reads them from rx_tail. Both indices are volatile because they
 * are shared between interrupt context (ISR) and main context.
 *
 * Ring buffer contract:
 *   - rx_head is the write index (ISR only).
 *   - rx_tail is the read index (main loop only).
 *   - The buffer is full when (head + 1) % size == tail; one slot is left
 *     unused to distinguish full from empty.
 *   - Overflow is flagged (rx_overflow) when the ISR cannot push a byte
 *     because the buffer is full; the main loop should reset framing state
 *     when this happens.
 */
#define BARE_METAL_RX_RING_SIZE 256u

static volatile uint8_t  rx_ring[BARE_METAL_RX_RING_SIZE];
static volatile uint16_t rx_head; /* ISR writes here */
static volatile uint16_t rx_tail; /* main loop reads here */
static volatile int rx_overflow; /* set if ring buffer overflowed */

static void rx_ring_init(void) {
    rx_head = 0;
    rx_tail = 0;
    rx_overflow = 0;
}

/*
 * Called from UART ISR (or DMA interrupt context). Pushes one received byte
 * into the ring buffer. If the buffer is full, sets rx_overflow instead of
 * overwriting unread data.
 *
 * ISR safety note: This function touches only rx_head and rx_ring[rx_head],
 * which the main loop never writes, so no atomic section is needed for the
 * push itself. rx_overflow is also ISR-only write / main-loop-only read.
 */
static void rx_ring_push(uint8_t byte) {
    uint16_t next = (uint16_t)((rx_head + 1u) % BARE_METAL_RX_RING_SIZE);

    if (next != rx_tail) {
        rx_ring[rx_head] = byte;
        rx_head = next;
    } else {
        rx_overflow = 1;
    }
}

/*
 * Called from main loop. Pops one received byte from the ring buffer.
 * Returns 1 if a byte was stored at *byte, 0 if the buffer is empty.
 *
 * Main-loop safety note: This function touches only rx_tail and
 * rx_ring[rx_tail], which the ISR never writes, so no atomic section is
 * needed for the pop itself.
 */
static int rx_ring_pop(uint8_t *byte) {
    if (rx_tail == rx_head) {
        return 0;
    }
    *byte = rx_ring[rx_tail];
    rx_tail = (uint16_t)((rx_tail + 1u) % BARE_METAL_RX_RING_SIZE);
    return 1;
}

static uint16_t rx_ring_count(void) {
    return (uint16_t)((rx_head + BARE_METAL_RX_RING_SIZE - rx_tail) %
                 BARE_METAL_RX_RING_SIZE);
}

/* ==================================================================== */
/* RTU idle-line frame gap                                              */
/* ==================================================================== */

/*
 * RTU frame boundaries are determined by silence on the line, not by a
 * length field. Per the Modbus serial specification, a new frame begins
 * after the line has been idle for at least 3.5 character times. With
 * 8N1 framing (1 start + 8 data + 1 stop = 10 bits... actually 11 bits
 * counting the stop bit as 2 on some UARTs), 3.5 characters at 11 bits
 * per character is 38.5 bit times.
 *
 * The formula below computes 38500 / baud (bit times * 1000 / baud),
 * clamped to a minimum of 2 ms so that very high baud rates still allow
 * a measurable idle gap. This matches the POSIX serial port's gap
 * calculation (see src/port_posix.c).
 */
#define BARE_METAL_RTU_BITS 38500u

static uint32_t bare_metal_rtu_gap_ms(uint32_t baud) {
    uint32_t gap = (BARE_METAL_RTU_BITS + baud - 1u) / baud;

    return gap < 2u ? 2u : gap;
}

/* ==================================================================== */
/* Server demo data and callbacks                                       */
/* ==================================================================== */

/*
 * Demo data tables. These hold the values exposed to Modbus clients. A real
 * implementation would back these with actual device registers or memory.
 */
#define BARE_METAL_DEMO_POINTS 16u

static uint16_t demo_holding[BARE_METAL_DEMO_POINTS];
static uint16_t demo_input[BARE_METAL_DEMO_POINTS];

/*
 * Copies a range of 16-bit registers from a source table into an output
 * array. Returns MODLET_ERR_ADDRESS if start or quantity is out of range.
 */
static modlet_err_t copy_u16_array(const uint16_t *source, uint16_t start, uint16_t quantity,
                                   uint16_t *registers) {
    uint16_t i;

    if (start > BARE_METAL_DEMO_POINTS ||
        quantity > BARE_METAL_DEMO_POINTS - start) {
        return MODLET_ERR_ADDRESS;
    }
    for (i = 0; i < quantity; i++) {
        registers[i] = source[start + i];
    }
    return MODLET_OK;
}

/*
 * Server callback implementations. Each matches the corresponding
 * modlet_server_*_fn signature declared in include/modlet/modlet.h. The
 * stubs below return MODLET_OK without doing any real I/O; an implementer
 * replaces them with reads/writes to the target's registers, memory, or
 * I/O points.
 *
 * The (void) casts silence -Werror=unused-parameter for parameters that the
 * stub does not yet use; real implementations will reference them.
 */
static modlet_err_t read_coils_cb(void *ctx, uint16_t start, uint16_t quantity, uint8_t *bits) {
    (void)ctx;            /* application context, not used by stub */
    (void)start;          /* starting coil address */
    (void)quantity;       /* number of coils to read */
    (void)bits;           /* output buffer for packed coil values (LSB first) */
    return MODLET_OK;     /* implementer fills bits[0..quantity-1] */
}

static modlet_err_t read_discrete_inputs_cb(void *ctx, uint16_t start, uint16_t quantity,
                                            uint8_t *bits) {
    (void)ctx;
    (void)start;
    (void)quantity;
    (void)bits;
    return MODLET_OK;
}

static modlet_err_t read_holding_registers_cb(void *ctx, uint16_t start, uint16_t quantity,
                                              uint16_t *registers) {
    (void)ctx;
    return copy_u16_array(demo_holding, start, quantity, registers);
}

static modlet_err_t read_input_registers_cb(void *ctx, uint16_t start, uint16_t quantity,
                                            uint16_t *registers) {
    (void)ctx;
    return copy_u16_array(demo_input, start, quantity, registers);
}

static modlet_err_t write_single_coil_cb(void *ctx, uint16_t address, uint16_t value) {
    (void)ctx;            /* application context, not used by stub */
    (void)address;        /* coil address to write */
    (void)value;          /* MODLET_COIL_OFF or MODLET_COIL_ON */
    return MODLET_OK;
}

static modlet_err_t write_single_register_cb(void *ctx, uint16_t address, uint16_t value) {
    (void)ctx;
    (void)address;        /* holding register address */
    (void)value;          /* 16-bit value to write */
    return MODLET_OK;
}

static modlet_err_t write_multiple_coils_cb(void *ctx, uint16_t start, uint16_t quantity,
                                            const uint8_t *values) {
    (void)ctx;
    (void)start;          /* starting coil address */
    (void)quantity;       /* number of coils to write */
    (void)values;         /* packed coil values (LSB first) */
    return MODLET_OK;
}

static modlet_err_t write_multiple_registers_cb(void *ctx, uint16_t start,
                                                uint16_t quantity, const uint16_t *values) {
    (void)ctx;
    (void)start;          /* starting holding register address */
    (void)quantity;       /* number of registers to write */
    (void)values;         /* register values to write */
    return MODLET_OK;
}

/*
 * Server callback table. Wired to modlet_server_init(). NULL entries
 * (read_file_record, write_file_record, device_id) mean those function
 * codes are not supported and the server will return exception 01
 * (illegal function) for them.
 */
static const modlet_server_callbacks_t demo_callbacks = {
    NULL,                                  /* ctx */
    read_coils_cb,
    read_discrete_inputs_cb,
    read_holding_registers_cb,
    read_input_registers_cb,
    write_single_coil_cb,
    write_single_register_cb,
    write_multiple_coils_cb,
    write_multiple_registers_cb,
    NULL,                                  /* read_file_record  (FC 14) */
    NULL,                                  /* write_file_record (FC 15) */
    NULL,                                  /* device_id         (FC 2B/0E) */
};

/* ==================================================================== */
/* Main loop                                                            */
/* ==================================================================== */

int main(void) {
    modlet_server_t server;
    uint32_t             baud = 115200u;
    uint32_t             gap_ms;
    uint8_t              frame[MODLET_MAX_RTU_ADU];
    size_t           rx_len = 0;
    uint32_t             frame_start_ms = 0u;
    int             frame_in_progress = 0;
    uint8_t              tx_buf[MODLET_MAX_RTU_ADU];
    size_t           tx_len = 0;
    size_t           i;

    /*
     * Step 1: Initialize the UART driver at the configured baud rate.
     * The stub does nothing; a real port programs the UART baud register,
     * sets 8N1 framing, enables the RX interrupt, and enables the
     * transmitter.
     */
    stub_uart.init(baud);

    /*
     * Step 2: Compute the RTU idle-line gap for this baud rate. This is
     * the silence period after which a received RTU frame is considered
     * complete.
     */
    gap_ms = bare_metal_rtu_gap_ms(baud);

    /*
     * Step 3: Reset the RX ring buffer state.
     */
    rx_ring_init();

    /*
     * Step 4: Initialize the modlet server with the demo callbacks.
     * The server context is caller-owned and lives on the stack here.
     */
    (void)modlet_server_init(&server, &demo_callbacks);

    /*
     * Step 5: Main loop. Runs forever:
     *   a) Drain the UART into the RX ring buffer.
     *   b) Assemble bytes into a candidate RTU frame.
     *   c) When the line has been idle for gap_ms, treat the buffered
     *      bytes as a complete frame: decode, process, and reply.
     *   d) Handle ring buffer overflow by aborting the current frame.
     */
    for (;;) {
        uint32_t now;

        /* --- Drain UART into RX ring buffer (from ISR shadow copy) --- */
        {
            uint8_t byte;
            while (stub_uart.read_byte(&byte)) {
                rx_ring_push(byte);
            }
        }

        now = stub_uart.now_ms();

        /* --- Assemble frames from the ring buffer --- */
        while (rx_ring_count() > 0u) {
            uint8_t byte;

            /*
             * Start a new frame when we pop the first byte after an idle
             * line. Record the time so we can detect the end-of-frame gap.
             */
            if (!frame_in_progress) {
                frame_in_progress = 1;
                frame_start_ms = now;
                rx_len = 0;
            }

            /*
             * Append the byte to the frame buffer. Frames longer than
             * MODLET_MAX_RTU_ADU (256 bytes) are truncated: extra bytes
             * are dropped and the frame will fail CRC, which is the
             * correct behavior for an oversized/modbus-illegal frame.
             */
            if (rx_ring_pop(&byte)) {
                if (rx_len < sizeof(frame)) {
                    frame[rx_len++] = byte;
                }
                /*
                 * Reset the idle timer on every byte received. The frame
                 * is complete only when no byte arrives for gap_ms.
                 */
                frame_start_ms = now;
            }
        }

        /*
         * --- If the line has been idle for the RTU gap, we have a frame ---
         *
         * The idle condition is: a frame is in progress, at least one byte
         * was received, and (now - frame_start_ms) >= gap_ms. Because now
         * and frame_start_ms are both unsigned and wraparound-safe, this
         * comparison works correctly across millisecond clock rollover.
         */
        if (frame_in_progress && rx_len > 0u &&
            (uint32_t)(now - frame_start_ms) >= gap_ms) {

            modlet_rtu_adu_t adu;
            uint8_t               response[MODLET_MAX_RTU_ADU];
            size_t            response_len = 0;

            /*
             * Step A: Decode the raw bytes into an RTU ADU. This validates
             * the minimum length (4 bytes), maximum length (256 bytes),
             * and CRC-16. On success, adu.unit holds the unit address and
             * adu.pdu is a view of the PDU inside the frame buffer.
             */
            if (modlet_rtu_adu_decode(frame, rx_len, &adu) == MODLET_OK) {
                /*
                 * Step B: Process the PDU through the modlet server
                 * dispatcher. The server decodes the function code,
                 * validates quantity/address, invokes the appropriate
                 * callback, and encodes the normal or exception response
                 * PDU into response[].
                 */
                if (modlet_server_process(&server, &adu.pdu, response,
                                          sizeof(response), &response_len) ==
                    MODLET_OK) {
                    /*
                     * Step C: Encode the reply as a complete RTU ADU
                     * (unit + PDU + CRC) and transmit it byte by byte.
                     */
                    if (modlet_rtu_adu_encode(
                            adu.unit, &(modlet_pdu_t){response, response_len},
                            tx_buf, sizeof(tx_buf), &tx_len) == MODLET_OK) {
                        for (i = 0; i < tx_len; i++) {
                            stub_uart.write_byte(tx_buf[i]);
                        }
                    }
                }
            }

            /*
             * Frame is fully processed (or discarded on error). Reset
             * framing state so the next received byte starts a new frame.
             */
            frame_in_progress = 0;
            rx_len = 0;
        }

        /* --- Handle ring buffer overflow --- */
        /*
         * If the ISR could not keep up and the ring buffer overflowed,
         * abort any partially received frame and reset. The next byte
         * starts a fresh frame.
         */
        if (rx_overflow) {
            frame_in_progress = 0;
            rx_len = 0;
            rx_overflow = 0;
        }
    }

    return 0;
}
