#include "modlet/types.h"

#include "cursor.h"
#include "modlet/modlet.h"

static modlet_err_t encode_fields(u8 function, u16 address, u16 and_mask, u16 or_mask, u8 *buf,
                                  usize cap, usize *len) {
    modlet_writer_t writer;

    if (buf == NULL || len == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    if (function != MODLET_FC_MASK_WRITE_REGISTER) {
        return MODLET_ERR_UNSUPPORTED_FUNCTION;
    }
    if (cap < 7u) {
        return MODLET_ERR_BUFFER_TOO_SMALL;
    }

    modlet_writer_init(&writer, buf, cap);
    modlet_writer_put_u8(&writer, function);
    modlet_writer_put_u16(&writer, address);
    modlet_writer_put_u16(&writer, and_mask);
    modlet_writer_put_u16(&writer, or_mask);
    if (modlet_writer_status(&writer) != MODLET_OK) {
        return modlet_writer_status(&writer);
    }

    *len = modlet_writer_size(&writer);
    return MODLET_OK;
}

static modlet_err_t decode_fields(const u8 *buf, usize len, u8 *function, u16 *address,
                                  u16 *and_mask, u16 *or_mask) {
    modlet_reader_t reader;
    u8 decoded_function;
    u16 decoded_address;
    u16 decoded_and_mask;
    u16 decoded_or_mask;

    modlet_reader_init(&reader, buf, len);
    decoded_function = modlet_reader_get_u8(&reader);
    decoded_address = modlet_reader_get_u16(&reader);
    decoded_and_mask = modlet_reader_get_u16(&reader);
    decoded_or_mask = modlet_reader_get_u16(&reader);
    if (modlet_reader_status(&reader) != MODLET_OK) {
        return modlet_reader_status(&reader);
    }
    if (modlet_reader_remaining(&reader) != 0u) {
        return MODLET_ERR_MALFORMED;
    }
    if (decoded_function != MODLET_FC_MASK_WRITE_REGISTER) {
        return MODLET_ERR_UNSUPPORTED_FUNCTION;
    }

    *function = decoded_function;
    *address = decoded_address;
    *and_mask = decoded_and_mask;
    *or_mask = decoded_or_mask;
    return MODLET_OK;
}

modlet_err_t
modlet_mask_write_register_request_encode(const modlet_mask_write_register_request_t *request,
                                          u8 *buf, usize cap, usize *len) {
    if (request == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    return encode_fields(request->function, request->address, request->and_mask, request->or_mask,
                         buf, cap, len);
}

modlet_err_t
modlet_mask_write_register_request_decode(const u8 *buf, usize len,
                                          modlet_mask_write_register_request_t *request) {
    if (request == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    return decode_fields(buf, len, &request->function, &request->address, &request->and_mask,
                         &request->or_mask);
}

modlet_err_t
modlet_mask_write_register_response_encode(const modlet_mask_write_register_response_t *response,
                                           u8 *buf, usize cap, usize *len) {
    if (response == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    return encode_fields(response->function, response->address, response->and_mask,
                         response->or_mask, buf, cap, len);
}

modlet_err_t
modlet_mask_write_register_response_decode(const u8 *buf, usize len,
                                           modlet_mask_write_register_response_t *response) {
    if (response == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    return decode_fields(buf, len, &response->function, &response->address, &response->and_mask,
                         &response->or_mask);
}
