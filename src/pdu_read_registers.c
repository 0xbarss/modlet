#include "modlet/types.h"

#include "bytes.h"
#include "cursor.h"
#include "modlet/modlet.h"
#include "validate.h"

static int is_read_registers_function(uint8_t function) {
    return function == MODLET_FC_READ_HOLDING_REGISTERS ||
           function == MODLET_FC_READ_INPUT_REGISTERS;
}

modlet_err_t modlet_read_registers_request_encode(const modlet_read_registers_request_t *request,
                                                  uint8_t *buf, size_t cap, size_t *len) {
    modlet_writer_t writer;

    if (request == NULL || buf == NULL || len == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    if (!is_read_registers_function(request->function)) {
        return MODLET_ERR_UNSUPPORTED_FUNCTION;
    }
    if (!modlet_quantity_valid(request->function, request->quantity)) {
        return MODLET_ERR_QUANTITY;
    }
    if (!modlet_address_range_valid(request->start, request->quantity)) {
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

modlet_err_t modlet_read_registers_request_decode(const uint8_t *buf, size_t len,
                                                  modlet_read_registers_request_t *request) {
    modlet_reader_t reader;
    uint8_t function;
    uint16_t start;
    uint16_t quantity;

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
    if (!modlet_quantity_valid(function, quantity)) {
        return MODLET_ERR_QUANTITY;
    }
    if (!modlet_address_range_valid(start, quantity)) {
        return MODLET_ERR_ADDRESS;
    }

    request->function = function;
    request->start = start;
    request->quantity = quantity;
    return MODLET_OK;
}

modlet_err_t modlet_read_registers_response_encode(const modlet_read_registers_response_t *response,
                                                   uint8_t *buf, size_t cap, size_t *len) {
    modlet_writer_t writer;
    size_t required;
    uint16_t i;

    if (response == NULL || buf == NULL || len == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    if (!is_read_registers_function(response->function)) {
        return MODLET_ERR_UNSUPPORTED_FUNCTION;
    }
    if (!modlet_quantity_valid(response->function, response->quantity)) {
        return MODLET_ERR_QUANTITY;
    }
    if (response->registers == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }

    required = 2u + (size_t)response->quantity * 2u;
    if (cap < required) {
        return MODLET_ERR_BUFFER_TOO_SMALL;
    }

    modlet_writer_init(&writer, buf, cap);
    modlet_writer_put_u8(&writer, response->function);
    modlet_writer_put_u8(&writer, (uint8_t)(response->quantity * 2u));
    for (i = 0; i < response->quantity; i++) {
        modlet_writer_put_u16(&writer, response->registers[i]);
    }
    if (modlet_writer_status(&writer) != MODLET_OK) {
        return modlet_writer_status(&writer);
    }

    *len = modlet_writer_size(&writer);
    return MODLET_OK;
}

modlet_err_t modlet_read_registers_response_decode(const uint8_t *buf, size_t len,
                                                   modlet_read_registers_response_t *response,
                                                   uint16_t *registers, size_t cap) {
    modlet_reader_t reader;
    const uint8_t *values;
    uint8_t function;
    uint8_t byte_count;
    uint16_t quantity;
    uint16_t i;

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

    quantity = (uint16_t)(byte_count / 2u);
    if (!modlet_quantity_valid(function, quantity)) {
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
    if ((size_t)quantity > cap) {
        return MODLET_ERR_BUFFER_TOO_SMALL;
    }

    for (i = 0; i < quantity; i++) {
        registers[i] = modlet_be16_get(values + (size_t)i * 2u);
    }

    response->function = function;
    response->quantity = quantity;
    response->registers = registers;
    return MODLET_OK;
}
