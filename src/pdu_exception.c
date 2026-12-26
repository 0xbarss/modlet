#include "modlet/types.h"

#include "cursor.h"
#include "modlet/modlet.h"

static int is_device_code(uint8_t code) {
    return code == MODLET_EXC_ILLEGAL_FUNCTION || code == MODLET_EXC_ILLEGAL_DATA_ADDRESS ||
           code == MODLET_EXC_ILLEGAL_DATA_VALUE || code == MODLET_EXC_SERVER_DEVICE_FAILURE;
}

static int is_known_code(uint8_t code) {
    return is_device_code(code) || code == MODLET_EXC_GATEWAY_PATH_UNAVAILABLE ||
           code == MODLET_EXC_GATEWAY_TARGET_FAILED_TO_RESPOND;
}

modlet_err_t modlet_exception_response_encode(const modlet_exception_response_t *response, uint8_t *buf,
                                              size_t cap, size_t *len) {
    modlet_writer_t writer;

    if (response == NULL || buf == NULL || len == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    if ((response->function & MODLET_EXCEPTION_FLAG) != 0u) {
        return MODLET_ERR_VALUE;
    }
    if (!is_device_code(response->code)) {
        return MODLET_ERR_VALUE;
    }
    if (cap < 2u) {
        return MODLET_ERR_BUFFER_TOO_SMALL;
    }

    modlet_writer_init(&writer, buf, cap);
    modlet_writer_put_u8(&writer, (uint8_t)(response->function | MODLET_EXCEPTION_FLAG));
    modlet_writer_put_u8(&writer, response->code);
    if (modlet_writer_status(&writer) != MODLET_OK) {
        return modlet_writer_status(&writer);
    }

    *len = modlet_writer_size(&writer);
    return MODLET_OK;
}

modlet_err_t modlet_exception_response_decode(const uint8_t *buf, size_t len,
                                              modlet_exception_response_t *response) {
    modlet_reader_t reader;
    uint8_t function;
    uint8_t code;

    if (response == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }

    modlet_reader_init(&reader, buf, len);
    function = modlet_reader_get_u8(&reader);
    code = modlet_reader_get_u8(&reader);
    if (modlet_reader_status(&reader) != MODLET_OK) {
        return modlet_reader_status(&reader);
    }
    if (modlet_reader_remaining(&reader) != 0u) {
        return MODLET_ERR_MALFORMED;
    }
    if ((function & MODLET_EXCEPTION_FLAG) == 0u) {
        return MODLET_ERR_MALFORMED;
    }
    if (!is_known_code(code)) {
        return MODLET_ERR_MALFORMED;
    }

    response->function = (uint8_t)(function & (uint8_t)~MODLET_EXCEPTION_FLAG);
    response->code = code;
    return MODLET_OK;
}
