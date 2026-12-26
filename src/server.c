#include "modlet/types.h"

#include <string.h>

#include "bytes.h"
#include "cursor.h"
#include "modlet/modlet.h"
#include "validate.h"

static uint8_t request_exception_code(modlet_err_t status) {
    switch (status) {
    case MODLET_ERR_UNSUPPORTED_FUNCTION:
        return MODLET_EXC_ILLEGAL_FUNCTION;
    case MODLET_ERR_ADDRESS:
        return MODLET_EXC_ILLEGAL_DATA_ADDRESS;
    case MODLET_ERR_QUANTITY:
    case MODLET_ERR_VALUE:
    case MODLET_ERR_MALFORMED:
    case MODLET_ERR_TRUNCATED:
        return MODLET_EXC_ILLEGAL_DATA_VALUE;
    default:
        return 0u;
    }
}

static uint8_t callback_exception_code(modlet_err_t status) {
    if (status == MODLET_ERR_ADDRESS) {
        return MODLET_EXC_ILLEGAL_DATA_ADDRESS;
    }
    if (status == MODLET_ERR_VALUE) {
        return MODLET_EXC_ILLEGAL_DATA_VALUE;
    }
    return MODLET_EXC_SERVER_DEVICE_FAILURE;
}

static modlet_err_t respond_exception(uint8_t function, uint8_t code, uint8_t *buf, size_t cap,
                                      size_t *len) {
    modlet_exception_response_t response;

    response.function = function;
    response.code = code;
    return modlet_exception_response_encode(&response, buf, cap, len);
}

static modlet_err_t respond_request_error(uint8_t function, modlet_err_t status, uint8_t *buf,
                                          size_t cap, size_t *len) {
    uint8_t code = request_exception_code(status);

    if (code == 0u) {
        return status;
    }
    return respond_exception(function, code, buf, cap, len);
}

static modlet_err_t respond_callback_error(uint8_t function, modlet_err_t status, uint8_t *buf,
                                           size_t cap, size_t *len) {
    return respond_exception(function, callback_exception_code(status), buf, cap, len);
}

static modlet_server_read_bits_fn select_read_bits(const modlet_server_t *server,
                                                   uint8_t function) {
    if (function == MODLET_FC_READ_COILS) {
        return server->callbacks.read_coils;
    }
    return server->callbacks.read_discrete_inputs;
}

static modlet_server_read_registers_fn select_read_registers(const modlet_server_t *server,
                                                             uint8_t function) {
    if (function == MODLET_FC_READ_HOLDING_REGISTERS) {
        return server->callbacks.read_holding_registers;
    }
    return server->callbacks.read_input_registers;
}

static modlet_err_t process_read_bits(modlet_server_t *server, uint8_t function,
                                      const modlet_pdu_t *request, uint8_t *buf, size_t cap,
                                      size_t *len) {
    modlet_read_bits_request_t decoded;
    modlet_read_bits_response_t response;
    modlet_server_read_bits_fn callback;
    size_t required;
    modlet_err_t status;

    status = modlet_read_bits_request_decode(request->data, request->len, &decoded);
    if (status != MODLET_OK) {
        return respond_request_error(function, status, buf, cap, len);
    }

    callback = select_read_bits(server, function);
    if (callback == NULL) {
        return respond_exception(function, MODLET_EXC_ILLEGAL_FUNCTION, buf, cap, len);
    }
    required = 2u + modlet_bit_byte_count(decoded.quantity);
    if (cap < required) {
        return MODLET_ERR_BUFFER_TOO_SMALL;
    }

    /* Zero scratch buffer before callback to prevent stale data exposure. */
    memset(server->scratch.bits, 0, modlet_bit_byte_count(decoded.quantity));

    status = callback(server->callbacks.ctx, decoded.start, decoded.quantity, server->scratch.bits);
    if (status != MODLET_OK) {
        return respond_callback_error(function, status, buf, cap, len);
    }

    response.function = function;
    response.quantity = decoded.quantity;
    response.bits = server->scratch.bits;
    return modlet_read_bits_response_encode(&response, buf, cap, len);
}

static modlet_err_t process_read_registers(modlet_server_t *server, uint8_t function,
                                           const modlet_pdu_t *request, uint8_t *buf, size_t cap,
                                           size_t *len) {
    modlet_read_registers_request_t decoded;
    modlet_read_registers_response_t response;
    modlet_server_read_registers_fn callback;
    size_t required;
    modlet_err_t status;

    status = modlet_read_registers_request_decode(request->data, request->len, &decoded);
    if (status != MODLET_OK) {
        return respond_request_error(function, status, buf, cap, len);
    }

    callback = select_read_registers(server, function);
    if (callback == NULL) {
        return respond_exception(function, MODLET_EXC_ILLEGAL_FUNCTION, buf, cap, len);
    }
    required = 2u + (size_t)decoded.quantity * 2u;
    if (cap < required) {
        return MODLET_ERR_BUFFER_TOO_SMALL;
    }

    status =
        callback(server->callbacks.ctx, decoded.start, decoded.quantity, server->scratch.registers);
    if (status != MODLET_OK) {
        return respond_callback_error(function, status, buf, cap, len);
    }

    response.function = function;
    response.quantity = decoded.quantity;
    response.registers = server->scratch.registers;
    return modlet_read_registers_response_encode(&response, buf, cap, len);
}

static modlet_err_t process_write_single(modlet_server_t *server, uint8_t function,
                                         const modlet_pdu_t *request, uint8_t *buf, size_t cap,
                                         size_t *len) {
    modlet_write_single_request_t decoded;
    modlet_write_single_response_t response;
    modlet_server_write_single_fn callback;
    modlet_err_t status;

    status = modlet_write_single_request_decode(request->data, request->len, &decoded);
    if (status != MODLET_OK) {
        return respond_request_error(function, status, buf, cap, len);
    }

    callback = function == MODLET_FC_WRITE_SINGLE_COIL ? server->callbacks.write_single_coil
                                                       : server->callbacks.write_single_register;
    if (callback == NULL) {
        return respond_exception(function, MODLET_EXC_ILLEGAL_FUNCTION, buf, cap, len);
    }
    if (cap < 5u) {
        return MODLET_ERR_BUFFER_TOO_SMALL;
    }

    status = callback(server->callbacks.ctx, decoded.address, decoded.value);
    if (status != MODLET_OK) {
        return respond_callback_error(function, status, buf, cap, len);
    }

    response.function = function;
    response.address = decoded.address;
    response.value = decoded.value;
    return modlet_write_single_response_encode(&response, buf, cap, len);
}

static modlet_err_t process_mask_write_register(modlet_server_t *server, uint8_t function,
                                                const modlet_pdu_t *request, uint8_t *buf,
                                                size_t cap, size_t *len) {
    modlet_mask_write_register_request_t decoded;
    modlet_mask_write_register_response_t response;
    uint16_t value;
    modlet_err_t status;

    status = modlet_mask_write_register_request_decode(request->data, request->len, &decoded);
    if (status != MODLET_OK) {
        return respond_request_error(function, status, buf, cap, len);
    }
    if (server->callbacks.read_holding_registers == NULL ||
        server->callbacks.write_single_register == NULL) {
        return respond_exception(function, MODLET_EXC_ILLEGAL_FUNCTION, buf, cap, len);
    }
    if (cap < 7u) {
        return MODLET_ERR_BUFFER_TOO_SMALL;
    }

    status = server->callbacks.read_holding_registers(server->callbacks.ctx, decoded.address, 1u,
                                                      server->scratch.registers);
    if (status != MODLET_OK) {
        return respond_callback_error(function, status, buf, cap, len);
    }

    value = (uint16_t)((server->scratch.registers[0] & decoded.and_mask) |
                       (decoded.or_mask & (uint16_t)~decoded.and_mask));
    status = server->callbacks.write_single_register(server->callbacks.ctx, decoded.address, value);
    if (status != MODLET_OK) {
        return respond_callback_error(function, status, buf, cap, len);
    }

    response.function = function;
    response.address = decoded.address;
    response.and_mask = decoded.and_mask;
    response.or_mask = decoded.or_mask;
    return modlet_mask_write_register_response_encode(&response, buf, cap, len);
}

static modlet_err_t process_write_multiple_coils(modlet_server_t *server, uint8_t function,
                                                 const modlet_pdu_t *request, uint8_t *buf,
                                                 size_t cap, size_t *len) {
    modlet_write_multiple_coils_request_t decoded;
    modlet_write_multiple_response_t response;
    modlet_err_t status;

    status = modlet_write_multiple_coils_request_decode(
        request->data, request->len, &decoded, server->scratch.bits, sizeof(server->scratch.bits));
    if (status != MODLET_OK) {
        return respond_request_error(function, status, buf, cap, len);
    }
    if (server->callbacks.write_multiple_coils == NULL) {
        return respond_exception(function, MODLET_EXC_ILLEGAL_FUNCTION, buf, cap, len);
    }
    if (cap < 5u) {
        return MODLET_ERR_BUFFER_TOO_SMALL;
    }

    status = server->callbacks.write_multiple_coils(server->callbacks.ctx, decoded.start,
                                                    decoded.quantity, server->scratch.bits);
    if (status != MODLET_OK) {
        return respond_callback_error(function, status, buf, cap, len);
    }

    response.function = function;
    response.start = decoded.start;
    response.quantity = decoded.quantity;
    return modlet_write_multiple_response_encode(&response, buf, cap, len);
}

static modlet_err_t process_write_multiple_registers(modlet_server_t *server, uint8_t function,
                                                     const modlet_pdu_t *request, uint8_t *buf,
                                                     size_t cap, size_t *len) {
    modlet_write_multiple_registers_request_t decoded;
    modlet_write_multiple_response_t response;
    modlet_err_t status;

    status = modlet_write_multiple_registers_request_decode(
        request->data, request->len, &decoded, server->scratch.write_registers,
        sizeof(server->scratch.write_registers) / sizeof(server->scratch.write_registers[0]));
    if (status != MODLET_OK) {
        return respond_request_error(function, status, buf, cap, len);
    }
    if (server->callbacks.write_multiple_registers == NULL) {
        return respond_exception(function, MODLET_EXC_ILLEGAL_FUNCTION, buf, cap, len);
    }
    if (cap < 5u) {
        return MODLET_ERR_BUFFER_TOO_SMALL;
    }

    status = server->callbacks.write_multiple_registers(
        server->callbacks.ctx, decoded.start, decoded.quantity, server->scratch.write_registers);
    if (status != MODLET_OK) {
        return respond_callback_error(function, status, buf, cap, len);
    }

    response.function = function;
    response.start = decoded.start;
    response.quantity = decoded.quantity;
    return modlet_write_multiple_response_encode(&response, buf, cap, len);
}

static modlet_err_t process_read_write_registers(modlet_server_t *server, uint8_t function,
                                                 const modlet_pdu_t *request, uint8_t *buf,
                                                 size_t cap, size_t *len) {
    modlet_read_write_registers_request_t decoded;
    modlet_read_write_registers_response_t response;
    modlet_server_read_registers_fn read_callback;
    modlet_server_write_multiple_registers_fn write_callback;
    size_t required;
    modlet_err_t status;

    status = modlet_read_write_registers_request_decode(
        request->data, request->len, &decoded, server->scratch.write_registers,
        sizeof(server->scratch.write_registers) / sizeof(server->scratch.write_registers[0]));
    if (status != MODLET_OK) {
        return respond_request_error(function, status, buf, cap, len);
    }

    read_callback = server->callbacks.read_holding_registers;
    write_callback = server->callbacks.write_multiple_registers;
    if (read_callback == NULL || write_callback == NULL) {
        return respond_exception(function, MODLET_EXC_ILLEGAL_FUNCTION, buf, cap, len);
    }

    /* Pre-validate the read response size so a short buffer cannot apply the
       write and then fail to answer. */
    required = 2u + (size_t)decoded.read_quantity * 2u;
    if (cap < required) {
        return MODLET_ERR_BUFFER_TOO_SMALL;
    }

    status = write_callback(server->callbacks.ctx, decoded.write_start, decoded.write_quantity,
                            decoded.values);
    if (status != MODLET_OK) {
        return respond_callback_error(function, status, buf, cap, len);
    }
    status = read_callback(server->callbacks.ctx, decoded.read_start, decoded.read_quantity,
                           server->scratch.registers);
    if (status != MODLET_OK) {
        return respond_callback_error(function, status, buf, cap, len);
    }

    response.function = function;
    response.quantity = decoded.read_quantity;
    response.registers = server->scratch.registers;
    return modlet_read_write_registers_response_encode(&response, buf, cap, len);
}

#if MODLET_ENABLE_FILE_RECORDS
static modlet_err_t process_read_file_record(modlet_server_t *server, uint8_t function,
                                             const modlet_pdu_t *request, uint8_t *buf, size_t cap,
                                             size_t *len) {
    modlet_read_file_record_request_t decoded;
    modlet_read_file_record_subrequest_t subrequests[MODLET_MAX_FC14_SUBREQUESTS];
    modlet_writer_t writer;
    size_t required = 2u;
    uint8_t i;
    modlet_err_t status;

    status = modlet_read_file_record_request_decode(request->data, request->len, &decoded,
                                                    subrequests, MODLET_MAX_FC14_SUBREQUESTS);
    if (status != MODLET_OK) {
        return respond_request_error(function, status, buf, cap, len);
    }
    for (i = 0u; i < decoded.count; i++) {
        required += 2u + (size_t)decoded.subrequests[i].record_length * 2u;
    }
    if (required > MODLET_MAX_PDU) {
        return respond_request_error(function, MODLET_ERR_MALFORMED, buf, cap, len);
    }
    if (server->callbacks.read_file_record == NULL) {
        return respond_exception(function, MODLET_EXC_ILLEGAL_FUNCTION, buf, cap, len);
    }
    if (cap < required) {
        return MODLET_ERR_BUFFER_TOO_SMALL;
    }

    modlet_writer_init(&writer, buf, cap);
    modlet_writer_put_u8(&writer, function);
    modlet_writer_put_u8(&writer, (uint8_t)(required - 2u));
    for (i = 0u; i < decoded.count; i++) {
        const modlet_read_file_record_subrequest_t *subrequest = &decoded.subrequests[i];
        uint16_t j;

        status = server->callbacks.read_file_record(
            server->callbacks.ctx, subrequest->file_number, subrequest->record_number,
            subrequest->record_length, server->scratch.registers);
        if (status != MODLET_OK) {
            return respond_callback_error(function, status, buf, cap, len);
        }
        modlet_writer_put_u8(&writer, (uint8_t)(1u + 2u * subrequest->record_length));
        modlet_writer_put_u8(&writer, MODLET_FILE_RECORD_REFERENCE_TYPE);
        for (j = 0u; j < subrequest->record_length; j++) {
            modlet_writer_put_u16(&writer, server->scratch.registers[j]);
        }
    }
    if (modlet_writer_status(&writer) != MODLET_OK) {
        return modlet_writer_status(&writer);
    }
    *len = modlet_writer_size(&writer);
    return MODLET_OK;
}
#endif

#if MODLET_ENABLE_FILE_RECORDS
static modlet_err_t process_write_file_record(modlet_server_t *server, uint8_t function,
                                              const modlet_pdu_t *request, uint8_t *buf, size_t cap,
                                              size_t *len) {
    modlet_writer_t writer;
    size_t required;
    size_t offset = 0u;
    size_t reg_offset = 0u;
    size_t count = 0u;
    size_t total_registers = 0u;
    uint8_t i;
    modlet_err_t status;

    status = modlet_write_file_record_request_validate(request->data, request->len, &count,
                                                       &total_registers);
    if (status != MODLET_OK) {
        return respond_request_error(function, status, buf, cap, len);
    }
    if (server->callbacks.write_file_record == NULL) {
        return respond_exception(function, MODLET_EXC_ILLEGAL_FUNCTION, buf, cap, len);
    }

    required = request->len;
    if (cap < required) {
        return MODLET_ERR_BUFFER_TOO_SMALL;
    }
    if (total_registers >
        sizeof(server->scratch.write_registers) / sizeof(server->scratch.write_registers[0])) {
        return MODLET_ERR_BUFFER_TOO_SMALL;
    }

    modlet_writer_init(&writer, buf, cap);
    modlet_writer_put_u8(&writer, function);
    modlet_writer_put_u8(&writer, (uint8_t)(required - 2u));
    for (i = 0u; i < count; i++) {
        const uint8_t *subrequest = request->data + 2u + offset;
        uint16_t record_number = modlet_be16_get(subrequest + 3u);
        uint16_t record_length = modlet_be16_get(subrequest + 5u);
        uint16_t j;

        if (subrequest[0] != MODLET_FILE_RECORD_REFERENCE_TYPE) {
            return respond_request_error(function, MODLET_ERR_VALUE, buf, cap, len);
        }
        for (j = 0u; j < record_length; j++) {
            server->scratch.write_registers[reg_offset + j] =
                modlet_be16_get(subrequest + 7u + (size_t)j * 2u);
        }

        status = server->callbacks.write_file_record(
            server->callbacks.ctx, modlet_be16_get(subrequest + 1u), record_number, record_length,
            server->scratch.write_registers + reg_offset);
        if (status != MODLET_OK) {
            return respond_callback_error(function, status, buf, cap, len);
        }
        modlet_writer_put_u8(&writer, MODLET_FILE_RECORD_REFERENCE_TYPE);
        modlet_writer_put_u16(&writer, modlet_be16_get(subrequest + 1u));
        modlet_writer_put_u16(&writer, record_number);
        modlet_writer_put_u16(&writer, record_length);
        for (j = 0u; j < record_length; j++) {
            modlet_writer_put_u16(&writer, server->scratch.write_registers[reg_offset + j]);
        }

        reg_offset += record_length;
        offset += 7u + (size_t)record_length * 2u;
    }
    if (modlet_writer_status(&writer) != MODLET_OK) {
        return modlet_writer_status(&writer);
    }
    *len = modlet_writer_size(&writer);
    return MODLET_OK;
}
#endif

#if MODLET_ENABLE_DEVICE_ID
static int device_id_table_valid(const modlet_device_id_t *device_id) {
    uint8_t previous_id = 0u;
    uint8_t i;

    if (device_id->conformity < MODLET_DEVID_BASIC ||
        device_id->conformity > MODLET_DEVID_EXTENDED) {
        return 0;
    }
    for (i = 0u; i < device_id->count; i++) {
        const modlet_device_id_object_t *object = &device_id->objects[i];

        if (object->length == 0u || object->length > MODLET_MAX_DEVICE_ID_OBJECT_LENGTH ||
            object->value == NULL ||
            !modlet_device_id_object_allowed(MODLET_DEVID_EXTENDED, object->id) ||
            (object->id >= MODLET_DEVID_VENDOR_URL &&
             object->id <= MODLET_DEVID_USER_APPLICATION_NAME &&
             device_id->conformity < MODLET_DEVID_REGULAR) ||
            (object->id >= 0x80u && device_id->conformity < MODLET_DEVID_EXTENDED) ||
            (i > 0u && object->id <= previous_id)) {
            return 0;
        }
        previous_id = object->id;
    }
    return 1;
}
#endif

#if MODLET_ENABLE_DEVICE_ID
static modlet_err_t process_read_device_id(modlet_server_t *server, uint8_t function,
                                           const modlet_pdu_t *request, uint8_t *buf, size_t cap,
                                           size_t *len) {
    modlet_read_device_id_request_t decoded;
    modlet_read_device_id_response_t response;
    const modlet_device_id_t *device_id;
    const modlet_device_id_object_t *objects;
    size_t used;
    uint8_t start = 0u;
    uint8_t sent = 0u;
    uint8_t more_follows = 0u;
    uint8_t next_object_id = 0u;
    uint8_t level;
    uint8_t i;
    uint8_t j;
    modlet_err_t status;

    status = modlet_read_device_id_request_decode(request->data, request->len, &decoded);
    if (status != MODLET_OK) {
        return respond_request_error(function, status, buf, cap, len);
    }

    device_id = server->callbacks.device_id;
    if (device_id == NULL || device_id->objects == NULL || device_id->count == 0u) {
        return respond_exception(function, MODLET_EXC_ILLEGAL_FUNCTION, buf, cap, len);
    }
    if (!device_id_table_valid(device_id)) {
        return respond_exception(function, MODLET_EXC_SERVER_DEVICE_FAILURE, buf, cap, len);
    }
    objects = device_id->objects;
    level = device_id->conformity;
    if (!modlet_device_id_object_allowed(decoded.read_code, decoded.object_id)) {
        return respond_exception(function, MODLET_EXC_ILLEGAL_DATA_ADDRESS, buf, cap, len);
    }
    start = 0u;
    for (i = 0u; i < device_id->count; i++) {
        if (objects[i].id == decoded.object_id) {
            start = i;
            break;
        }
    }
    if (i == device_id->count) {
        /*
         * Per Modbus App Protocol Spec v1.1b3 §6.21, stream access (read_code
         * 1–3) with a missing object_id restarts enumeration from object 0x00.
         * If object 0x00 is also absent, report exception 02.
         */
        for (i = 0u; i < device_id->count; i++) {
            if (objects[i].id == 0x00u) {
                start = i;
                break;
            }
        }
        if (i == device_id->count) {
            return respond_exception(function, MODLET_EXC_ILLEGAL_DATA_ADDRESS, buf, cap, len);
        }
    }

    if (cap < 7u) {
        return MODLET_ERR_BUFFER_TOO_SMALL;
    }

    /* Objects before start stay unsent; objects after the read-code range are
       not part of this stream. Stop at the response limit and continue with
       more_follows and next_object_id. */
    used = 7u;
    for (j = start; j < device_id->count; j++) {
        const modlet_device_id_object_t *object = &objects[j];

        if (!modlet_device_id_object_allowed(decoded.read_code, object->id)) {
            break;
        }
        if (object->length == 0u || object->length > MODLET_MAX_DEVICE_ID_OBJECT_LENGTH ||
            object->value == NULL) {
            return respond_exception(function, MODLET_EXC_SERVER_DEVICE_FAILURE, buf, cap, len);
        }
        if (2u + (size_t)object->length > MODLET_MAX_PDU - used) {
            more_follows = 0xFFu;
            next_object_id = object->id;
            break;
        }
        if (2u + (size_t)object->length > cap - used) {
            if (sent == 0u) {
                return MODLET_ERR_BUFFER_TOO_SMALL;
            }
            more_follows = 0xFFu;
            next_object_id = object->id;
            break;
        }
        used += 2u + (size_t)object->length;
        sent++;
        if (decoded.read_code == MODLET_DEVID_SPECIFIC) {
            break;
        }
    }
    if (sent == 0u) {
        return respond_exception(function, MODLET_EXC_ILLEGAL_DATA_ADDRESS, buf, cap, len);
    }

    response.function = function;
    response.mei = MODLET_MEI_READ_DEVICE_IDENTIFICATION;
    response.read_code = decoded.read_code;
    response.conformity = (uint8_t)(MODLET_DEVID_INDIVIDUAL_ACCESS | level);
    response.more_follows = more_follows;
    response.next_object_id = next_object_id;
    response.count = sent;
    response.objects = &objects[start];
    return modlet_read_device_id_response_encode(&response, buf, cap, len);
}
#endif

modlet_err_t modlet_server_init(modlet_server_t *server,
                                const modlet_server_callbacks_t *callbacks) {
    if (server == NULL || callbacks == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }

    server->callbacks = *callbacks;
    return MODLET_OK;
}

modlet_err_t modlet_server_process(modlet_server_t *server, const modlet_pdu_t *request,
                                   uint8_t *buf, size_t cap, size_t *len) {
    uint8_t function;

    if (server == NULL || request == NULL || buf == NULL || len == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    if (request->data == NULL && request->len != 0u) {
        return MODLET_ERR_NULL_POINTER;
    }
    if (request->len == 0u) {
        return MODLET_ERR_TRUNCATED;
    }
    if (request->len > MODLET_MAX_PDU) {
        return MODLET_ERR_MALFORMED;
    }

    function = request->data[0];
    if ((function & MODLET_EXCEPTION_FLAG) != 0u) {
        return MODLET_ERR_MALFORMED;
    }

    switch (function) {
    case MODLET_FC_READ_COILS:
    case MODLET_FC_READ_DISCRETE_INPUTS:
        return process_read_bits(server, function, request, buf, cap, len);
    case MODLET_FC_READ_HOLDING_REGISTERS:
    case MODLET_FC_READ_INPUT_REGISTERS:
        return process_read_registers(server, function, request, buf, cap, len);
    case MODLET_FC_WRITE_SINGLE_COIL:
    case MODLET_FC_WRITE_SINGLE_REGISTER:
        return process_write_single(server, function, request, buf, cap, len);
    case MODLET_FC_MASK_WRITE_REGISTER:
        return process_mask_write_register(server, function, request, buf, cap, len);
    case MODLET_FC_WRITE_MULTIPLE_COILS:
        return process_write_multiple_coils(server, function, request, buf, cap, len);
    case MODLET_FC_WRITE_MULTIPLE_REGISTERS:
        return process_write_multiple_registers(server, function, request, buf, cap, len);
#if MODLET_ENABLE_FILE_RECORDS
    case MODLET_FC_READ_FILE_RECORD:
        return process_read_file_record(server, function, request, buf, cap, len);
    case MODLET_FC_WRITE_FILE_RECORD:
        return process_write_file_record(server, function, request, buf, cap, len);
#endif
    case MODLET_FC_READ_WRITE_MULTIPLE_REGISTERS:
        return process_read_write_registers(server, function, request, buf, cap, len);
#if MODLET_ENABLE_DEVICE_ID
    case MODLET_FC_READ_DEVICE_IDENTIFICATION:
        return process_read_device_id(server, function, request, buf, cap, len);
#endif
    default:
        return respond_exception(function, MODLET_EXC_ILLEGAL_FUNCTION, buf, cap, len);
    }
}

#if MODLET_ENABLE_RTU
static int modlet_is_broadcast_write(uint8_t function) {
    return function == MODLET_FC_WRITE_SINGLE_COIL || function == MODLET_FC_WRITE_SINGLE_REGISTER ||
           function == MODLET_FC_WRITE_MULTIPLE_COILS ||
           function == MODLET_FC_WRITE_MULTIPLE_REGISTERS ||
           function == MODLET_FC_MASK_WRITE_REGISTER;
}

/* Process one decoded RTU ADU through the server: filter by unit address,
   handle broadcast (unit 0 → process write, no reply), encode the reply frame.
   Returns MODLET_OK with *frame_len set when a reply frame is ready,
   MODLET_OK with *frame_len == 0 for broadcast (no reply),
   MODLET_ERR_UNIT_ID when the unit address does not match (skip the frame),
   or a negative error code when processing or encoding failed. Allocation-free;
   no I/O; all buffers caller-provided. */
modlet_err_t modlet_server_process_rtu_adu(modlet_server_t *server, uint8_t server_unit,
                                           const modlet_rtu_adu_t *adu, uint8_t *frame, size_t cap,
                                           size_t *frame_len) {
    uint8_t pdu[MODLET_MAX_PDU];
    modlet_pdu_t response = {0};
    size_t response_len = 0u;
    modlet_err_t err;

    if (server == NULL || adu == NULL || frame == NULL || frame_len == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    *frame_len = 0u;

    if (adu->unit == 0u) {
        /* Broadcast: only write function codes are accepted; reads are rejected. */
        uint8_t function = adu->pdu.len > 0u && adu->pdu.data != NULL ? adu->pdu.data[0] : 0u;
        if (!modlet_is_broadcast_write(function)) {
            return MODLET_ERR_INVALID_ARGUMENT;
        }
        err = modlet_server_process(server, &adu->pdu, pdu, sizeof(pdu), &response_len);
        if (err != MODLET_OK) {
            return err;
        }
        return MODLET_OK;
    }

    if (adu->unit != server_unit) {
        return MODLET_ERR_UNIT_ID;
    }

    err = modlet_server_process(server, &adu->pdu, pdu, sizeof(pdu), &response_len);
    if (err != MODLET_OK) {
        return err;
    }

    response.data = pdu;
    response.len = response_len;
    return modlet_rtu_adu_encode(adu->unit, &response, frame, cap, frame_len);
}
#endif

#if MODLET_ENABLE_TCP
/* Process one decoded TCP ADU through the server: filter by unit address,
   process the PDU, and encode the reply frame.
   Returns MODLET_OK with *frame_len set when a reply frame is ready,
   MODLET_ERR_UNIT_ID when the unit address does not match (skip the frame),
   or a negative error code when processing or encoding failed. Allocation-free;
   no I/O; all buffers caller-provided. */
modlet_err_t modlet_server_process_tcp_adu(modlet_server_t *server, uint8_t server_unit,
                                           const modlet_tcp_adu_t *adu, uint8_t *frame, size_t cap,
                                           size_t *frame_len) {
    uint8_t pdu[MODLET_MAX_PDU];
    modlet_pdu_t response = {0};
    size_t response_len = 0u;
    modlet_err_t err;

    if (server == NULL || adu == NULL || frame == NULL || frame_len == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    *frame_len = 0u;

    if (adu->unit != server_unit) {
        return MODLET_ERR_UNIT_ID;
    }

    err = modlet_server_process(server, &adu->pdu, pdu, sizeof(pdu), &response_len);
    if (err != MODLET_OK) {
        return err;
    }

    response.data = pdu;
    response.len = response_len;
    return modlet_tcp_adu_encode(adu->transaction_id, adu->unit, &response, frame, cap, frame_len);
}
#endif
