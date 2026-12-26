#define _POSIX_C_SOURCE 200809L

#include "modlet/modlet.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define POINTS 64u
#define REQUESTS 25u
#define INTEROP_UNIT 1u

static const u8 initial_coils[16] = {1, 0, 1, 1, 0, 0, 1, 0, 1, 1, 0, 1, 0, 0, 1, 1};
static const u8 initial_discrete[16] = {0, 1, 0, 1, 1, 0, 1, 0, 0, 1, 1, 0, 1, 0, 1, 0};
static const u16 initial_holding[4] = {100u, 200u, 300u, 400u};
static const u16 initial_input[4] = {500u, 600u, 700u, 800u};

static const u8 id_vendor[] = "modlet";
static const u8 id_product[] = "modlet-interop";
static const u8 id_revision[] = "1.0.0";
static const u8 id_url[] = "https://example.com/modlet";
static const u8 id_product_name[] = "modlet interop server";
static const u8 id_model[] = "interop";
static const u8 id_application[] = "interop";
static const modlet_device_id_object_t id_objects[] = {
    {MODLET_DEVID_VENDOR_NAME, 6u, id_vendor},
    {MODLET_DEVID_PRODUCT_CODE, 14u, id_product},
    {MODLET_DEVID_MAJOR_MINOR_REVISION, 5u, id_revision},
    {MODLET_DEVID_VENDOR_URL, 26u, id_url},
    {MODLET_DEVID_PRODUCT_NAME, 21u, id_product_name},
    {MODLET_DEVID_MODEL_NAME, 7u, id_model},
    {MODLET_DEVID_USER_APPLICATION_NAME, 7u, id_application},
};
static const modlet_device_id_t interop_device_id = {
    id_objects, (u8)(sizeof(id_objects) / sizeof(id_objects[0])), MODLET_DEVID_EXTENDED};

static void sleep_ms(long ms) {
    struct timespec ts;

    ts.tv_sec = ms / 1000;
    ts.tv_nsec = (ms % 1000) * 1000000L;
    nanosleep(&ts, NULL);
}

static int fail(const char *message) {
    fprintf(stderr, "interop: %s\n", message);
    return 1;
}

static int write_all(modlet_transport_t *transport, const u8 *data, usize len) {
    usize total = 0;
    int attempt;

    for (attempt = 0; attempt < 5000 && total < len; attempt++) {
        usize written = 0;
        modlet_err_t err = transport->write(transport->ctx, data + total, len - total, &written);

        if (err != MODLET_OK) {
            return -1;
        }
        total += written;
        if (total < len) {
            sleep_ms(1);
        }
    }
    return total == len ? 0 : -1;
}

static modlet_err_t transact(modlet_client_t *client, const modlet_pdu_t *request,
                             modlet_pdu_t *response) {
    modlet_err_t err;
    int attempt;

    err = modlet_client_start(client, 1u, request);
    if (err != MODLET_OK) {
        return err;
    }
    for (attempt = 0; attempt < 5000; attempt++) {
        modlet_client_state_t state;

        err = modlet_client_poll(client);
        state = modlet_client_state(client);
        if (state == MODLET_CLIENT_COMPLETE) {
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
    return MODLET_ERR_TIMEOUT;
}

static int read_registers(modlet_client_t *client, u8 function, u16 start, u16 quantity,
                          const u16 *expected) {
    u8 req_buf[8];
    u16 registers[MODLET_MAX_READ_REGISTERS];
    usize req_len;
    usize i;
    modlet_read_registers_request_t request = {function, start, quantity};
    modlet_read_registers_response_t response;
    modlet_pdu_t pdu;
    modlet_pdu_t out;
    modlet_err_t err;

    err = modlet_read_registers_request_encode(&request, req_buf, sizeof(req_buf), &req_len);
    if (err != MODLET_OK) {
        return fail("encode read registers request");
    }
    pdu.data = req_buf;
    pdu.len = req_len;
    err = transact(client, &pdu, &out);
    if (err != MODLET_OK) {
        return fail("read registers transaction");
    }
    err = modlet_read_registers_response_decode(out.data, out.len, &response, registers,
                                                MODLET_MAX_READ_REGISTERS);
    if (err != MODLET_OK || response.function != function || response.quantity != quantity) {
        return fail("decode read registers response");
    }
    for (i = 0; i < quantity; i++) {
        if (registers[i] != expected[i]) {
            return fail("read registers value mismatch");
        }
    }
    printf("ok: fc%02x read registers start=%u quantity=%u\n", (unsigned)function, (unsigned)start,
           (unsigned)quantity);
    return 0;
}

static int read_bits(modlet_client_t *client, u8 function, u16 start, u16 quantity,
                     const u8 *expected) {
    u8 req_buf[8];
    u8 bits[(MODLET_MAX_READ_COILS + 7u) / 8u];
    usize req_len;
    usize i;
    modlet_read_bits_request_t request = {function, start, quantity};
    modlet_read_bits_response_t response;
    modlet_pdu_t pdu;
    modlet_pdu_t out;
    modlet_err_t err;

    err = modlet_read_bits_request_encode(&request, req_buf, sizeof(req_buf), &req_len);
    if (err != MODLET_OK) {
        return fail("encode read bits request");
    }
    pdu.data = req_buf;
    pdu.len = req_len;
    err = transact(client, &pdu, &out);
    if (err != MODLET_OK) {
        return fail("read bits transaction");
    }
    err = modlet_read_bits_response_decode(out.data, out.len, &response, quantity, bits,
                                           sizeof(bits));
    if (err != MODLET_OK || response.function != function || response.quantity != quantity) {
        return fail("decode read bits response");
    }
    for (i = 0; i < quantity; i++) {
        u8 value = (u8)((bits[i / 8u] >> (i % 8u)) & 1u);

        if (value != (expected[i] ? 1u : 0u)) {
            return fail("read bits value mismatch");
        }
    }
    printf("ok: fc%02x read bits start=%u quantity=%u\n", (unsigned)function, (unsigned)start,
           (unsigned)quantity);
    return 0;
}

static int write_single(modlet_client_t *client, u8 function, u16 address, u16 value) {
    u8 req_buf[8];
    usize req_len;
    modlet_write_single_request_t request = {function, address, value};
    modlet_write_single_response_t response;
    modlet_pdu_t pdu;
    modlet_pdu_t out;
    modlet_err_t err;

    err = modlet_write_single_request_encode(&request, req_buf, sizeof(req_buf), &req_len);
    if (err != MODLET_OK) {
        return fail("encode write single request");
    }
    pdu.data = req_buf;
    pdu.len = req_len;
    err = transact(client, &pdu, &out);
    if (err != MODLET_OK) {
        return fail("write single transaction");
    }
    err = modlet_write_single_response_decode(out.data, out.len, &response);
    if (err != MODLET_OK || response.function != function || response.address != address ||
        response.value != value) {
        return fail("write single response mismatch");
    }
    printf("ok: fc%02x write single address=%u value=%u\n", (unsigned)function, (unsigned)address,
           (unsigned)value);
    return 0;
}

static int mask_write_register(modlet_client_t *client, u16 address, u16 and_mask, u16 or_mask) {
    u8 req_buf[8];
    usize req_len;
    modlet_mask_write_register_request_t request = {MODLET_FC_MASK_WRITE_REGISTER, address,
                                                    and_mask, or_mask};
    modlet_mask_write_register_response_t response;
    modlet_pdu_t pdu;
    modlet_pdu_t out;
    modlet_err_t err;

    err = modlet_mask_write_register_request_encode(&request, req_buf, sizeof(req_buf), &req_len);
    if (err != MODLET_OK) {
        return fail("encode mask write register request");
    }
    pdu.data = req_buf;
    pdu.len = req_len;
    err = transact(client, &pdu, &out);
    if (err != MODLET_OK) {
        return fail("mask write register transaction");
    }
    err = modlet_mask_write_register_response_decode(out.data, out.len, &response);
    if (err != MODLET_OK || response.function != request.function || response.address != address ||
        response.and_mask != and_mask || response.or_mask != or_mask) {
        return fail("mask write register response mismatch");
    }
    printf("ok: fc16 mask write address=%u and_mask=0x%04x or_mask=0x%04x\n", (unsigned)address,
           (unsigned)and_mask, (unsigned)or_mask);
    return 0;
}

static int write_coils(modlet_client_t *client, u16 start, u16 quantity, const u8 *values) {
    u8 req_buf[MODLET_MAX_PDU];
    u8 packed[(MODLET_MAX_WRITE_COILS + 7u) / 8u];
    usize req_len;
    usize i;
    modlet_write_multiple_coils_request_t request;
    modlet_write_multiple_response_t response;
    modlet_pdu_t pdu;
    modlet_pdu_t out;
    modlet_err_t err;

    memset(packed, 0, sizeof(packed));
    for (i = 0; i < quantity; i++) {
        if (values[i]) {
            packed[i / 8u] |= (u8)(1u << (i % 8u));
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
    err = transact(client, &pdu, &out);
    if (err != MODLET_OK) {
        return fail("write coils transaction");
    }
    err = modlet_write_multiple_response_decode(out.data, out.len, &response);
    if (err != MODLET_OK || response.function != request.function || response.start != start ||
        response.quantity != quantity) {
        return fail("write coils response mismatch");
    }
    printf("ok: fc0f write coils start=%u quantity=%u\n", (unsigned)start, (unsigned)quantity);
    return 0;
}

static int write_registers(modlet_client_t *client, u16 start, u16 quantity, const u16 *values) {
    u8 req_buf[MODLET_MAX_PDU];
    usize req_len;
    modlet_write_multiple_registers_request_t request;
    modlet_write_multiple_response_t response;
    modlet_pdu_t pdu;
    modlet_pdu_t out;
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
    err = transact(client, &pdu, &out);
    if (err != MODLET_OK) {
        return fail("write registers transaction");
    }
    err = modlet_write_multiple_response_decode(out.data, out.len, &response);
    if (err != MODLET_OK || response.function != request.function || response.start != start ||
        response.quantity != quantity) {
        return fail("write registers response mismatch");
    }
    printf("ok: fc10 write registers start=%u quantity=%u\n", (unsigned)start, (unsigned)quantity);
    return 0;
}

static int read_write_registers(modlet_client_t *client, u16 read_start, u16 read_quantity,
                                u16 write_start, u16 write_quantity, const u16 *values,
                                const u16 *expected) {
    u8 req_buf[MODLET_MAX_PDU];
    u16 registers[MODLET_MAX_READ_REGISTERS];
    usize req_len;
    u16 i;
    modlet_read_write_registers_request_t request;
    modlet_read_write_registers_response_t response;
    modlet_pdu_t pdu;
    modlet_pdu_t out;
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
    err = transact(client, &pdu, &out);
    if (err != MODLET_OK) {
        return fail("read/write registers transaction");
    }
    err = modlet_read_write_registers_response_decode(out.data, out.len, &response, registers,
                                                      MODLET_MAX_READ_REGISTERS);
    if (err != MODLET_OK || response.function != request.function ||
        response.quantity != read_quantity) {
        return fail("read/write registers response mismatch");
    }
    for (i = 0; i < read_quantity; i++) {
        if (registers[i] != expected[i]) {
            return fail("read/write registers value mismatch");
        }
    }
    printf("ok: fc17 read start=%u quantity=%u write start=%u quantity=%u\n", (unsigned)read_start,
           (unsigned)read_quantity, (unsigned)write_start, (unsigned)write_quantity);
    return 0;
}

static int expect_exception(modlet_client_t *client, u8 function, u16 start, u16 quantity,
                            u8 code) {
    u8 req_buf[8];
    usize req_len;
    modlet_read_registers_request_t request = {function, start, quantity};
    modlet_pdu_t pdu;
    modlet_pdu_t out;
    modlet_err_t err;

    err = modlet_read_registers_request_encode(&request, req_buf, sizeof(req_buf), &req_len);
    if (err != MODLET_OK) {
        return fail("encode exception request");
    }
    pdu.data = req_buf;
    pdu.len = req_len;
    err = transact(client, &pdu, &out);
    if (err != MODLET_OK || out.len != 2u ||
        out.data[0] != (u8)(function | MODLET_EXCEPTION_FLAG) || out.data[1] != code) {
        return fail("exception response mismatch");
    }
    printf("ok: exception function=%u code=%u\n", (unsigned)function, (unsigned)code);
    return 0;
}

#if MODLET_ENABLE_DEVICE_ID
static int read_device_id(modlet_client_t *client, u8 read_code, u8 object_id,
                          const u8 *expected_ids, u8 expected_count) {
    u8 req_buf[8];
    usize req_len;
    modlet_read_device_id_request_t request;
    modlet_read_device_id_response_t response;
    modlet_device_id_object_t objects[8];
    modlet_pdu_t pdu;
    modlet_pdu_t out;
    modlet_err_t err;
    u8 i;
    u8 j;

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
    err = transact(client, &pdu, &out);
    if (err != MODLET_OK) {
        return fail("read device identification transaction");
    }
    err = modlet_read_device_id_response_decode(out.data, out.len, &response, objects, 8u);
    if (err != MODLET_OK || response.function != request.function ||
        response.read_code != read_code || response.count != expected_count) {
        return fail("read device identification response mismatch");
    }
    if ((response.conformity & 0x7Fu) < MODLET_DEVID_BASIC ||
        (response.conformity & 0x7Fu) > MODLET_DEVID_EXTENDED) {
        return fail("read device identification conformity mismatch");
    }
    for (i = 0; i < expected_count; i++) {
        if (objects[i].id != expected_ids[i]) {
            return fail("read device identification object id mismatch");
        }
        for (j = 0; j < sizeof(id_objects) / sizeof(id_objects[0]); j++) {
            if (id_objects[j].id == objects[i].id) {
                if (objects[i].length != id_objects[j].length ||
                    memcmp(objects[i].value, id_objects[j].value, objects[i].length) != 0) {
                    return fail("read device identification object value mismatch");
                }
                break;
            }
        }
        if (j == sizeof(id_objects) / sizeof(id_objects[0])) {
            return fail("read device identification unknown object");
        }
    }
    if (response.more_follows != 0u || response.next_object_id != 0u) {
        return fail("read device identification continuation mismatch");
    }
    printf("ok: fc2b read device identification code=%u object=%u count=%u\n", (unsigned)read_code,
           (unsigned)object_id, (unsigned)expected_count);
    return 0;
}
#endif

static int read_file_record(modlet_client_t *client, u16 file_number, u16 record_number,
                            u16 record_length, const u16 *expected) {
    u8 req_buf[MODLET_MAX_PDU];
    u16 registers[MODLET_MAX_READ_REGISTERS];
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
    usize req_len = 0u;
    usize i;
    modlet_err_t err;

    err = modlet_read_file_record_request_encode(&request, req_buf, sizeof(req_buf), &req_len);
    if (err != MODLET_OK) {
        return fail("encode read file record");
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
        return fail("decode read file record");
    }
    for (i = 0u; i < record_length; i++) {
        if (registers[i] != expected[i]) {
            return fail("read file record values");
        }
    }
    printf("ok: fc14 file=%u record=%u length=%u\n", (unsigned)file_number, (unsigned)record_number,
           (unsigned)record_length);
    return 0;
}

static int write_file_record(modlet_client_t *client, u16 file_number, u16 record_number,
                             u16 record_length, const u16 *registers) {
    u8 req_buf[MODLET_MAX_PDU];
    u16 echoed_registers[MODLET_MAX_FC15_RECORDS];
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
    usize req_len = 0u;
    usize i;
    modlet_err_t err;

    err = modlet_write_file_record_request_encode(&request, req_buf, sizeof(req_buf), &req_len);
    if (err != MODLET_OK) {
        return fail("encode write file record");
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
        return fail("decode write file record");
    }
    for (i = 0u; i < record_length; i++) {
        if (echoed_registers[i] != registers[i]) {
            return fail("write file record response data");
        }
    }
    printf("ok: fc15 file=%u record=%u length=%u\n", (unsigned)file_number, (unsigned)record_number,
           (unsigned)record_length);
    return 0;
}

static int run_client_suite(modlet_client_t *client) {
    static const u8 written_coils[10] = {0, 1, 1, 0, 1, 0, 0, 1, 1, 0};
    static const u16 written_registers[3] = {9u, 8u, 7u};
    static const u16 written_file_records[2] = {0x1111u, 0x2222u};
    static const u16 pymodbus_file_records[10] = {
        0x5345u, 0x5256u, 0x4552u, 0x2044u, 0x554Du, 0x4D59u, 0x2052u, 0x4543u, 0x4F52u, 0x442Eu,
    };
    static const u8 basic_ids[3] = {0u, 1u, 2u};
    static const u8 regular_ids[7] = {0u, 1u, 2u, 3u, 4u, 5u, 6u};
    static const u8 specific_ids[1] = {4u};
    u16 holding[4];
    u8 off = 0;

    holding[0] = written_registers[0];
    holding[1] = written_registers[1];
    holding[2] = written_registers[2];
    holding[3] = 0x1256u;

    if (read_registers(client, MODLET_FC_READ_HOLDING_REGISTERS, 0u, 4u, initial_holding) ||
        read_registers(client, MODLET_FC_READ_INPUT_REGISTERS, 0u, 4u, initial_input) ||
        read_bits(client, MODLET_FC_READ_COILS, 0u, 10u, initial_coils) ||
        read_bits(client, MODLET_FC_READ_DISCRETE_INPUTS, 0u, 10u, initial_discrete)) {
        return 1;
    }
    if (write_single(client, MODLET_FC_WRITE_SINGLE_COIL, 2u, MODLET_COIL_OFF) ||
        read_bits(client, MODLET_FC_READ_COILS, 2u, 1u, &off)) {
        return 1;
    }
    if (write_single(client, MODLET_FC_WRITE_SINGLE_REGISTER, 3u, 0x1234u) ||
        mask_write_register(client, 3u, 0xFF00u, 0x0056u) ||
        read_registers(client, MODLET_FC_READ_HOLDING_REGISTERS, 3u, 1u, &holding[3])) {
        return 1;
    }
    if (holding[3] != 0x1256u) {
        return fail("mask write register value mismatch");
    }
    if (write_coils(client, 0u, 10u, written_coils) ||
        read_bits(client, MODLET_FC_READ_COILS, 0u, 10u, written_coils)) {
        return 1;
    }
    if (write_registers(client, 0u, 3u, written_registers) ||
        read_registers(client, MODLET_FC_READ_HOLDING_REGISTERS, 0u, 4u, holding)) {
        return 1;
    }
    if (read_file_record(client, 0u, 0u, 10u, pymodbus_file_records) ||
        write_file_record(client, 0u, 0u, 2u, written_file_records)) {
        return 1;
    }
    {
        static const u16 rw_values[2] = {0x1111u, 0x2222u};
        static const u16 rw_expected[4] = {9u, 0x1111u, 0x2222u, 0x1256u};

        if (read_write_registers(client, 0u, 4u, 1u, 2u, rw_values, rw_expected) ||
            read_registers(client, MODLET_FC_READ_HOLDING_REGISTERS, 0u, 4u, rw_expected)) {
            return 1;
        }
    }
#if MODLET_ENABLE_DEVICE_ID
    if (read_device_id(client, MODLET_DEVID_BASIC, MODLET_DEVID_VENDOR_NAME, basic_ids, 3u) ||
        read_device_id(client, MODLET_DEVID_REGULAR, MODLET_DEVID_VENDOR_NAME, regular_ids, 7u) ||
        read_device_id(client, MODLET_DEVID_SPECIFIC, MODLET_DEVID_PRODUCT_NAME, specific_ids,
                       1u) ||
        read_device_id(client, MODLET_DEVID_EXTENDED, MODLET_DEVID_VENDOR_NAME, regular_ids, 7u)) {
        return 1;
    }
#endif
    return expect_exception(client, MODLET_FC_READ_HOLDING_REGISTERS, 1000u, 1u, 2u);
}

typedef struct server_data {
    u8 coils[POINTS];
    u8 discrete[POINTS];
    u16 holding[POINTS];
    u16 input[POINTS];
    u16 file_records[POINTS];
    unsigned requests;
} server_data_t;

static modlet_err_t copy_registers(const u16 *source, u16 start, u16 quantity, u16 *registers) {
    u16 i;

    if (start > POINTS || quantity > POINTS - start) {
        return MODLET_ERR_ADDRESS;
    }
    for (i = 0; i < quantity; i++) {
        registers[i] = source[start + i];
    }
    return MODLET_OK;
}

static modlet_err_t copy_bits(const u8 *source, u16 start, u16 quantity, u8 *bits) {
    u16 i;

    if (start > POINTS || quantity > POINTS - start) {
        return MODLET_ERR_ADDRESS;
    }
    memset(bits, 0, (quantity + 7u) / 8u);
    for (i = 0; i < quantity; i++) {
        if (source[start + i]) {
            bits[i / 8u] |= (u8)(1u << (i % 8u));
        }
    }
    return MODLET_OK;
}

static modlet_err_t server_read_coils(void *ctx, u16 start, u16 quantity, u8 *bits) {
    return copy_bits(((server_data_t *)ctx)->coils, start, quantity, bits);
}

static modlet_err_t server_read_discrete(void *ctx, u16 start, u16 quantity, u8 *bits) {
    return copy_bits(((server_data_t *)ctx)->discrete, start, quantity, bits);
}

static modlet_err_t server_read_holding(void *ctx, u16 start, u16 quantity, u16 *registers) {
    return copy_registers(((server_data_t *)ctx)->holding, start, quantity, registers);
}

static modlet_err_t server_read_input(void *ctx, u16 start, u16 quantity, u16 *registers) {
    return copy_registers(((server_data_t *)ctx)->input, start, quantity, registers);
}

static modlet_err_t server_write_single_coil(void *ctx, u16 address, u16 value) {
    server_data_t *data = (server_data_t *)ctx;

    if (address >= POINTS) {
        return MODLET_ERR_ADDRESS;
    }
    if (value != MODLET_COIL_OFF && value != MODLET_COIL_ON) {
        return MODLET_ERR_VALUE;
    }
    data->coils[address] = value == MODLET_COIL_ON ? 1u : 0u;
    return MODLET_OK;
}

static modlet_err_t server_write_single_register(void *ctx, u16 address, u16 value) {
    server_data_t *data = (server_data_t *)ctx;

    if (address >= POINTS) {
        return MODLET_ERR_ADDRESS;
    }
    data->holding[address] = value;
    return MODLET_OK;
}

static modlet_err_t server_write_multiple_coils(void *ctx, u16 start, u16 quantity,
                                                const u8 *values) {
    server_data_t *data = (server_data_t *)ctx;
    u16 i;

    if (start > POINTS || quantity > POINTS - start) {
        return MODLET_ERR_ADDRESS;
    }
    for (i = 0; i < quantity; i++) {
        data->coils[start + i] = (u8)((values[i / 8u] >> (i % 8u)) & 1u);
    }
    return MODLET_OK;
}

static modlet_err_t server_write_multiple_registers(void *ctx, u16 start, u16 quantity,
                                                    const u16 *values) {
    server_data_t *data = (server_data_t *)ctx;
    u16 i;

    if (start > POINTS || quantity > POINTS - start) {
        return MODLET_ERR_ADDRESS;
    }
    for (i = 0; i < quantity; i++) {
        data->holding[start + i] = values[i];
    }
    return MODLET_OK;
}

static modlet_err_t server_read_file_record(void *ctx, u16 file_number, u16 record_number,
                                            u16 record_length, u16 *registers) {
    server_data_t *data = (server_data_t *)ctx;
    u16 i;

    if (file_number != 0u || record_number > POINTS || record_length > POINTS - record_number) {
        return MODLET_ERR_ADDRESS;
    }
    for (i = 0u; i < record_length; i++) {
        registers[i] = data->file_records[record_number + i];
    }
    return MODLET_OK;
}

static modlet_err_t server_write_file_record(void *ctx, u16 file_number, u16 record_number,
                                             u16 record_length, const u16 *registers) {
    server_data_t *data = (server_data_t *)ctx;
    u16 i;

    if (file_number != 0u || record_number > POINTS || record_length > POINTS - record_number) {
        return MODLET_ERR_ADDRESS;
    }
    for (i = 0u; i < record_length; i++) {
        data->file_records[record_number + i] = registers[i];
    }
    return MODLET_OK;
}

static void server_data_init(server_data_t *data) {
    usize i;

    memset(data, 0, sizeof(*data));
    for (i = 0; i < 16u; i++) {
        data->coils[i] = initial_coils[i];
        data->discrete[i] = initial_discrete[i];
    }
    for (i = 0; i < 4u; i++) {
        data->holding[i] = initial_holding[i];
        data->input[i] = initial_input[i];
        data->file_records[i] = (u16)(3000u + i);
    }
}

static modlet_err_t server_init(modlet_server_t *server, server_data_t *data) {
    modlet_server_callbacks_t callbacks = {0};

    callbacks.ctx = data;
    callbacks.read_coils = server_read_coils;
    callbacks.read_discrete_inputs = server_read_discrete;
    callbacks.read_holding_registers = server_read_holding;
    callbacks.read_input_registers = server_read_input;
    callbacks.write_single_coil = server_write_single_coil;
    callbacks.write_single_register = server_write_single_register;
    callbacks.write_multiple_coils = server_write_multiple_coils;
    callbacks.write_multiple_registers = server_write_multiple_registers;
    callbacks.read_file_record = server_read_file_record;
    callbacks.write_file_record = server_write_file_record;
    callbacks.device_id = &interop_device_id;
    return modlet_server_init(server, &callbacks);
}

static modlet_err_t process(modlet_server_t *server, server_data_t *data,
                            const modlet_pdu_t *request, u8 *pdu, usize cap, usize *len) {
    modlet_err_t err = modlet_server_process(server, request, pdu, cap, len);

    if (err == MODLET_OK) {
        data->requests++;
    }
    return err;
}

static int run_tcp_server(const char *port_text, u8 unit) {
    modlet_posix_socket_t listener = {0};
    modlet_posix_socket_t connection = {0};
    modlet_transport_t transport;
    modlet_tcp_parser_t parser;
    modlet_server_t server;
    server_data_t data;
    u8 buf[256];
    u8 pdu[MODLET_MAX_PDU];
    u8 frame[MODLET_MAX_TCP_ADU];
    u16 port = (u16)strtoul(port_text, NULL, 10);
    int idle = 0;

    server_data_init(&data);
    if (server_init(&server, &data) != MODLET_OK) {
        return fail("initialize server");
    }
    if (modlet_posix_tcp_listen(&listener, "127.0.0.1", port, NULL) != MODLET_OK) {
        return fail("listen");
    }
    printf("READY\n");
    fflush(stdout);
    if (modlet_posix_tcp_accept(&listener, &connection) != MODLET_OK) {
        return fail("accept");
    }
    modlet_posix_socket_close(&listener);
    transport = modlet_posix_socket_transport(&connection);
    modlet_tcp_parser_init(&parser);

    while (data.requests < REQUESTS && idle < 20000) {
        usize received = 0;
        usize offset = 0;
        modlet_err_t err = transport.read(transport.ctx, buf, sizeof(buf), &received);

        if (err == MODLET_ERR_TRANSPORT) {
            break;
        }
        if (err != MODLET_OK) {
            return fail("tcp read");
        }
        if (received == 0u) {
            idle++;
            sleep_ms(1);
            continue;
        }
        idle = 0;
        while (offset < received) {
            usize consumed = 0;
            modlet_tcp_adu_t adu;

            err = modlet_tcp_parser_feed(&parser, buf + offset, received - offset, &consumed);
            if (err != MODLET_OK || consumed == 0u) {
                return fail("tcp feed");
            }
            offset += consumed;
            for (;;) {
                usize pdu_len = 0;
                usize frame_len = 0;
                modlet_pdu_t response;
                modlet_err_t next = modlet_tcp_parser_next(&parser, &adu);

                if (next == MODLET_ERR_TRUNCATED) {
                    break;
                }
                if (next != MODLET_OK) {
                    return fail("tcp next");
                }
                if (adu.unit != unit) {
                    continue;
                }
                if (process(&server, &data, &adu.pdu, pdu, sizeof(pdu), &pdu_len) != MODLET_OK) {
                    return fail("tcp server process");
                }
                response.data = pdu;
                response.len = pdu_len;
                if (modlet_tcp_adu_encode(adu.transaction_id, adu.unit, &response, frame,
                                          sizeof(frame), &frame_len) != MODLET_OK ||
                    write_all(&transport, frame, frame_len) != 0) {
                    return fail("tcp response");
                }
            }
        }
    }
    modlet_posix_socket_close(&connection);
    return data.requests == REQUESTS ? 0 : fail("tcp server request count");
}

static int run_serial_server(const char *path, u32 baud, u8 unit) {
    modlet_posix_serial_t serial = {0};
    modlet_transport_t transport;
    modlet_server_t server;
    server_data_t data;
    u8 buf[MODLET_MAX_RTU_ADU];
    u8 pdu[MODLET_MAX_PDU];
    u8 frame[MODLET_MAX_RTU_ADU];
    int idle = 0;

    server_data_init(&data);
    if (server_init(&server, &data) != MODLET_OK) {
        return fail("initialize server");
    }
    modlet_posix_serial_config_t serial_config = {
        .baud = baud,
        .parity = MODLET_SERIAL_PARITY_NONE,
        .stop_bits = MODLET_SERIAL_STOP_BITS_1,
    };
    if (modlet_posix_serial_open(&serial, path, &serial_config) != MODLET_OK) {
        return fail("open serial");
    }
    printf("READY\n");
    fflush(stdout);
    transport = modlet_posix_serial_transport(&serial);

    while (data.requests < REQUESTS && idle < 20000) {
        usize received = 0;
        modlet_rtu_adu_t adu;
        modlet_err_t err = transport.read(transport.ctx, buf, sizeof(buf), &received);

        if (err == MODLET_ERR_TRANSPORT) {
            break;
        }
        if (err != MODLET_OK) {
            return fail("serial read");
        }
        if (received == 0u) {
            idle++;
            sleep_ms(1);
            continue;
        }
        idle = 0;
        if (modlet_rtu_adu_decode(buf, received, &adu) != MODLET_OK) {
            return fail("serial decode");
        }
        if (adu.unit != unit) {
            continue;
        }
        {
            usize pdu_len = 0;
            usize frame_len = 0;
            modlet_pdu_t response;

            if (process(&server, &data, &adu.pdu, pdu, sizeof(pdu), &pdu_len) != MODLET_OK) {
                return fail("serial server process");
            }
            response.data = pdu;
            response.len = pdu_len;
            if (modlet_rtu_adu_encode(adu.unit, &response, frame, sizeof(frame), &frame_len) !=
                    MODLET_OK ||
                write_all(&transport, frame, frame_len) != 0) {
                return fail("serial response");
            }
        }
    }
    modlet_posix_serial_close(&serial);
    return data.requests == REQUESTS ? 0 : fail("serial server request count");
}

static int run_client(modlet_client_t *client) {
    int result = run_client_suite(client);

    if (result == 0) {
        printf("CLIENT OK\n");
    }
    return result;
}

static int run_tcp_client(const char *host, const char *port_text, u8 unit) {
    modlet_posix_socket_t socket = {0};
    modlet_client_config_t config;
    modlet_client_t client;
    u16 port = (u16)strtoul(port_text, NULL, 10);
    int result;

    if (modlet_posix_tcp_connect(&socket, host, port) != MODLET_OK) {
        return fail("connect");
    }
    config.transport = modlet_posix_socket_transport(&socket);
    config.clock = modlet_posix_clock;
    config.clock_ctx = NULL;
    config.framing = MODLET_CLIENT_TCP;
    config.unit = unit;
    config.timeout_ms = 2000u;
    if (modlet_client_init(&client, &config) != MODLET_OK) {
        return fail("initialize tcp client");
    }
    result = run_client(&client);
    modlet_posix_socket_close(&socket);
    return result;
}

static int run_serial_client(const char *path, u32 baud, u8 unit) {
    modlet_posix_serial_t serial = {0};
    modlet_client_config_t config;
    modlet_client_t client;
    int result;

    modlet_posix_serial_config_t serial_config = {
        .baud = baud,
        .parity = MODLET_SERIAL_PARITY_NONE,
        .stop_bits = MODLET_SERIAL_STOP_BITS_1,
    };
    if (modlet_posix_serial_open(&serial, path, &serial_config) != MODLET_OK) {
        return fail("open serial");
    }
    config.transport = modlet_posix_serial_transport(&serial);
    config.clock = modlet_posix_clock;
    config.clock_ctx = NULL;
    config.framing = MODLET_CLIENT_RTU;
    config.unit = unit;
    config.timeout_ms = 2000u;
    if (modlet_client_init(&client, &config) != MODLET_OK) {
        return fail("initialize serial client");
    }
    result = run_client(&client);
    modlet_posix_serial_close(&serial);
    return result;
}

int main(int argc, char **argv) {
    u8 unit;
    u32 baud;

    if (argc < 4) {
        fprintf(stderr, "usage: %s MODE ...\n", argv[0]);
        return 2;
    }
    if (strcmp(argv[1], "server-tcp") == 0 && argc == 4) {
        return run_tcp_server(argv[2], (u8)strtoul(argv[3], NULL, 10));
    }
    if (strcmp(argv[1], "server-serial") == 0 && argc == 5) {
        return run_serial_server(argv[2], (u32)strtoul(argv[3], NULL, 10),
                                 (u8)strtoul(argv[4], NULL, 10));
    }
    if (strcmp(argv[1], "client-tcp") == 0 && argc == 5) {
        return run_tcp_client(argv[2], argv[3], (u8)strtoul(argv[4], NULL, 10));
    }
    if (strcmp(argv[1], "client-serial") == 0 && argc == 5) {
        baud = (u32)strtoul(argv[3], NULL, 10);
        unit = (u8)strtoul(argv[4], NULL, 10);
        return run_serial_client(argv[2], baud, unit);
    }
    fprintf(stderr, "invalid mode or arguments\n");
    return 2;
}
