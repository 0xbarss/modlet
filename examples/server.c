#define _POSIX_C_SOURCE 200809L

#include "modlet/modlet.h"

#include "example_utils.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define DEMO_UNIT 1u
#define DEMO_POINTS 16u
#define DEMO_IDLE_MS 5000u

typedef struct demo_data {
    uint8_t coils[DEMO_POINTS];
    uint8_t discrete[DEMO_POINTS];
    uint16_t holding[DEMO_POINTS];
    uint16_t input[DEMO_POINTS];
    uint16_t file_records[DEMO_POINTS];
} demo_data_t;

#if MODLET_ENABLE_DEVICE_ID
static const uint8_t demo_vendor[] = "modlet";
static const uint8_t demo_product[] = "modlet-demo";
static const uint8_t demo_revision[] = "0.2.0";
static const uint8_t demo_url[] = "https://example.com/modlet";
static const uint8_t demo_name[] = "modlet example server";
static const uint8_t demo_model[] = "demo";
static const uint8_t demo_app[] = "modlet";
static const modlet_device_id_object_t demo_device_objects[] = {
    {MODLET_DEVID_VENDOR_NAME, 6u, demo_vendor},
    {MODLET_DEVID_PRODUCT_CODE, 11u, demo_product},
    {MODLET_DEVID_MAJOR_MINOR_REVISION, 5u, demo_revision},
    {MODLET_DEVID_VENDOR_URL, 26u, demo_url},
    {MODLET_DEVID_PRODUCT_NAME, 21u, demo_name},
    {MODLET_DEVID_MODEL_NAME, 4u, demo_model},
    {MODLET_DEVID_USER_APPLICATION_NAME, 6u, demo_app},
};
static const modlet_device_id_t demo_device_id = {
    demo_device_objects, (uint8_t)(sizeof(demo_device_objects) / sizeof(demo_device_objects[0])),
    MODLET_DEVID_EXTENDED};
#endif

static void sleep_ms(long ms) {
    struct timespec ts;

    ts.tv_sec = ms / 1000;
    ts.tv_nsec = (ms % 1000) * 1000000L;
    nanosleep(&ts, NULL);
}

static int fail(const char *message) {
    fprintf(stderr, "server: %s\n", message);
    return 1;
}

static modlet_err_t copy_registers(const uint16_t *source, uint16_t start, uint16_t quantity,
                                   uint16_t *registers) {
    uint16_t i;

    if (start > DEMO_POINTS || quantity > DEMO_POINTS - start) {
        return MODLET_ERR_ADDRESS;
    }
    for (i = 0; i < quantity; i++) {
        registers[i] = source[start + i];
    }
    return MODLET_OK;
}

static modlet_err_t copy_bits(const uint8_t *source, uint16_t start, uint16_t quantity,
                              uint8_t *bits) {
    uint16_t i;

    if (start > DEMO_POINTS || quantity > DEMO_POINTS - start) {
        return MODLET_ERR_ADDRESS;
    }
    memset(bits, 0, (quantity + 7u) / 8u);
    for (i = 0; i < quantity; i++) {
        if (source[start + i]) {
            bits[i / 8u] |= (uint8_t)(1u << (i % 8u));
        }
    }
    return MODLET_OK;
}

static modlet_err_t read_coils(void *ctx, uint16_t start, uint16_t quantity, uint8_t *bits) {
    return copy_bits(((demo_data_t *)ctx)->coils, start, quantity, bits);
}

static modlet_err_t read_discrete_inputs(void *ctx, uint16_t start, uint16_t quantity,
                                         uint8_t *bits) {
    return copy_bits(((demo_data_t *)ctx)->discrete, start, quantity, bits);
}

static modlet_err_t read_holding_registers(void *ctx, uint16_t start, uint16_t quantity,
                                           uint16_t *registers) {
    return copy_registers(((demo_data_t *)ctx)->holding, start, quantity, registers);
}

static modlet_err_t read_input_registers(void *ctx, uint16_t start, uint16_t quantity,
                                         uint16_t *registers) {
    return copy_registers(((demo_data_t *)ctx)->input, start, quantity, registers);
}

static modlet_err_t write_single_coil(void *ctx, uint16_t address, uint16_t value) {
    demo_data_t *data = (demo_data_t *)ctx;

    if (address >= DEMO_POINTS) {
        return MODLET_ERR_ADDRESS;
    }
    if (value != MODLET_COIL_OFF && value != MODLET_COIL_ON) {
        return MODLET_ERR_VALUE;
    }
    data->coils[address] = value == MODLET_COIL_ON ? 1u : 0u;
    return MODLET_OK;
}

static modlet_err_t write_single_register(void *ctx, uint16_t address, uint16_t value) {
    demo_data_t *data = (demo_data_t *)ctx;

    if (address >= DEMO_POINTS) {
        return MODLET_ERR_ADDRESS;
    }
    data->holding[address] = value;
    return MODLET_OK;
}

static modlet_err_t write_multiple_coils(void *ctx, uint16_t start, uint16_t quantity,
                                         const uint8_t *values) {
    demo_data_t *data = (demo_data_t *)ctx;
    uint16_t i;

    if (start > DEMO_POINTS || quantity > DEMO_POINTS - start) {
        return MODLET_ERR_ADDRESS;
    }
    for (i = 0; i < quantity; i++) {
        data->coils[start + i] = (uint8_t)((values[i / 8u] >> (i % 8u)) & 1u);
    }
    return MODLET_OK;
}

static modlet_err_t write_multiple_registers(void *ctx, uint16_t start, uint16_t quantity,
                                             const uint16_t *values) {
    demo_data_t *data = (demo_data_t *)ctx;
    uint16_t i;

    if (start > DEMO_POINTS || quantity > DEMO_POINTS - start) {
        return MODLET_ERR_ADDRESS;
    }
    for (i = 0; i < quantity; i++) {
        data->holding[start + i] = values[i];
    }
    return MODLET_OK;
}

#if MODLET_ENABLE_FILE_RECORDS
static modlet_err_t read_file_record(void *ctx, uint16_t file_number, uint16_t record_number,
                                     uint16_t record_length, uint16_t *registers) {
    demo_data_t *data = (demo_data_t *)ctx;
    uint16_t i;

    if (file_number != 0u || record_number > DEMO_POINTS ||
        record_length > DEMO_POINTS - record_number) {
        return MODLET_ERR_ADDRESS;
    }
    for (i = 0u; i < record_length; i++) {
        registers[i] = data->file_records[record_number + i];
    }
    return MODLET_OK;
}
#endif

#if MODLET_ENABLE_FILE_RECORDS
static modlet_err_t write_file_record(void *ctx, uint16_t file_number, uint16_t record_number,
                                      uint16_t record_length, const uint16_t *registers) {
    demo_data_t *data = (demo_data_t *)ctx;
    uint16_t i;

    if (file_number != 0u || record_number > DEMO_POINTS ||
        record_length > DEMO_POINTS - record_number) {
        return MODLET_ERR_ADDRESS;
    }
    for (i = 0u; i < record_length; i++) {
        data->file_records[record_number + i] = registers[i];
    }
    return MODLET_OK;
}
#endif

static void data_init(demo_data_t *data) {
    uint16_t i;

    memset(data, 0, sizeof(*data));
    for (i = 0; i < DEMO_POINTS; i++) {
        data->coils[i] = (uint8_t)(i % 3u == 0u ? 1u : 0u);
        data->discrete[i] = (uint8_t)(i % 2u == 0u ? 1u : 0u);
        data->holding[i] = (uint16_t)(100u + i);
        data->input[i] = (uint16_t)(1000u + i);
        data->file_records[i] = (uint16_t)(2000u + i);
    }
}

static modlet_err_t server_init(modlet_server_t *server, demo_data_t *data) {
    modlet_server_callbacks_t callbacks = {0};

    callbacks.ctx = data;
    callbacks.read_coils = read_coils;
    callbacks.read_discrete_inputs = read_discrete_inputs;
    callbacks.read_holding_registers = read_holding_registers;
    callbacks.read_input_registers = read_input_registers;
    callbacks.write_single_coil = write_single_coil;
    callbacks.write_single_register = write_single_register;
    callbacks.write_multiple_coils = write_multiple_coils;
    callbacks.write_multiple_registers = write_multiple_registers;
#if MODLET_ENABLE_FILE_RECORDS
    callbacks.read_file_record = read_file_record;
    callbacks.write_file_record = write_file_record;
#endif
#if MODLET_ENABLE_DEVICE_ID
    callbacks.device_id = &demo_device_id;
#endif
    return modlet_server_init(server, &callbacks);
}

static int write_all(modlet_transport_t *transport, const uint8_t *data, size_t len) {
    size_t total = 0;
    int attempt;

    for (attempt = 0; attempt < 5000 && total < len; attempt++) {
        size_t written = 0;

        if (transport->write(transport->ctx, data + total, len - total, &written) != MODLET_OK) {
            return -1;
        }
        total += written;
        if (total < len) {
            sleep_ms(1);
        }
    }
    return total == len ? 0 : -1;
}

#if MODLET_ENABLE_TCP
static int serve_tcp(const char *host, const char *port_text) {
    modlet_posix_socket_t listener = {0};
    modlet_posix_socket_t connection = {0};
    modlet_transport_t transport;
    modlet_tcp_parser_t parser;
    modlet_server_t server;
    demo_data_t data;
    uint8_t buf[256];
    uint8_t frame[MODLET_MAX_TCP_ADU];
    uint16_t port;
    uint32_t last;
    unsigned requests = 0;

    data_init(&data);
    if (server_init(&server, &data) != MODLET_OK) {
        return fail("initialize server");
    }
    if (parse_port(port_text, &port) != 0) {
        return fail("invalid port");
    }
    if (modlet_posix_tcp_listen(&listener, host, port, NULL) != MODLET_OK) {
        return fail("listen on TCP socket");
    }
    printf("server: listening on %s:%u\n", host, (unsigned)port);
    fflush(stdout);
    if (modlet_posix_tcp_accept(&listener, &connection) != MODLET_OK) {
        return fail("accept TCP connection");
    }
    modlet_posix_socket_close(&listener);
    transport = modlet_posix_socket_transport(&connection);
    modlet_tcp_parser_init(&parser);
    last = modlet_posix_clock(NULL);

    for (;;) {
        size_t received = 0;
        size_t offset = 0;
        modlet_err_t err = transport.read(transport.ctx, buf, sizeof(buf), &received);

        if (err == MODLET_ERR_TRANSPORT) {
            break;
        }
        if (err != MODLET_OK) {
            return fail("read TCP socket");
        }
        if (received == 0u) {
            if ((uint32_t)(modlet_posix_clock(NULL) - last) >= DEMO_IDLE_MS) {
                break;
            }
            sleep_ms(1);
            continue;
        }
        last = modlet_posix_clock(NULL);

        while (offset < received) {
            size_t consumed = 0;

            err = modlet_tcp_parser_feed(&parser, buf + offset, received - offset, &consumed);
            if (err != MODLET_OK) {
                return fail("parse TCP stream");
            }
            offset += consumed;
            for (;;) {
                modlet_tcp_adu_t adu;
                size_t frame_len = 0;

                err = modlet_tcp_parser_next(&parser, &adu);
                if (err == MODLET_ERR_TRUNCATED) {
                    break;
                }
                if (err != MODLET_OK) {
                    return fail("parse TCP frame");
                }
                err = modlet_server_process_tcp_adu(&server, DEMO_UNIT, &adu, frame, sizeof(frame),
                                                    &frame_len);
                if (err == MODLET_ERR_UNIT_ID) {
                    printf("server: ignored frame for unit %u\n", (unsigned)adu.unit);
                    continue;
                }
                if (err != MODLET_OK) {
                    continue;
                }
                if (write_all(&transport, frame, frame_len) != 0) {
                    return fail("write TCP response");
                }
                requests++;
            }
        }
    }
    modlet_posix_socket_close(&connection);
    printf("server: handled %u requests over TCP\n", requests);
    return 0;
}
#endif

#if MODLET_ENABLE_RTU
static int serve_serial(const char *path, const char *baud_text) {
    modlet_posix_serial_t serial = {0};
    modlet_transport_t transport;
    modlet_server_t server;
    demo_data_t data;
    uint8_t buf[MODLET_MAX_RTU_ADU];
    uint8_t frame[MODLET_MAX_RTU_ADU];
    uint32_t baud = (uint32_t)strtoul(baud_text, NULL, 10);
    uint32_t last;
    unsigned requests = 0;

    data_init(&data);
    if (server_init(&server, &data) != MODLET_OK) {
        return fail("initialize server");
    }
    modlet_posix_serial_config_t serial_config = {
        .baud = baud,
        .parity = MODLET_SERIAL_PARITY_NONE,
        .stop_bits = MODLET_SERIAL_STOP_BITS_1,
    };
    /* RS-485 direction control examples (commented out):
     *
     *   Linux TIOCSRS485 (kernel handles direction toggling):
     *     .rs485 = MODLET_SERIAL_RS485_AUTO,
     *
     *   GPIO-driven direction toggling via callback:
     *     .rs485 = MODLET_SERIAL_RS485_MANUAL,
     *     .set_rts = my_gpio_set_rts,
     *     .set_rts_ctx = my_gpio_ctx,
     */
    if (modlet_posix_serial_open(&serial, path, &serial_config) != MODLET_OK) {
        return fail("open serial port");
    }
    transport = modlet_posix_serial_transport(&serial);
    last = modlet_posix_clock(NULL);
    printf("server: serial %s at %u baud\n", path, (unsigned)baud);
    fflush(stdout);

    /* Event-loop integration example (commented out):
     *
     *   int fd = modlet_posix_serial_fd(&serial);
     *   struct pollfd pfd = { .fd = fd, .events = POLLIN };
     *
     *   for (;;) {
     *       uint32_t now = modlet_posix_clock(NULL);
     *       uint32_t deadline_ms = modlet_client_deadline_ms(&client, now);
     *       int timeout = deadline_ms > 0 ? (int)deadline_ms : DEMO_IDLE_MS;
     *
     *       if (poll(&pfd, 1, timeout) <= 0) {
     *           continue;
     *       }
     *
     *       if (modlet_client_poll(&client) != MODLET_OK) {
     *           break;
     *       }
     *   }
     */

    for (;;) {
        size_t received = 0;
        modlet_rtu_adu_t adu;
        modlet_err_t err = transport.read(transport.ctx, buf, sizeof(buf), &received);

        if (err == MODLET_ERR_TRANSPORT) {
            break;
        }
        if (err != MODLET_OK) {
            return fail("read serial port");
        }
        if (received == 0u) {
            if ((uint32_t)(modlet_posix_clock(NULL) - last) >= DEMO_IDLE_MS) {
                break;
            }
            sleep_ms(1);
            continue;
        }
        last = modlet_posix_clock(NULL);
        if (modlet_rtu_adu_decode(buf, received, &adu) != MODLET_OK) {
            printf("server: ignored malformed RTU frame\n");
            continue;
        }
        {
            size_t frame_len = 0;

            err = modlet_server_process_rtu_adu(&server, DEMO_UNIT, &adu, frame, sizeof(frame),
                                                &frame_len);
            if (err == MODLET_ERR_UNIT_ID) {
                printf("server: ignored frame for unit %u\n", (unsigned)adu.unit);
                continue;
            }
            if (err == MODLET_ERR_INVALID_ARGUMENT) {
                printf("server: ignored non-write broadcast frame\n");
                continue;
            }
            if (err != MODLET_OK) {
                continue;
            }
            if (frame_len == 0u) {
                requests++; /* broadcast: processed, no reply */
                continue;
            }
            if (write_all(&transport, frame, frame_len) != 0) {
                return fail("write serial response");
            }
            requests++;
        }
    }
    modlet_posix_serial_close(&serial);
    printf("server: handled %u requests over serial\n", requests);
    return 0;
}
#endif

int main(int argc, char **argv) {
#if MODLET_ENABLE_TCP
    if (argc == 4 && strcmp(argv[1], "tcp") == 0) {
        return serve_tcp(argv[2], argv[3]);
    }
#endif
#if MODLET_ENABLE_RTU
    if (argc == 4 && strcmp(argv[1], "serial") == 0) {
        return serve_serial(argv[2], argv[3]);
    }
#endif
#if MODLET_ENABLE_TCP && MODLET_ENABLE_RTU
    fprintf(stderr, "usage: %s tcp HOST PORT\n       %s serial PATH BAUD\n", argv[0], argv[0]);
#elif MODLET_ENABLE_TCP
    fprintf(stderr, "usage: %s tcp HOST PORT\n", argv[0]);
#else
    fprintf(stderr, "usage: %s serial PATH BAUD\n", argv[0]);
#endif
    return 2;
}
