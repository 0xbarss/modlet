#define _POSIX_C_SOURCE 200809L

#include "modlet/modlet.h"

#include "example_utils.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define DEMO_UNIT 1u
#define DEMO_TIMEOUT_MS 2000u

static void sleep_ms(long ms) {
    struct timespec ts;

    ts.tv_sec = ms / 1000;
    ts.tv_nsec = (ms % 1000) * 1000000L;
    nanosleep(&ts, NULL);
}

static int fail(const char *message) {
    fprintf(stderr, "client: %s\n", message);
    return 1;
}

static modlet_err_t transact(modlet_client_t *client, const modlet_pdu_t *request,
                             modlet_pdu_t *response) {
    modlet_err_t err = modlet_client_start(client, 0x1234u, request);

    if (err != MODLET_OK) {
        return err;
    }
    for (;;) {
        modlet_client_state_t state;

        err = modlet_client_poll(client);
        state = modlet_client_state(client);
        if (state == MODLET_CLIENT_COMPLETE) {
            if (err != MODLET_OK) {
                return err;
            }
            return modlet_client_response(client, response);
        }
        if (state == MODLET_CLIENT_FAILED) {
            return err != MODLET_OK ? err : MODLET_ERR_STATE;
        }
        if (err != MODLET_OK) {
            return err;
        }
        sleep_ms(1);
    }
}

static int read_registers(modlet_client_t *client, uint8_t function, uint16_t start,
                          uint16_t quantity) {
    uint8_t req_buf[8];
    uint16_t registers[MODLET_MAX_READ_REGISTERS];
    size_t req_len = 0;
    size_t i;
    modlet_read_registers_request_t request = {function, start, quantity};
    modlet_read_registers_response_t decoded;
    modlet_pdu_t pdu;
    modlet_pdu_t response;
    modlet_err_t err;

    err = modlet_read_registers_request_encode(&request, req_buf, sizeof(req_buf), &req_len);
    if (err != MODLET_OK) {
        return fail("encode read registers request");
    }
    pdu.data = req_buf;
    pdu.len = req_len;
    err = transact(client, &pdu, &response);
    if (err != MODLET_OK) {
        return fail("read registers transaction");
    }
    err = modlet_read_registers_response_decode(response.data, response.len, &decoded, registers,
                                                MODLET_MAX_READ_REGISTERS);
    if (err != MODLET_OK || decoded.function != function || decoded.quantity != quantity) {
        return fail("decode read registers response");
    }
    printf("client: fc%02x start=%u quantity=%u:", (unsigned)function, (unsigned)start,
           (unsigned)quantity);
    for (i = 0; i < quantity; i++) {
        printf(" 0x%04x", (unsigned)registers[i]);
    }
    printf("\n");
    return 0;
}

static int read_bits(modlet_client_t *client, uint8_t function, uint16_t start, uint16_t quantity) {
    uint8_t req_buf[8];
    uint8_t bits[(MODLET_MAX_READ_COILS + 7u) / 8u];
    size_t req_len = 0;
    size_t i;
    modlet_read_bits_request_t request = {function, start, quantity};
    modlet_read_bits_response_t decoded;
    modlet_pdu_t pdu;
    modlet_pdu_t response;
    modlet_err_t err;

    err = modlet_read_bits_request_encode(&request, req_buf, sizeof(req_buf), &req_len);
    if (err != MODLET_OK) {
        return fail("encode read bits request");
    }
    pdu.data = req_buf;
    pdu.len = req_len;
    err = transact(client, &pdu, &response);
    if (err != MODLET_OK) {
        return fail("read bits transaction");
    }
    err = modlet_read_bits_response_decode(response.data, response.len, &decoded, quantity, bits,
                                           sizeof(bits));
    if (err != MODLET_OK || decoded.function != function || decoded.quantity != quantity) {
        return fail("decode read bits response");
    }
    printf("client: fc%02x start=%u quantity=%u:", (unsigned)function, (unsigned)start,
           (unsigned)quantity);
    for (i = 0; i < quantity; i++) {
        printf(" %u", (unsigned)((bits[i / 8u] >> (i % 8u)) & 1u));
    }
    printf("\n");
    return 0;
}

static int write_single(modlet_client_t *client, uint8_t function, uint16_t address,
                        uint16_t value) {
    uint8_t req_buf[8];
    size_t req_len = 0;
    modlet_write_single_request_t request = {function, address, value};
    modlet_write_single_response_t decoded;
    modlet_pdu_t pdu;
    modlet_pdu_t response;
    modlet_err_t err;

    err = modlet_write_single_request_encode(&request, req_buf, sizeof(req_buf), &req_len);
    if (err != MODLET_OK) {
        return fail("encode write single request");
    }
    pdu.data = req_buf;
    pdu.len = req_len;
    err = transact(client, &pdu, &response);
    if (err != MODLET_OK) {
        return fail("write single transaction");
    }
    err = modlet_write_single_response_decode(response.data, response.len, &decoded);
    if (err != MODLET_OK || decoded.function != function || decoded.address != address ||
        decoded.value != value) {
        return fail("decode write single response");
    }
    printf("client: fc%02x address=%u value=0x%04x\n", (unsigned)function, (unsigned)address,
           (unsigned)value);
    return 0;
}

static int mask_write_register(modlet_client_t *client, uint16_t address, uint16_t and_mask,
                               uint16_t or_mask) {
    uint8_t req_buf[8];
    size_t req_len = 0;
    modlet_mask_write_register_request_t request = {MODLET_FC_MASK_WRITE_REGISTER, address,
                                                    and_mask, or_mask};
    modlet_mask_write_register_response_t decoded;
    modlet_pdu_t pdu;
    modlet_pdu_t response;
    modlet_err_t err;

    err = modlet_mask_write_register_request_encode(&request, req_buf, sizeof(req_buf), &req_len);
    if (err != MODLET_OK) {
        return fail("encode mask write register request");
    }
    pdu.data = req_buf;
    pdu.len = req_len;
    err = transact(client, &pdu, &response);
    if (err != MODLET_OK) {
        return fail("mask write register transaction");
    }
    err = modlet_mask_write_register_response_decode(response.data, response.len, &decoded);
    if (err != MODLET_OK || decoded.function != request.function || decoded.address != address ||
        decoded.and_mask != and_mask || decoded.or_mask != or_mask) {
        return fail("decode mask write register response");
    }
    printf("client: fc16 address=%u and_mask=0x%04x or_mask=0x%04x\n", (unsigned)address,
           (unsigned)and_mask, (unsigned)or_mask);
    return 0;
}

static int write_registers(modlet_client_t *client, uint16_t start, uint16_t quantity,
                           const uint16_t *values) {
    uint8_t req_buf[MODLET_MAX_PDU];
    size_t req_len = 0;
    modlet_write_multiple_registers_request_t request;
    modlet_write_multiple_response_t decoded;
    modlet_pdu_t pdu;
    modlet_pdu_t response;
    modlet_err_t err;

    request.function = MODLET_FC_WRITE_MULTIPLE_REGISTERS;
    request.start = start;
    request.quantity = quantity;
    request.values = values;
    err = modlet_write_multiple_registers_request_encode(&request, req_buf, sizeof(req_buf),
                                                         &req_len);
    if (err != MODLET_OK) {
        return fail("encode write registers request");
    }
    pdu.data = req_buf;
    pdu.len = req_len;
    err = transact(client, &pdu, &response);
    if (err != MODLET_OK) {
        return fail("write registers transaction");
    }
    err = modlet_write_multiple_response_decode(response.data, response.len, &decoded);
    if (err != MODLET_OK || decoded.function != request.function || decoded.start != start ||
        decoded.quantity != quantity) {
        return fail("decode write registers response");
    }
    printf("client: fc10 start=%u quantity=%u\n", (unsigned)start, (unsigned)quantity);
    return 0;
}

static int write_coils(modlet_client_t *client, uint16_t start, uint16_t quantity,
                       const uint8_t *values) {
    uint8_t req_buf[MODLET_MAX_PDU];
    uint8_t packed[(MODLET_MAX_WRITE_COILS + 7u) / 8u];
    size_t req_len = 0;
    size_t i;
    modlet_write_multiple_coils_request_t request;
    modlet_write_multiple_response_t decoded;
    modlet_pdu_t pdu;
    modlet_pdu_t response;
    modlet_err_t err;

    memset(packed, 0, sizeof(packed));
    for (i = 0; i < quantity; i++) {
        if (values[i]) {
            packed[i / 8u] |= (uint8_t)(1u << (i % 8u));
        }
    }
    request.function = MODLET_FC_WRITE_MULTIPLE_COILS;
    request.start = start;
    request.quantity = quantity;
    request.values = packed;
    err = modlet_write_multiple_coils_request_encode(&request, req_buf, sizeof(req_buf), &req_len);
    if (err != MODLET_OK) {
        return fail("encode write coils request");
    }
    pdu.data = req_buf;
    pdu.len = req_len;
    err = transact(client, &pdu, &response);
    if (err != MODLET_OK) {
        return fail("write coils transaction");
    }
    err = modlet_write_multiple_response_decode(response.data, response.len, &decoded);
    if (err != MODLET_OK || decoded.function != request.function || decoded.start != start ||
        decoded.quantity != quantity) {
        return fail("decode write coils response");
    }
    printf("client: fc0f start=%u quantity=%u\n", (unsigned)start, (unsigned)quantity);
    return 0;
}

static int read_write_registers(modlet_client_t *client, uint16_t read_start,
                                uint16_t read_quantity, uint16_t write_start,
                                uint16_t write_quantity, const uint16_t *values) {
    uint8_t req_buf[MODLET_MAX_PDU];
    uint16_t registers[MODLET_MAX_READ_REGISTERS];
    size_t req_len = 0;
    size_t i;
    modlet_read_write_registers_request_t request;
    modlet_read_write_registers_response_t decoded;
    modlet_pdu_t pdu;
    modlet_pdu_t response;
    modlet_err_t err;

    request.function = MODLET_FC_READ_WRITE_MULTIPLE_REGISTERS;
    request.read_start = read_start;
    request.read_quantity = read_quantity;
    request.write_start = write_start;
    request.write_quantity = write_quantity;
    request.values = values;
    err = modlet_read_write_registers_request_encode(&request, req_buf, sizeof(req_buf), &req_len);
    if (err != MODLET_OK) {
        return fail("encode read/write registers request");
    }
    pdu.data = req_buf;
    pdu.len = req_len;
    err = transact(client, &pdu, &response);
    if (err != MODLET_OK) {
        return fail("read/write registers transaction");
    }
    err = modlet_read_write_registers_response_decode(response.data, response.len, &decoded,
                                                      registers, MODLET_MAX_READ_REGISTERS);
    if (err != MODLET_OK || decoded.function != request.function ||
        decoded.quantity != read_quantity) {
        return fail("decode read/write registers response");
    }
    printf("client: fc17 read_start=%u read_quantity=%u write_start=%u write_quantity=%u:",
           (unsigned)read_start, (unsigned)read_quantity, (unsigned)write_start,
           (unsigned)write_quantity);
    for (i = 0; i < read_quantity; i++) {
        printf(" 0x%04x", (unsigned)registers[i]);
    }
    printf("\n");
    return 0;
}

#if MODLET_ENABLE_FILE_RECORDS
static int read_file_record(modlet_client_t *client, uint16_t file_number, uint16_t record_number,
                            uint16_t record_length) {
    uint8_t req_buf[MODLET_MAX_PDU];
    uint16_t registers[MODLET_MAX_READ_REGISTERS];
    modlet_read_file_record_subrequest_t subrequest = {
        file_number,
        record_number,
        record_length,
    };
    modlet_read_file_record_request_t request = {
        MODLET_FC_READ_FILE_RECORD,
        1u,
        &subrequest,
    };
    modlet_read_file_record_response_t decoded;
    modlet_read_file_record_subresponse_t subresponses[MODLET_MAX_FC14_SUBRESPONSES];
    modlet_pdu_t pdu;
    modlet_pdu_t response;
    size_t req_len = 0u;
    size_t i;
    modlet_err_t err;

    err = modlet_read_file_record_request_encode(&request, req_buf, sizeof(req_buf), &req_len);
    if (err != MODLET_OK) {
        return fail("encode read file record request");
    }
    pdu.data = req_buf;
    pdu.len = req_len;
    err = transact(client, &pdu, &response);
    if (err != MODLET_OK) {
        return fail("read file record transaction");
    }
    err = modlet_read_file_record_response_decode(response.data, response.len, &decoded,
                                                  subresponses, MODLET_MAX_FC14_SUBRESPONSES,
                                                  registers, MODLET_MAX_READ_REGISTERS);
    if (err != MODLET_OK || decoded.function != request.function || decoded.count != 1u ||
        subresponses[0].record_length != record_length) {
        return fail("decode read file record response");
    }
    printf("client: fc14 file=%u record=%u length=%u:", (unsigned)file_number,
           (unsigned)record_number, (unsigned)record_length);
    for (i = 0u; i < record_length; i++) {
        printf(" 0x%04x", (unsigned)registers[i]);
    }
    printf("\n");
    return 0;
}
#endif

#if MODLET_ENABLE_FILE_RECORDS
static int write_file_record(modlet_client_t *client, uint16_t file_number, uint16_t record_number,
                             uint16_t record_length, const uint16_t *registers) {
    uint8_t req_buf[MODLET_MAX_PDU];
    uint16_t echoed_registers[MODLET_MAX_FC15_RECORDS];
    modlet_write_file_record_subrequest_t subrequest = {
        file_number,
        record_number,
        record_length,
        registers,
    };
    modlet_write_file_record_request_t request = {
        MODLET_FC_WRITE_FILE_RECORD,
        1u,
        &subrequest,
    };
    modlet_write_file_record_response_t decoded;
    modlet_write_file_record_response_subrequest_t subresponses[MODLET_MAX_FC15_SUBREQUESTS];
    modlet_pdu_t pdu;
    modlet_pdu_t response;
    size_t req_len = 0u;
    size_t i;
    modlet_err_t err;

    err = modlet_write_file_record_request_encode(&request, req_buf, sizeof(req_buf), &req_len);
    if (err != MODLET_OK) {
        return fail("encode write file record request");
    }
    pdu.data = req_buf;
    pdu.len = req_len;
    err = transact(client, &pdu, &response);
    if (err != MODLET_OK) {
        return fail("write file record transaction");
    }
    err = modlet_write_file_record_response_decode(response.data, response.len, &decoded,
                                                   subresponses, MODLET_MAX_FC15_SUBREQUESTS,
                                                   echoed_registers, MODLET_MAX_FC15_RECORDS);
    if (err != MODLET_OK || decoded.function != request.function || decoded.count != 1u ||
        subresponses[0].file_number != file_number ||
        subresponses[0].record_number != record_number ||
        subresponses[0].record_length != record_length) {
        return fail("decode write file record response");
    }
    for (i = 0u; i < record_length; i++) {
        if (echoed_registers[i] != registers[i]) {
            return fail("write file record response data mismatch");
        }
    }
    printf("client: fc15 file=%u record=%u length=%u\n", (unsigned)file_number,
           (unsigned)record_number, (unsigned)record_length);
    return 0;
}
#endif

#if MODLET_ENABLE_DEVICE_ID
static int read_device_id(modlet_client_t *client, uint8_t read_code, uint8_t object_id) {
    uint8_t req_buf[8];
    size_t req_len = 0;
    modlet_read_device_id_request_t request;
    modlet_read_device_id_response_t decoded;
    modlet_device_id_object_t objects[8];
    modlet_pdu_t pdu;
    modlet_pdu_t response;
    modlet_err_t err;
    uint8_t i;

    request.function = MODLET_FC_READ_DEVICE_IDENTIFICATION;
    request.mei = MODLET_MEI_READ_DEVICE_IDENTIFICATION;
    request.read_code = read_code;
    request.object_id = object_id;
    err = modlet_read_device_id_request_encode(&request, req_buf, sizeof(req_buf), &req_len);
    if (err != MODLET_OK) {
        return fail("encode read device identification request");
    }
    pdu.data = req_buf;
    pdu.len = req_len;
    err = transact(client, &pdu, &response);
    if (err != MODLET_OK) {
        return fail("read device identification transaction");
    }
    err = modlet_read_device_id_response_decode(response.data, response.len, &decoded, objects, 8u);
    if (err != MODLET_OK || decoded.function != request.function ||
        decoded.read_code != read_code) {
        return fail("decode read device identification response");
    }
    printf("client: fc2b read_code=%u conformity=0x%02x more=%u next=%u objects=%u\n",
           (unsigned)read_code, (unsigned)decoded.conformity, (unsigned)decoded.more_follows,
           (unsigned)decoded.next_object_id, (unsigned)decoded.count);
    for (i = 0; i < decoded.count; i++) {
        printf("client:   object 0x%02x len=%u value=\"%.*s\"\n", (unsigned)objects[i].id,
               (unsigned)objects[i].length, (int)objects[i].length, objects[i].value);
    }
    return 0;
}
#endif

static int run_suite(modlet_client_t *client) {
    static const uint16_t written_registers[3] = {0xAAAAu, 0xBBBBu, 0xCCCCu};
    static const uint16_t written_file_records[2] = {0x1234u, 0x5678u};
    static const uint8_t written_coils[4] = {1u, 0u, 1u, 0u};

    if (read_registers(client, MODLET_FC_READ_HOLDING_REGISTERS, 0u, 4u) ||
        read_registers(client, MODLET_FC_READ_INPUT_REGISTERS, 0u, 4u) ||
        read_bits(client, MODLET_FC_READ_COILS, 0u, 8u) ||
        read_bits(client, MODLET_FC_READ_DISCRETE_INPUTS, 0u, 8u)) {
        return 1;
    }
    if (write_single(client, MODLET_FC_WRITE_SINGLE_REGISTER, 0u, 0x1234u) ||
        mask_write_register(client, 0u, 0xFF00u, 0x0056u) ||
        read_registers(client, MODLET_FC_READ_HOLDING_REGISTERS, 0u, 1u) ||
#if MODLET_ENABLE_FILE_RECORDS
        read_file_record(client, 0u, 0u, 4u) ||
        write_file_record(client, 0u, 2u, 2u, written_file_records) ||
        read_file_record(client, 0u, 0u, 4u) ||
#endif
        write_single(client, MODLET_FC_WRITE_SINGLE_COIL, 0u, MODLET_COIL_ON) ||
        write_registers(client, 2u, 3u, written_registers) ||
        write_coils(client, 1u, 4u, written_coils) ||
        read_write_registers(client, 0u, 4u, 2u, 2u, written_registers)) {
        return 1;
    }
#if MODLET_ENABLE_DEVICE_ID
    if (read_device_id(client, MODLET_DEVID_BASIC, MODLET_DEVID_VENDOR_NAME) ||
        read_device_id(client, MODLET_DEVID_REGULAR, MODLET_DEVID_VENDOR_NAME) ||
        read_device_id(client, MODLET_DEVID_SPECIFIC, MODLET_DEVID_PRODUCT_NAME) ||
        read_device_id(client, MODLET_DEVID_EXTENDED, MODLET_DEVID_VENDOR_NAME)) {
        return 1;
    }
#endif
    if (read_registers(client, MODLET_FC_READ_HOLDING_REGISTERS, 0u, 5u) ||
        read_bits(client, MODLET_FC_READ_COILS, 0u, 8u)) {
        return 1;
    }
    printf("client: all transactions completed\n");
    return 0;
}

#if MODLET_ENABLE_TCP
static int run_tcp(const char *host, const char *port_text) {
    modlet_posix_socket_t socket = {0};
    modlet_client_config_t config;
    modlet_client_t client;
    uint16_t port;
    int result;

    if (parse_port(port_text, &port) != 0) {
        return fail("invalid port");
    }
    if (modlet_posix_tcp_connect(&socket, host, port) != MODLET_OK) {
        return fail("connect TCP socket");
    }
    config.transport = modlet_posix_socket_transport(&socket);
    config.clock = modlet_posix_clock;
    config.clock_ctx = NULL;
    config.framing = MODLET_CLIENT_TCP;
    config.unit = DEMO_UNIT;
    config.timeout_ms = DEMO_TIMEOUT_MS;
    if (modlet_client_init(&client, &config) != MODLET_OK) {
        return fail("initialize TCP client");
    }
    printf("client: connected to %s:%u\n", host, (unsigned)port);
    result = run_suite(&client);
    modlet_posix_socket_close(&socket);
    return result;
}
#endif

#if MODLET_ENABLE_RTU
static int run_serial(const char *path, const char *baud_text) {
    modlet_posix_serial_t serial = {0};
    modlet_client_config_t config;
    modlet_client_t client;
    uint32_t baud = (uint32_t)strtoul(baud_text, NULL, 10);
    int result;

    modlet_posix_serial_config_t serial_config = {
        .baud = baud,
        .parity = MODLET_SERIAL_PARITY_NONE,
        .stop_bits = MODLET_SERIAL_STOP_BITS_1,
    };
    if (modlet_posix_serial_open(&serial, path, &serial_config) != MODLET_OK) {
        return fail("open serial port");
    }
    config.transport = modlet_posix_serial_transport(&serial);
    config.clock = modlet_posix_clock;
    config.clock_ctx = NULL;
    config.framing = MODLET_CLIENT_RTU;
    config.unit = DEMO_UNIT;
    config.timeout_ms = DEMO_TIMEOUT_MS;
    if (modlet_client_init(&client, &config) != MODLET_OK) {
        return fail("initialize serial client");
    }
    printf("client: using %s at %u baud\n", path, (unsigned)baud);
    result = run_suite(&client);
    modlet_posix_serial_close(&serial);
    return result;
}
#endif

int main(int argc, char **argv) {
#if MODLET_ENABLE_TCP
    if (argc == 4 && strcmp(argv[1], "tcp") == 0) {
        return run_tcp(argv[2], argv[3]);
    }
#endif
#if MODLET_ENABLE_RTU
    if (argc == 4 && strcmp(argv[1], "serial") == 0) {
        return run_serial(argv[2], argv[3]);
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
