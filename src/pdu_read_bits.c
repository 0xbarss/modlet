#include "modlet/types.h"

#include "cursor.h"
#include "modlet/modlet.h"
#include "validate.h"

static int is_read_bits_function(u8 function) {
    return function == MODLET_FC_READ_COILS || function == MODLET_FC_READ_DISCRETE_INPUTS;
}

modlet_err_t modlet_read_bits_request_encode(const modlet_read_bits_request_t *request, u8 *buf,
                                             usize cap, usize *len) {
    modlet_writer_t writer;

    if (request == NULL || buf == NULL || len == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    if (!is_read_bits_function(request->function)) {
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

modlet_err_t modlet_read_bits_request_decode(const u8 *buf, usize len,
                                             modlet_read_bits_request_t *request) {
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
    if (!is_read_bits_function(function)) {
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

modlet_err_t modlet_read_bits_response_encode(const modlet_read_bits_response_t *response, u8 *buf,
                                              usize cap, usize *len) {
    modlet_writer_t writer;
    usize byte_count;
    usize required;

    if (response == NULL || buf == NULL || len == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    if (!is_read_bits_function(response->function)) {
        return MODLET_ERR_UNSUPPORTED_FUNCTION;
    }
    if (!modlet_quantity_valid(response->function, response->quantity)) {
        return MODLET_ERR_QUANTITY;
    }
    if (response->bits == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }

    byte_count = modlet_bit_byte_count(response->quantity);
    required = 2u + byte_count;
    if (cap < required) {
        return MODLET_ERR_BUFFER_TOO_SMALL;
    }

    modlet_writer_init(&writer, buf, cap);
    modlet_writer_put_u8(&writer, response->function);
    modlet_writer_put_u8(&writer, (u8)byte_count);
    modlet_writer_put(&writer, response->bits, byte_count);
    if (modlet_writer_status(&writer) != MODLET_OK) {
        return modlet_writer_status(&writer);
    }

    modlet_clear_padding_bits(buf + 2u, byte_count, response->quantity);
    *len = modlet_writer_size(&writer);
    return MODLET_OK;
}

modlet_err_t modlet_read_bits_response_decode(const u8 *buf, usize len,
                                              modlet_read_bits_response_t *response, u16 quantity,
                                              u8 *bits, usize cap) {
    modlet_reader_t reader;
    const u8 *values;
    u8 function;
    u8 byte_count;
    usize expected;
    usize i;

    if (response == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    if (!modlet_quantity_valid(MODLET_FC_READ_COILS, quantity)) {
        return MODLET_ERR_QUANTITY;
    }

    modlet_reader_init(&reader, buf, len);
    function = modlet_reader_get_u8(&reader);
    byte_count = modlet_reader_get_u8(&reader);
    if (modlet_reader_status(&reader) != MODLET_OK) {
        return modlet_reader_status(&reader);
    }
    if (!is_read_bits_function(function)) {
        return MODLET_ERR_UNSUPPORTED_FUNCTION;
    }

    expected = modlet_bit_byte_count(quantity);
    if ((usize)byte_count != expected) {
        return MODLET_ERR_MALFORMED;
    }

    values = modlet_reader_take(&reader, expected);
    if (values == NULL) {
        return modlet_reader_status(&reader);
    }
    if (modlet_reader_remaining(&reader) != 0u) {
        return MODLET_ERR_MALFORMED;
    }
    if (bits == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    if (expected > cap) {
        return MODLET_ERR_BUFFER_TOO_SMALL;
    }

    for (i = 0; i < expected; i++) {
        bits[i] = values[i];
    }
    modlet_clear_padding_bits(bits, expected, quantity);

    response->function = function;
    response->quantity = quantity;
    response->bits = bits;
    return MODLET_OK;
}
