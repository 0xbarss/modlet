#include "modlet/types.h"

#include "cursor.h"
#include "modlet/modlet.h"

static int is_write_single_function(u8 function) {
    return function == MODLET_FC_WRITE_SINGLE_COIL || function == MODLET_FC_WRITE_SINGLE_REGISTER;
}

static int is_valid_value(u8 function, u16 value) {
    if (function == MODLET_FC_WRITE_SINGLE_REGISTER) {
        return 1;
    }
    return value == MODLET_COIL_OFF || value == MODLET_COIL_ON;
}

static modlet_err_t encode_fields(u8 function, u16 address, u16 value, u8 *buf, usize cap,
                                  usize *len) {
    modlet_writer_t writer;

    if (buf == NULL || len == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    if (!is_write_single_function(function)) {
        return MODLET_ERR_UNSUPPORTED_FUNCTION;
    }
    if (!is_valid_value(function, value)) {
        return MODLET_ERR_VALUE;
    }
    if (cap < 5u) {
        return MODLET_ERR_BUFFER_TOO_SMALL;
    }

    modlet_writer_init(&writer, buf, cap);
    modlet_writer_put_u8(&writer, function);
    modlet_writer_put_u16(&writer, address);
    modlet_writer_put_u16(&writer, value);
    if (modlet_writer_status(&writer) != MODLET_OK) {
        return modlet_writer_status(&writer);
    }

    *len = modlet_writer_size(&writer);
    return MODLET_OK;
}

static modlet_err_t decode_fields(const u8 *buf, usize len, u8 *function, u16 *address,
                                  u16 *value) {
    modlet_reader_t reader;
    u8 decoded_function;
    u16 decoded_address;
    u16 decoded_value;

    modlet_reader_init(&reader, buf, len);
    decoded_function = modlet_reader_get_u8(&reader);
    decoded_address = modlet_reader_get_u16(&reader);
    decoded_value = modlet_reader_get_u16(&reader);
    if (modlet_reader_status(&reader) != MODLET_OK) {
        return modlet_reader_status(&reader);
    }
    if (modlet_reader_remaining(&reader) != 0u) {
        return MODLET_ERR_MALFORMED;
    }
    if (!is_write_single_function(decoded_function)) {
        return MODLET_ERR_UNSUPPORTED_FUNCTION;
    }
    if (!is_valid_value(decoded_function, decoded_value)) {
        return MODLET_ERR_VALUE;
    }

    *function = decoded_function;
    *address = decoded_address;
    *value = decoded_value;
    return MODLET_OK;
}

modlet_err_t modlet_write_single_request_encode(const modlet_write_single_request_t *request,
                                                u8 *buf, usize cap, usize *len) {
    if (request == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    return encode_fields(request->function, request->address, request->value, buf, cap, len);
}

modlet_err_t modlet_write_single_request_decode(const u8 *buf, usize len,
                                                modlet_write_single_request_t *request) {
    if (request == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    return decode_fields(buf, len, &request->function, &request->address, &request->value);
}

modlet_err_t modlet_write_single_response_encode(const modlet_write_single_response_t *response,
                                                 u8 *buf, usize cap, usize *len) {
    if (response == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    return encode_fields(response->function, response->address, response->value, buf, cap, len);
}

modlet_err_t modlet_write_single_response_decode(const u8 *buf, usize len,
                                                 modlet_write_single_response_t *response) {
    if (response == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    return decode_fields(buf, len, &response->function, &response->address, &response->value);
}
