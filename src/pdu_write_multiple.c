#include "modlet/types.h"

#include "bytes.h"
#include "cursor.h"
#include "modlet/modlet.h"
#include "validate.h"

static int is_write_multiple_coils_function(uint8_t function) {
    return function == MODLET_FC_WRITE_MULTIPLE_COILS;
}

static int is_write_multiple_registers_function(uint8_t function) {
    return function == MODLET_FC_WRITE_MULTIPLE_REGISTERS;
}

static int is_write_multiple_function(uint8_t function) {
    return is_write_multiple_coils_function(function) ||
           is_write_multiple_registers_function(function);
}

modlet_err_t
modlet_write_multiple_coils_request_encode(const modlet_write_multiple_coils_request_t *request,
                                           uint8_t *buf, size_t cap, size_t *len) {
    modlet_writer_t writer;
    size_t byte_count;
    size_t required;

    if (request == NULL || buf == NULL || len == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    if (!is_write_multiple_coils_function(request->function)) {
        return MODLET_ERR_UNSUPPORTED_FUNCTION;
    }
    if (!modlet_quantity_valid(request->function, request->quantity)) {
        return MODLET_ERR_QUANTITY;
    }
    if (!modlet_address_range_valid(request->start, request->quantity)) {
        return MODLET_ERR_ADDRESS;
    }
    if (request->values == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }

    byte_count = modlet_bit_byte_count(request->quantity);
    required = 6u + byte_count;
    if (cap < required) {
        return MODLET_ERR_BUFFER_TOO_SMALL;
    }

    modlet_writer_init(&writer, buf, cap);
    modlet_writer_put_u8(&writer, request->function);
    modlet_writer_put_u16(&writer, request->start);
    modlet_writer_put_u16(&writer, request->quantity);
    modlet_writer_put_u8(&writer, (uint8_t)byte_count);
    modlet_writer_put(&writer, request->values, byte_count);
    if (modlet_writer_status(&writer) != MODLET_OK) {
        return modlet_writer_status(&writer);
    }

    modlet_clear_padding_bits(buf + 6u, byte_count, request->quantity);
    *len = modlet_writer_size(&writer);
    return MODLET_OK;
}

modlet_err_t
modlet_write_multiple_coils_request_decode(const uint8_t *buf, size_t len,
                                           modlet_write_multiple_coils_request_t *request,
                                           uint8_t *values, size_t cap) {
    modlet_reader_t reader;
    const uint8_t *input;
    uint8_t function;
    uint16_t start;
    uint16_t quantity;
    uint8_t byte_count;
    size_t expected;
    size_t i;

    if (request == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }

    modlet_reader_init(&reader, buf, len);
    function = modlet_reader_get_u8(&reader);
    start = modlet_reader_get_u16(&reader);
    quantity = modlet_reader_get_u16(&reader);
    byte_count = modlet_reader_get_u8(&reader);
    if (modlet_reader_status(&reader) != MODLET_OK) {
        return modlet_reader_status(&reader);
    }
    if (!is_write_multiple_coils_function(function)) {
        return MODLET_ERR_UNSUPPORTED_FUNCTION;
    }
    if (!modlet_quantity_valid(function, quantity)) {
        return MODLET_ERR_QUANTITY;
    }

    expected = modlet_bit_byte_count(quantity);
    if ((size_t)byte_count != expected) {
        return MODLET_ERR_MALFORMED;
    }

    input = modlet_reader_take(&reader, expected);
    if (input == NULL) {
        return modlet_reader_status(&reader);
    }
    if (modlet_reader_remaining(&reader) != 0u) {
        return MODLET_ERR_MALFORMED;
    }
    if (!modlet_address_range_valid(start, quantity)) {
        return MODLET_ERR_ADDRESS;
    }
    if (values == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    if (expected > cap) {
        return MODLET_ERR_BUFFER_TOO_SMALL;
    }

    for (i = 0; i < expected; i++) {
        values[i] = input[i];
    }
    modlet_clear_padding_bits(values, expected, quantity);

    request->function = function;
    request->start = start;
    request->quantity = quantity;
    request->values = values;
    return MODLET_OK;
}

modlet_err_t modlet_write_multiple_registers_request_encode(
    const modlet_write_multiple_registers_request_t *request, uint8_t *buf, size_t cap,
    size_t *len) {
    modlet_writer_t writer;
    size_t required;
    uint16_t i;

    if (request == NULL || buf == NULL || len == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    if (!is_write_multiple_registers_function(request->function)) {
        return MODLET_ERR_UNSUPPORTED_FUNCTION;
    }
    if (!modlet_quantity_valid(request->function, request->quantity)) {
        return MODLET_ERR_QUANTITY;
    }
    if (!modlet_address_range_valid(request->start, request->quantity)) {
        return MODLET_ERR_ADDRESS;
    }
    if (request->values == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }

    required = 6u + (size_t)request->quantity * 2u;
    if (cap < required) {
        return MODLET_ERR_BUFFER_TOO_SMALL;
    }

    modlet_writer_init(&writer, buf, cap);
    modlet_writer_put_u8(&writer, request->function);
    modlet_writer_put_u16(&writer, request->start);
    modlet_writer_put_u16(&writer, request->quantity);
    modlet_writer_put_u8(&writer, (uint8_t)(request->quantity * 2u));
    for (i = 0; i < request->quantity; i++) {
        modlet_writer_put_u16(&writer, request->values[i]);
    }
    if (modlet_writer_status(&writer) != MODLET_OK) {
        return modlet_writer_status(&writer);
    }

    *len = modlet_writer_size(&writer);
    return MODLET_OK;
}

modlet_err_t
modlet_write_multiple_registers_request_decode(const uint8_t *buf, size_t len,
                                               modlet_write_multiple_registers_request_t *request,
                                               uint16_t *values, size_t cap) {
    modlet_reader_t reader;
    const uint8_t *input;
    uint8_t function;
    uint16_t start;
    uint16_t quantity;
    uint8_t byte_count;
    uint16_t i;

    if (request == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }

    modlet_reader_init(&reader, buf, len);
    function = modlet_reader_get_u8(&reader);
    start = modlet_reader_get_u16(&reader);
    quantity = modlet_reader_get_u16(&reader);
    byte_count = modlet_reader_get_u8(&reader);
    if (modlet_reader_status(&reader) != MODLET_OK) {
        return modlet_reader_status(&reader);
    }
    if (!is_write_multiple_registers_function(function)) {
        return MODLET_ERR_UNSUPPORTED_FUNCTION;
    }
    if (!modlet_quantity_valid(function, quantity)) {
        return MODLET_ERR_QUANTITY;
    }
    if ((size_t)byte_count != (size_t)quantity * 2u) {
        return MODLET_ERR_MALFORMED;
    }

    input = modlet_reader_take(&reader, byte_count);
    if (input == NULL) {
        return modlet_reader_status(&reader);
    }
    if (modlet_reader_remaining(&reader) != 0u) {
        return MODLET_ERR_MALFORMED;
    }
    if (!modlet_address_range_valid(start, quantity)) {
        return MODLET_ERR_ADDRESS;
    }
    if (values == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    if ((size_t)quantity > cap) {
        return MODLET_ERR_BUFFER_TOO_SMALL;
    }

    for (i = 0; i < quantity; i++) {
        values[i] = modlet_be16_get(input + (size_t)i * 2u);
    }

    request->function = function;
    request->start = start;
    request->quantity = quantity;
    request->values = values;
    return MODLET_OK;
}

modlet_err_t modlet_write_multiple_response_encode(const modlet_write_multiple_response_t *response,
                                                   uint8_t *buf, size_t cap, size_t *len) {
    modlet_writer_t writer;

    if (response == NULL || buf == NULL || len == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    if (!is_write_multiple_function(response->function)) {
        return MODLET_ERR_UNSUPPORTED_FUNCTION;
    }
    if (!modlet_quantity_valid(response->function, response->quantity)) {
        return MODLET_ERR_QUANTITY;
    }
    if (!modlet_address_range_valid(response->start, response->quantity)) {
        return MODLET_ERR_ADDRESS;
    }
    if (cap < 5u) {
        return MODLET_ERR_BUFFER_TOO_SMALL;
    }

    modlet_writer_init(&writer, buf, cap);
    modlet_writer_put_u8(&writer, response->function);
    modlet_writer_put_u16(&writer, response->start);
    modlet_writer_put_u16(&writer, response->quantity);
    if (modlet_writer_status(&writer) != MODLET_OK) {
        return modlet_writer_status(&writer);
    }

    *len = modlet_writer_size(&writer);
    return MODLET_OK;
}

modlet_err_t modlet_write_multiple_response_decode(const uint8_t *buf, size_t len,
                                                   modlet_write_multiple_response_t *response) {
    modlet_reader_t reader;
    uint8_t function;
    uint16_t start;
    uint16_t quantity;

    if (response == NULL) {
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
    if (!is_write_multiple_function(function)) {
        return MODLET_ERR_UNSUPPORTED_FUNCTION;
    }
    if (!modlet_quantity_valid(function, quantity)) {
        return MODLET_ERR_QUANTITY;
    }
    if (!modlet_address_range_valid(start, quantity)) {
        return MODLET_ERR_ADDRESS;
    }

    response->function = function;
    response->start = start;
    response->quantity = quantity;
    return MODLET_OK;
}
