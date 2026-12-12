#include "types.h"

#include "bytes.h"
#include "cursor.h"
#include "modlet/modlet.h"

static int is_write_multiple_coils_function(u8 function) {
    return function == MODLET_FC_WRITE_MULTIPLE_COILS;
}

static int is_write_multiple_registers_function(u8 function) {
    return function == MODLET_FC_WRITE_MULTIPLE_REGISTERS;
}

static int is_write_multiple_function(u8 function) {
    return is_write_multiple_coils_function(function) ||
           is_write_multiple_registers_function(function);
}

static int is_valid_quantity(u8 function, u16 quantity) {
    if (function == MODLET_FC_WRITE_MULTIPLE_COILS) {
        return quantity >= 1u && quantity <= MODLET_MAX_WRITE_COILS;
    }
    return quantity >= 1u && quantity <= MODLET_MAX_WRITE_REGISTERS;
}

static usize coil_byte_count(u16 quantity) {
    return ((usize)quantity + 7u) / 8u;
}

static void clear_padding_bits(u8 *bytes, usize byte_count, u16 quantity) {
    u16 remainder = (u16)(quantity % 8u);

    if (remainder != 0u) {
        bytes[byte_count - 1u] &= (u8)((1u << remainder) - 1u);
    }
}

modlet_err_t
modlet_write_multiple_coils_request_encode(const modlet_write_multiple_coils_request_t *request,
                                           u8 *buf, usize cap, usize *len) {
    modlet_writer_t writer;
    usize byte_count;
    usize required;

    if (request == NULL || buf == NULL || len == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    if (!is_write_multiple_coils_function(request->function)) {
        return MODLET_ERR_UNSUPPORTED_FUNCTION;
    }
    if (!is_valid_quantity(request->function, request->quantity)) {
        return MODLET_ERR_QUANTITY;
    }
    if ((u32)request->start + (u32)request->quantity > 0x10000u) {
        return MODLET_ERR_ADDRESS;
    }
    if (request->values == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }

    byte_count = coil_byte_count(request->quantity);
    required = 6u + byte_count;
    if (cap < required) {
        return MODLET_ERR_BUFFER_TOO_SMALL;
    }

    modlet_writer_init(&writer, buf, cap);
    modlet_writer_put_u8(&writer, request->function);
    modlet_writer_put_u16(&writer, request->start);
    modlet_writer_put_u16(&writer, request->quantity);
    modlet_writer_put_u8(&writer, (u8)byte_count);
    modlet_writer_put(&writer, request->values, byte_count);
    if (modlet_writer_status(&writer) != MODLET_OK) {
        return modlet_writer_status(&writer);
    }

    clear_padding_bits(buf + 6u, byte_count, request->quantity);
    *len = modlet_writer_size(&writer);
    return MODLET_OK;
}

modlet_err_t
modlet_write_multiple_coils_request_decode(const u8 *buf, usize len,
                                           modlet_write_multiple_coils_request_t *request,
                                           u8 *values, usize cap) {
    modlet_reader_t reader;
    const u8 *input;
    u8 function;
    u16 start;
    u16 quantity;
    u8 byte_count;
    usize expected;
    usize i;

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
    if (!is_valid_quantity(function, quantity)) {
        return MODLET_ERR_QUANTITY;
    }

    expected = coil_byte_count(quantity);
    if ((usize)byte_count != expected) {
        return MODLET_ERR_MALFORMED;
    }

    input = modlet_reader_take(&reader, expected);
    if (input == NULL) {
        return modlet_reader_status(&reader);
    }
    if (modlet_reader_remaining(&reader) != 0u) {
        return MODLET_ERR_MALFORMED;
    }
    if ((u32)start + (u32)quantity > 0x10000u) {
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
    clear_padding_bits(values, expected, quantity);

    request->function = function;
    request->start = start;
    request->quantity = quantity;
    request->values = values;
    return MODLET_OK;
}

modlet_err_t modlet_write_multiple_registers_request_encode(
    const modlet_write_multiple_registers_request_t *request, u8 *buf, usize cap, usize *len) {
    modlet_writer_t writer;
    usize required;
    u16 i;

    if (request == NULL || buf == NULL || len == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    if (!is_write_multiple_registers_function(request->function)) {
        return MODLET_ERR_UNSUPPORTED_FUNCTION;
    }
    if (!is_valid_quantity(request->function, request->quantity)) {
        return MODLET_ERR_QUANTITY;
    }
    if ((u32)request->start + (u32)request->quantity > 0x10000u) {
        return MODLET_ERR_ADDRESS;
    }
    if (request->values == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }

    required = 6u + (usize)request->quantity * 2u;
    if (cap < required) {
        return MODLET_ERR_BUFFER_TOO_SMALL;
    }

    modlet_writer_init(&writer, buf, cap);
    modlet_writer_put_u8(&writer, request->function);
    modlet_writer_put_u16(&writer, request->start);
    modlet_writer_put_u16(&writer, request->quantity);
    modlet_writer_put_u8(&writer, (u8)(request->quantity * 2u));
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
modlet_write_multiple_registers_request_decode(const u8 *buf, usize len,
                                               modlet_write_multiple_registers_request_t *request,
                                               u16 *values, usize cap) {
    modlet_reader_t reader;
    const u8 *input;
    u8 function;
    u16 start;
    u16 quantity;
    u8 byte_count;
    u16 i;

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
    if (!is_valid_quantity(function, quantity)) {
        return MODLET_ERR_QUANTITY;
    }
    if ((usize)byte_count != (usize)quantity * 2u) {
        return MODLET_ERR_MALFORMED;
    }

    input = modlet_reader_take(&reader, byte_count);
    if (input == NULL) {
        return modlet_reader_status(&reader);
    }
    if (modlet_reader_remaining(&reader) != 0u) {
        return MODLET_ERR_MALFORMED;
    }
    if ((u32)start + (u32)quantity > 0x10000u) {
        return MODLET_ERR_ADDRESS;
    }
    if (values == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    if ((usize)quantity > cap) {
        return MODLET_ERR_BUFFER_TOO_SMALL;
    }

    for (i = 0; i < quantity; i++) {
        values[i] = modlet_be16_get(input + (usize)i * 2u);
    }

    request->function = function;
    request->start = start;
    request->quantity = quantity;
    request->values = values;
    return MODLET_OK;
}

modlet_err_t modlet_write_multiple_response_encode(const modlet_write_multiple_response_t *response,
                                                   u8 *buf, usize cap, usize *len) {
    modlet_writer_t writer;

    if (response == NULL || buf == NULL || len == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    if (!is_write_multiple_function(response->function)) {
        return MODLET_ERR_UNSUPPORTED_FUNCTION;
    }
    if (!is_valid_quantity(response->function, response->quantity)) {
        return MODLET_ERR_QUANTITY;
    }
    if ((u32)response->start + (u32)response->quantity > 0x10000u) {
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

modlet_err_t modlet_write_multiple_response_decode(const u8 *buf, usize len,
                                                   modlet_write_multiple_response_t *response) {
    modlet_reader_t reader;
    u8 function;
    u16 start;
    u16 quantity;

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
    if (!is_valid_quantity(function, quantity)) {
        return MODLET_ERR_QUANTITY;
    }
    if ((u32)start + (u32)quantity > 0x10000u) {
        return MODLET_ERR_ADDRESS;
    }

    response->function = function;
    response->start = start;
    response->quantity = quantity;
    return MODLET_OK;
}
