#include "modlet/modlet.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define BIT_POINTS 2000u
#define REGISTER_POINTS 125u

static uint8_t bit_data[(BIT_POINTS + 7u) / 8u];
static uint16_t register_data[REGISTER_POINTS];
static uint8_t bit_output[(BIT_POINTS + 7u) / 8u];
static uint16_t register_output[REGISTER_POINTS];

static const uint8_t fuzz_vendor[] = {'m', 'o', 'd'};
static const uint8_t fuzz_product[] = {'i', 'o'};
static const uint8_t fuzz_revision[] = {'1', '.', '0'};
static const uint8_t fuzz_custom[] = {'x', 'y', 'z', 'w'};
static const modlet_device_id_object_t fuzz_device_objects[] = {
    {MODLET_DEVID_VENDOR_NAME, 3u, fuzz_vendor},
    {MODLET_DEVID_PRODUCT_CODE, 2u, fuzz_product},
    {MODLET_DEVID_MAJOR_MINOR_REVISION, 3u, fuzz_revision},
    {0x80u, 4u, fuzz_custom},
};
static const modlet_device_id_t fuzz_device_table = {fuzz_device_objects, 4u,
                                                     MODLET_DEVID_EXTENDED};

static modlet_err_t read_registers(void *ctx, uint16_t start, uint16_t quantity,
                                   uint16_t *registers) {
    uint16_t i;

    (void)ctx;
    if (start > REGISTER_POINTS || quantity > REGISTER_POINTS - start) {
        return MODLET_ERR_ADDRESS;
    }
    for (i = 0; i < quantity; i++) {
        registers[i] = register_data[start + i];
    }
    return MODLET_OK;
}

static modlet_err_t read_bits(void *ctx, uint16_t start, uint16_t quantity, uint8_t *bits) {
    uint16_t i;

    (void)ctx;
    if (start > BIT_POINTS || quantity > BIT_POINTS - start) {
        return MODLET_ERR_ADDRESS;
    }
    memset(bits, 0, (quantity + 7u) / 8u);
    for (i = 0; i < quantity; i++) {
        if ((bit_data[(start + i) / 8u] >> ((start + i) % 8u)) & 1u) {
            bits[i / 8u] |= (uint8_t)(1u << (i % 8u));
        }
    }
    return MODLET_OK;
}

static modlet_err_t write_single(void *ctx, uint16_t address, uint16_t value) {
    (void)ctx;
    (void)address;
    (void)value;
    return MODLET_OK;
}

static modlet_err_t write_coils(void *ctx, uint16_t start, uint16_t quantity,
                                const uint8_t *values) {
    uint16_t i;

    (void)ctx;
    if (start > BIT_POINTS || quantity > BIT_POINTS - start) {
        return MODLET_ERR_ADDRESS;
    }
    for (i = 0; i < quantity; i++) {
        bit_data[(start + i) / 8u] =
            (uint8_t)((bit_data[(start + i) / 8u] & ~(1u << ((start + i) % 8u))) |
                      (((values[i / 8u] >> (i % 8u)) & 1u) << ((start + i) % 8u)));
    }
    return MODLET_OK;
}

static modlet_err_t write_registers(void *ctx, uint16_t start, uint16_t quantity,
                                    const uint16_t *values) {
    uint16_t i;

    (void)ctx;
    if (start > REGISTER_POINTS || quantity > REGISTER_POINTS - start) {
        return MODLET_ERR_ADDRESS;
    }
    for (i = 0; i < quantity; i++) {
        register_data[start + i] = values[i];
    }
    return MODLET_OK;
}

static modlet_err_t read_file_record(void *ctx, uint16_t file_number, uint16_t record_number,
                                     uint16_t record_length, uint16_t *registers) {
    (void)file_number;
    return read_registers(ctx, record_number, record_length, registers);
}

static modlet_err_t write_file_record(void *ctx, uint16_t file_number, uint16_t record_number,
                                      uint16_t record_length, const uint16_t *registers) {
    (void)file_number;
    return write_registers(ctx, record_number, record_length, registers);
}

static void fuzz_read_registers(const uint8_t *data, size_t len, uint8_t function) {
    modlet_read_registers_request_t request;
    modlet_read_registers_response_t response;
    uint8_t encoded[MODLET_MAX_PDU];
    size_t encoded_len = 0;

    if (modlet_read_registers_request_decode(data, len, &request) != MODLET_OK ||
        request.function != function || request.quantity == 0u ||
        request.quantity > MODLET_MAX_READ_REGISTERS) {
        return;
    }
    response.function = function;
    response.quantity = request.quantity;
    response.registers = register_data;
    if (modlet_read_registers_response_encode(&response, encoded, sizeof(encoded), &encoded_len) ==
        MODLET_OK) {
        (void)modlet_read_registers_response_decode(encoded, encoded_len, &response,
                                                    register_output, REGISTER_POINTS);
    }
}

static void fuzz_read_bits(const uint8_t *data, size_t len, uint8_t function) {
    modlet_read_bits_request_t request;
    modlet_read_bits_response_t response;
    uint8_t encoded[MODLET_MAX_PDU];
    size_t encoded_len = 0;

    if (modlet_read_bits_request_decode(data, len, &request) != MODLET_OK ||
        request.function != function || request.quantity == 0u ||
        request.quantity > MODLET_MAX_READ_COILS) {
        return;
    }
    response.function = function;
    response.quantity = request.quantity;
    response.bits = bit_data;
    if (modlet_read_bits_response_encode(&response, encoded, sizeof(encoded), &encoded_len) ==
        MODLET_OK) {
        (void)modlet_read_bits_response_decode(encoded, encoded_len, &response, request.quantity,
                                               bit_output, sizeof(bit_output));
    }
}

static void fuzz_write_single(const uint8_t *data, size_t len, uint8_t function) {
    modlet_write_single_request_t request;
    modlet_write_single_response_t response;
    uint8_t encoded[MODLET_MAX_PDU];
    size_t encoded_len = 0;

    if (modlet_write_single_request_decode(data, len, &request) != MODLET_OK ||
        request.function != function) {
        return;
    }
    response.function = request.function;
    response.address = request.address;
    response.value = request.value;
    if (modlet_write_single_response_encode(&response, encoded, sizeof(encoded), &encoded_len) ==
        MODLET_OK) {
        (void)modlet_write_single_response_decode(encoded, encoded_len, &response);
    }
}

static void fuzz_mask_write_register(const uint8_t *data, size_t len) {
    modlet_mask_write_register_request_t request;
    modlet_mask_write_register_response_t response;
    uint8_t encoded[MODLET_MAX_PDU];
    size_t encoded_len = 0;

    if (modlet_mask_write_register_request_decode(data, len, &request) != MODLET_OK) {
        return;
    }
    response.function = request.function;
    response.address = request.address;
    response.and_mask = request.and_mask;
    response.or_mask = request.or_mask;
    if (modlet_mask_write_register_response_encode(&response, encoded, sizeof(encoded),
                                                   &encoded_len) == MODLET_OK) {
        (void)modlet_mask_write_register_response_decode(encoded, encoded_len, &response);
    }
}

static void fuzz_write_coils(const uint8_t *data, size_t len) {
    modlet_write_multiple_coils_request_t request;
    modlet_write_multiple_response_t response;
    uint8_t values[(MODLET_MAX_WRITE_COILS + 7u) / 8u];
    uint8_t encoded[MODLET_MAX_PDU];
    size_t encoded_len = 0;

    if (modlet_write_multiple_coils_request_decode(data, len, &request, values, sizeof(values)) !=
        MODLET_OK) {
        return;
    }
    response.function = request.function;
    response.start = request.start;
    response.quantity = request.quantity;
    if (modlet_write_multiple_response_encode(&response, encoded, sizeof(encoded), &encoded_len) ==
        MODLET_OK) {
        (void)modlet_write_multiple_response_decode(encoded, encoded_len, &response);
    }
}

static void fuzz_write_registers(const uint8_t *data, size_t len) {
    modlet_write_multiple_registers_request_t request;
    modlet_write_multiple_response_t response;
    uint16_t values[MODLET_MAX_WRITE_REGISTERS];
    uint8_t encoded[MODLET_MAX_PDU];
    size_t encoded_len = 0;

    if (modlet_write_multiple_registers_request_decode(data, len, &request, values,
                                                       MODLET_MAX_WRITE_REGISTERS) != MODLET_OK) {
        return;
    }
    response.function = request.function;
    response.start = request.start;
    response.quantity = request.quantity;
    if (modlet_write_multiple_response_encode(&response, encoded, sizeof(encoded), &encoded_len) ==
        MODLET_OK) {
        (void)modlet_write_multiple_response_decode(encoded, encoded_len, &response);
    }
}

static void fuzz_read_write_registers(const uint8_t *data, size_t len) {
    modlet_read_write_registers_request_t request;
    modlet_read_write_registers_response_t response;
    uint16_t values[MODLET_MAX_FC17_WRITE_REGISTERS];
    uint8_t encoded[MODLET_MAX_PDU];
    size_t encoded_len = 0;

    if (modlet_read_write_registers_request_decode(data, len, &request, values,
                                                   MODLET_MAX_FC17_WRITE_REGISTERS) != MODLET_OK) {
        return;
    }
    response.function = request.function;
    response.quantity = request.read_quantity;
    response.registers = register_data;
    if (modlet_read_write_registers_response_encode(&response, encoded, sizeof(encoded),
                                                    &encoded_len) == MODLET_OK) {
        (void)modlet_read_write_registers_response_decode(encoded, encoded_len, &response,
                                                          register_output, REGISTER_POINTS);
    }
}

static void fuzz_read_file_record(const uint8_t *data, size_t len) {
    modlet_read_file_record_request_t request;
    modlet_read_file_record_subrequest_t subrequests[MODLET_MAX_FC14_SUBREQUESTS];
    modlet_read_file_record_response_t response;
    modlet_read_file_record_subresponse_t subresponses[MODLET_MAX_FC14_SUBREQUESTS];
    modlet_read_file_record_subresponse_t decoded_subresponses[MODLET_MAX_FC14_SUBRESPONSES];
    uint16_t decoded_registers[MODLET_MAX_READ_REGISTERS];
    uint8_t encoded[MODLET_MAX_PDU];
    size_t encoded_len = 0u;
    size_t i;

    if (modlet_read_file_record_request_decode(data, len, &request, subrequests,
                                               MODLET_MAX_FC14_SUBREQUESTS) == MODLET_OK) {
        response.function = request.function;
        response.count = request.count;
        response.subresponses = subresponses;
        for (i = 0u; i < request.count; i++) {
            subresponses[i].record_length = request.subrequests[i].record_length;
            subresponses[i].registers = register_data;
        }
        if (modlet_read_file_record_response_encode(&response, encoded, sizeof(encoded),
                                                    &encoded_len) == MODLET_OK) {
            (void)modlet_read_file_record_response_decode(
                encoded, encoded_len, &response, decoded_subresponses, MODLET_MAX_FC14_SUBRESPONSES,
                decoded_registers, MODLET_MAX_READ_REGISTERS);
        }
    }
    (void)modlet_read_file_record_response_decode(data, len, &response, decoded_subresponses,
                                                  MODLET_MAX_FC14_SUBRESPONSES, decoded_registers,
                                                  MODLET_MAX_READ_REGISTERS);
}

static void fuzz_write_file_record(const uint8_t *data, size_t len) {
    modlet_write_file_record_request_t request;
    modlet_write_file_record_subrequest_t subrequests[MODLET_MAX_FC15_SUBREQUESTS];
    modlet_write_file_record_response_t response;
    modlet_write_file_record_response_subrequest_t subresponses[MODLET_MAX_FC15_SUBREQUESTS];
    uint16_t registers[MODLET_MAX_FC15_RECORDS];
    modlet_write_file_record_response_subrequest_t
        decoded_subresponses[MODLET_MAX_FC15_SUBREQUESTS];
    uint16_t decoded_registers[MODLET_MAX_FC15_RECORDS];
    uint8_t encoded[MODLET_MAX_PDU];
    size_t encoded_len = 0u;
    size_t i;

    if (modlet_write_file_record_request_decode(data, len, &request, subrequests,
                                                MODLET_MAX_FC15_SUBREQUESTS, registers,
                                                MODLET_MAX_FC15_RECORDS) == MODLET_OK) {
        response.function = request.function;
        response.count = request.count;
        response.subresponses = subresponses;
        for (i = 0u; i < request.count; i++) {
            subresponses[i].file_number = request.subrequests[i].file_number;
            subresponses[i].record_number = request.subrequests[i].record_number;
            subresponses[i].record_length = request.subrequests[i].record_length;
            subresponses[i].registers = request.subrequests[i].registers;
        }
        if (modlet_write_file_record_response_encode(&response, encoded, sizeof(encoded),
                                                     &encoded_len) == MODLET_OK) {
            (void)modlet_write_file_record_response_decode(
                encoded, encoded_len, &response, decoded_subresponses, MODLET_MAX_FC15_SUBREQUESTS,
                decoded_registers, MODLET_MAX_FC15_RECORDS);
        }
    }
    (void)modlet_write_file_record_response_decode(data, len, &response, decoded_subresponses,
                                                   MODLET_MAX_FC15_SUBREQUESTS, decoded_registers,
                                                   MODLET_MAX_FC15_RECORDS);
}

#if MODLET_ENABLE_DEVICE_ID
static void fuzz_device_id(const uint8_t *data, size_t len) {
    modlet_read_device_id_request_t request;
    modlet_read_device_id_response_t response;
    modlet_device_id_object_t objects[8];
    uint8_t encoded[MODLET_MAX_PDU];
    size_t encoded_len = 0;

    if (modlet_read_device_id_request_decode(data, len, &request) == MODLET_OK) {
        response.function = request.function;
        response.mei = MODLET_MEI_READ_DEVICE_IDENTIFICATION;
        response.read_code = MODLET_DEVID_EXTENDED;
        response.conformity = (uint8_t)(MODLET_DEVID_INDIVIDUAL_ACCESS | MODLET_DEVID_EXTENDED);
        response.more_follows = 0u;
        response.next_object_id = 0u;
        response.count = 4u;
        response.objects = fuzz_device_objects;
        if (modlet_read_device_id_response_encode(&response, encoded, sizeof(encoded),
                                                  &encoded_len) == MODLET_OK) {
            (void)modlet_read_device_id_response_decode(encoded, encoded_len, &response, objects,
                                                        8u);
        }
    }
    (void)modlet_read_device_id_response_decode(data, len, &response, objects, 8u);
}
#endif

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    modlet_server_callbacks_t callbacks;
    modlet_server_t server;
    modlet_pdu_t pdu;
    uint8_t response[MODLET_MAX_PDU];
    size_t response_len = 0;

    if (size == 0u || size > MODLET_MAX_PDU) {
        return 0;
    }
    pdu.data = data;
    pdu.len = (size_t)size;

    callbacks.ctx = NULL;
    callbacks.read_coils = read_bits;
    callbacks.read_discrete_inputs = read_bits;
    callbacks.read_holding_registers = read_registers;
    callbacks.read_input_registers = read_registers;
    callbacks.write_single_coil = write_single;
    callbacks.write_single_register = write_single;
    callbacks.write_multiple_coils = write_coils;
    callbacks.write_multiple_registers = write_registers;
    callbacks.read_file_record = read_file_record;
    callbacks.write_file_record = write_file_record;
    callbacks.device_id = &fuzz_device_table;
    if (modlet_server_init(&server, &callbacks) == MODLET_OK) {
        (void)modlet_server_process(&server, &pdu, response, sizeof(response), &response_len);
    }

    if (data[0] & MODLET_EXCEPTION_FLAG) {
        modlet_exception_response_t exception;

        (void)modlet_exception_response_decode(data, (size_t)size, &exception);
        return 0;
    }
    switch (data[0]) {
    case MODLET_FC_READ_COILS:
    case MODLET_FC_READ_DISCRETE_INPUTS:
        fuzz_read_bits(data, (size_t)size, data[0]);
        break;
    case MODLET_FC_READ_HOLDING_REGISTERS:
    case MODLET_FC_READ_INPUT_REGISTERS:
        fuzz_read_registers(data, (size_t)size, data[0]);
        break;
    case MODLET_FC_WRITE_SINGLE_COIL:
    case MODLET_FC_WRITE_SINGLE_REGISTER:
        fuzz_write_single(data, (size_t)size, data[0]);
        break;
    case MODLET_FC_MASK_WRITE_REGISTER:
        fuzz_mask_write_register(data, (size_t)size);
        break;
    case MODLET_FC_WRITE_MULTIPLE_COILS:
        fuzz_write_coils(data, (size_t)size);
        break;
    case MODLET_FC_WRITE_MULTIPLE_REGISTERS:
        fuzz_write_registers(data, (size_t)size);
        break;
    case MODLET_FC_READ_FILE_RECORD:
        fuzz_read_file_record(data, (size_t)size);
        break;
    case MODLET_FC_WRITE_FILE_RECORD:
        fuzz_write_file_record(data, (size_t)size);
        break;
    case MODLET_FC_READ_WRITE_MULTIPLE_REGISTERS:
        fuzz_read_write_registers(data, (size_t)size);
        break;
#if MODLET_ENABLE_DEVICE_ID
    case MODLET_FC_READ_DEVICE_IDENTIFICATION:
        fuzz_device_id(data, (size_t)size);
        break;
#endif
    default:
        break;
    }
    return 0;
}
