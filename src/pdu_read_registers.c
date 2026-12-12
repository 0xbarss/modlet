#include "types.h"

#include "bytes.h"
#include "cursor.h"
#include "modlet/modlet.h"

static int is_read_registers_function(u8 function) {
    return function == MODLET_FC_READ_HOLDING_REGISTERS ||
           function == MODLET_FC_READ_INPUT_REGISTERS;
}

modlet_err_t modlet_read_registers_request_encode(const modlet_read_registers_request_t *request,
                                                  u8 *buf, usize cap, usize *len) {
    modlet_writer_t writer;

    if (request == NULL || buf == NULL || len == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    if (!is_read_registers_function(request->function)) {
        return MODLET_ERR_UNSUPPORTED_FUNCTION;
    }
    if (request->quantity < 1u || request->quantity > MODLET_MAX_READ_REGISTERS) {
        return MODLET_ERR_QUANTITY;
    }
    if ((u32)request->start + (u32)request->quantity > 0x10000u) {
        return MODLET_ERR_ADDRESS;
    }
    if (cap < 5u) {
        return MODLET_ERR_BUFFER_TOO_SMALL;
    }

    modlet_writer_init(&writer, buf, cap);
    modlet_writer_put_u8(&writer, request->function);
    modlet_writer_put_u16(&writer, request->start);
    modlet_writer_put_u16(&writer, request->quantity);
    if (modlet_writer_status(&writer) != MODLET_OK) {
        return modlet_writer_status(&writer);
    }

    *len = modlet_writer_size(&writer);
    return MODLET_OK;
}

modlet_err_t modlet_read_registers_request_decode(const u8 *buf, usize len,
                                                  modlet_read_registers_request_t *request) {
    modlet_reader_t reader;
    u8 function;
    u16 start;
    u16 quantity;

    if (request == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }

    modlet_reader_init(&reader, buf, len);
    function = modlet_reader_get_u8(&reader);
    start = modlet_reader_get_u16(&reader);
    quantity = modlet_reader_get_u16(&reader);
    if (modlet_reader_status(&reader) != MODLET_OK) {
        return modlet_reader_status(&reader);
    }
    if (modlet_reader_remaining(&reader) != 0u) {
        return MODLET_ERR_MALFORMED;
    }
    if (!is_read_registers_function(function)) {
        return MODLET_ERR_UNSUPPORTED_FUNCTION;
    }
    if (quantity < 1u || quantity > MODLET_MAX_READ_REGISTERS) {
        return MODLET_ERR_QUANTITY;
    }
    if ((u32)start + (u32)quantity > 0x10000u) {
        return MODLET_ERR_ADDRESS;
    }

    request->function = function;
    request->start = start;
    request->quantity = quantity;
    return MODLET_OK;
}

modlet_err_t modlet_read_registers_response_encode(const modlet_read_registers_response_t *response,
                                                   u8 *buf, usize cap, usize *len) {
    modlet_writer_t writer;
    usize required;
    u16 i;

    if (response == NULL || buf == NULL || len == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    if (!is_read_registers_function(response->function)) {
        return MODLET_ERR_UNSUPPORTED_FUNCTION;
    }
    if (response->quantity < 1u || response->quantity > MODLET_MAX_READ_REGISTERS) {
        return MODLET_ERR_QUANTITY;
    }
    if (response->registers == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }

    required = 2u + (usize)response->quantity * 2u;
    if (cap < required) {
        return MODLET_ERR_BUFFER_TOO_SMALL;
    }

    modlet_writer_init(&writer, buf, cap);
    modlet_writer_put_u8(&writer, response->function);
    modlet_writer_put_u8(&writer, (u8)(response->quantity * 2u));
    for (i = 0; i < response->quantity; i++) {
        modlet_writer_put_u16(&writer, response->registers[i]);
    }
    if (modlet_writer_status(&writer) != MODLET_OK) {
        return modlet_writer_status(&writer);
    }

    *len = modlet_writer_size(&writer);
    return MODLET_OK;
}

modlet_err_t modlet_read_registers_response_decode(const u8 *buf, usize len,
                                                   modlet_read_registers_response_t *response,
                                                   u16 *registers, usize cap) {
    modlet_reader_t reader;
    const u8 *values;
    u8 function;
    u8 byte_count;
    u16 quantity;
    u16 i;

    if (response == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }

    modlet_reader_init(&reader, buf, len);
    function = modlet_reader_get_u8(&reader);
    byte_count = modlet_reader_get_u8(&reader);
    if (modlet_reader_status(&reader) != MODLET_OK) {
        return modlet_reader_status(&reader);
    }
    if (!is_read_registers_function(function)) {
        return MODLET_ERR_UNSUPPORTED_FUNCTION;
    }
    if ((byte_count & 1u) != 0u) {
        return MODLET_ERR_MALFORMED;
    }

    quantity = (u16)(byte_count / 2u);
    if (quantity < 1u || quantity > MODLET_MAX_READ_REGISTERS) {
        return MODLET_ERR_QUANTITY;
    }

    values = modlet_reader_take(&reader, byte_count);
    if (values == NULL) {
        return modlet_reader_status(&reader);
    }
    if (modlet_reader_remaining(&reader) != 0u) {
        return MODLET_ERR_MALFORMED;
    }
    if (registers == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    if ((usize)quantity > cap) {
        return MODLET_ERR_BUFFER_TOO_SMALL;
    }

    for (i = 0; i < quantity; i++) {
        registers[i] = modlet_be16_get(values + (usize)i * 2u);
    }

    response->function = function;
    response->quantity = quantity;
    response->registers = registers;
    return MODLET_OK;
}
