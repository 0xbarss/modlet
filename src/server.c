#include "types.h"

#include "modlet/modlet.h"

static u8 request_exception_code(modlet_err_t status) {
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

static u8 callback_exception_code(modlet_err_t status) {
    if (status == MODLET_ERR_ADDRESS) {
        return MODLET_EXC_ILLEGAL_DATA_ADDRESS;
    }
    if (status == MODLET_ERR_VALUE) {
        return MODLET_EXC_ILLEGAL_DATA_VALUE;
    }
    return MODLET_EXC_SERVER_DEVICE_FAILURE;
}

static modlet_err_t respond_exception(u8 function, u8 code, u8 *buf, usize cap, usize *len) {
    modlet_exception_response_t response;

    response.function = function;
    response.code = code;
    return modlet_exception_response_encode(&response, buf, cap, len);
}

static modlet_err_t respond_request_error(u8 function, modlet_err_t status, u8 *buf, usize cap,
                                          usize *len) {
    u8 code = request_exception_code(status);

    if (code == 0u) {
        return status;
    }
    return respond_exception(function, code, buf, cap, len);
}

static modlet_err_t respond_callback_error(u8 function, modlet_err_t status, u8 *buf, usize cap,
                                           usize *len) {
    return respond_exception(function, callback_exception_code(status), buf, cap, len);
}

static modlet_server_read_bits_fn select_read_bits(const modlet_server_t *server, u8 function) {
    if (function == MODLET_FC_READ_COILS) {
        return server->callbacks.read_coils;
    }
    return server->callbacks.read_discrete_inputs;
}

static modlet_server_read_registers_fn select_read_registers(const modlet_server_t *server,
                                                             u8 function) {
    if (function == MODLET_FC_READ_HOLDING_REGISTERS) {
        return server->callbacks.read_holding_registers;
    }
    return server->callbacks.read_input_registers;
}

static modlet_err_t process_read_bits(modlet_server_t *server, u8 function,
                                      const modlet_pdu_t *request, u8 *buf, usize cap, usize *len) {
    modlet_read_bits_request_t decoded;
    modlet_read_bits_response_t response;
    modlet_server_read_bits_fn callback;
    modlet_err_t status;

    status = modlet_read_bits_request_decode(request->data, request->len, &decoded);
    if (status != MODLET_OK) {
        return respond_request_error(function, status, buf, cap, len);
    }

    callback = select_read_bits(server, function);
    if (callback == NULL) {
        return respond_exception(function, MODLET_EXC_ILLEGAL_FUNCTION, buf, cap, len);
    }
    if (cap < 5u) {
        return MODLET_ERR_BUFFER_TOO_SMALL;
    }

    status = callback(server->callbacks.ctx, decoded.start, decoded.quantity, server->scratch.bits);
    if (status != MODLET_OK) {
        return respond_callback_error(function, status, buf, cap, len);
    }

    response.function = function;
    response.quantity = decoded.quantity;
    response.bits = server->scratch.bits;
    return modlet_read_bits_response_encode(&response, buf, cap, len);
}

static modlet_err_t process_read_registers(modlet_server_t *server, u8 function,
                                           const modlet_pdu_t *request, u8 *buf, usize cap,
                                           usize *len) {
    modlet_read_registers_request_t decoded;
    modlet_read_registers_response_t response;
    modlet_server_read_registers_fn callback;
    modlet_err_t status;

    status = modlet_read_registers_request_decode(request->data, request->len, &decoded);
    if (status != MODLET_OK) {
        return respond_request_error(function, status, buf, cap, len);
    }

    callback = select_read_registers(server, function);
    if (callback == NULL) {
        return respond_exception(function, MODLET_EXC_ILLEGAL_FUNCTION, buf, cap, len);
    }
    if (cap < 5u) {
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

static modlet_err_t process_write_single(modlet_server_t *server, u8 function,
                                         const modlet_pdu_t *request, u8 *buf, usize cap,
                                         usize *len) {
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

static modlet_err_t process_write_multiple_coils(modlet_server_t *server, u8 function,
                                                 const modlet_pdu_t *request, u8 *buf, usize cap,
                                                 usize *len) {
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

static modlet_err_t process_write_multiple_registers(modlet_server_t *server, u8 function,
                                                     const modlet_pdu_t *request, u8 *buf,
                                                     usize cap, usize *len) {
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

static modlet_err_t process_read_write_registers(modlet_server_t *server, u8 function,
                                                 const modlet_pdu_t *request, u8 *buf, usize cap,
                                                 usize *len) {
    modlet_read_write_registers_request_t decoded;
    modlet_read_write_registers_response_t response;
    modlet_server_read_registers_fn read_callback;
    modlet_server_write_multiple_registers_fn write_callback;
    usize required;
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
    required = 2u + (usize)decoded.read_quantity * 2u;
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

modlet_err_t modlet_server_init(modlet_server_t *server,
                                const modlet_server_callbacks_t *callbacks) {
    if (server == NULL || callbacks == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }

    server->callbacks = *callbacks;
    return MODLET_OK;
}

modlet_err_t modlet_server_process(modlet_server_t *server, const modlet_pdu_t *request, u8 *buf,
                                   usize cap, usize *len) {
    u8 function;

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
    case MODLET_FC_WRITE_MULTIPLE_COILS:
        return process_write_multiple_coils(server, function, request, buf, cap, len);
    case MODLET_FC_WRITE_MULTIPLE_REGISTERS:
        return process_write_multiple_registers(server, function, request, buf, cap, len);
    case MODLET_FC_READ_WRITE_MULTIPLE_REGISTERS:
        return process_read_write_registers(server, function, request, buf, cap, len);
    default:
        return respond_exception(function, MODLET_EXC_ILLEGAL_FUNCTION, buf, cap, len);
    }
}
