#include "modlet/types.h"

#include "cursor.h"
#include "modlet/modlet.h"
#include "validate.h"

#define DEVICE_ID_HEADER_SIZE 7u
#define DEVICE_ID_OBJECT_PREFIX 2u

static int read_code_valid(uint8_t read_code) {
    return read_code >= MODLET_DEVID_BASIC && read_code <= MODLET_DEVID_SPECIFIC;
}

static int conformity_valid(uint8_t conformity) {
    uint8_t level = (uint8_t)(conformity & (uint8_t)~MODLET_DEVID_INDIVIDUAL_ACCESS);

    return level >= MODLET_DEVID_BASIC && level <= MODLET_DEVID_EXTENDED;
}

static int conformity_supports_object(uint8_t conformity, uint8_t object_id) {
    uint8_t level = (uint8_t)(conformity & (uint8_t)~MODLET_DEVID_INDIVIDUAL_ACCESS);

    if (object_id <= MODLET_DEVID_MAJOR_MINOR_REVISION) {
        return 1;
    }
    if (object_id <= MODLET_DEVID_USER_APPLICATION_NAME) {
        return level >= MODLET_DEVID_REGULAR;
    }
    return level == MODLET_DEVID_EXTENDED;
}

static int more_follows_valid(uint8_t more_follows) {
    return more_follows == 0u || more_follows == 0xFFu;
}

static int continuation_valid(uint8_t read_code, uint8_t conformity, uint8_t more_follows,
                              uint8_t next_object_id, uint8_t last_object_id) {
    if (more_follows == 0u) {
        return next_object_id == 0u;
    }
    return more_follows == 0xFFu && read_code != MODLET_DEVID_SPECIFIC &&
           next_object_id > last_object_id &&
           modlet_device_id_object_allowed(read_code, next_object_id) &&
           conformity_supports_object(conformity, next_object_id);
}

modlet_err_t modlet_read_device_id_request_encode(const modlet_read_device_id_request_t *request,
                                                  uint8_t *buf, size_t cap, size_t *len) {
    modlet_writer_t writer;

    if (request == NULL || buf == NULL || len == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    if (request->function != MODLET_FC_READ_DEVICE_IDENTIFICATION ||
        request->mei != MODLET_MEI_READ_DEVICE_IDENTIFICATION) {
        return MODLET_ERR_UNSUPPORTED_FUNCTION;
    }
    if (!read_code_valid(request->read_code)) {
        return MODLET_ERR_VALUE;
    }
    if (cap < 4u) {
        return MODLET_ERR_BUFFER_TOO_SMALL;
    }

    modlet_writer_init(&writer, buf, cap);
    modlet_writer_put_u8(&writer, request->function);
    modlet_writer_put_u8(&writer, request->mei);
    modlet_writer_put_u8(&writer, request->read_code);
    modlet_writer_put_u8(&writer, request->object_id);
    if (modlet_writer_status(&writer) != MODLET_OK) {
        return modlet_writer_status(&writer);
    }

    *len = modlet_writer_size(&writer);
    return MODLET_OK;
}

modlet_err_t modlet_read_device_id_request_decode(const uint8_t *buf, size_t len,
                                                  modlet_read_device_id_request_t *request) {
    modlet_reader_t reader;
    uint8_t function;
    uint8_t mei;
    uint8_t read_code;
    uint8_t object_id;

    if (request == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }

    modlet_reader_init(&reader, buf, len);
    function = modlet_reader_get_u8(&reader);
    mei = modlet_reader_get_u8(&reader);
    read_code = modlet_reader_get_u8(&reader);
    object_id = modlet_reader_get_u8(&reader);
    if (modlet_reader_status(&reader) != MODLET_OK) {
        return modlet_reader_status(&reader);
    }
    if (function != MODLET_FC_READ_DEVICE_IDENTIFICATION ||
        mei != MODLET_MEI_READ_DEVICE_IDENTIFICATION) {
        return MODLET_ERR_UNSUPPORTED_FUNCTION;
    }
    if (modlet_reader_remaining(&reader) != 0u) {
        return MODLET_ERR_MALFORMED;
    }
    if (!read_code_valid(read_code)) {
        return MODLET_ERR_VALUE;
    }

    request->function = function;
    request->mei = mei;
    request->read_code = read_code;
    request->object_id = object_id;
    return MODLET_OK;
}

modlet_err_t modlet_read_device_id_response_encode(const modlet_read_device_id_response_t *response,
                                                   uint8_t *buf, size_t cap, size_t *len) {
    modlet_writer_t writer;
    size_t required;
    uint8_t previous_id = 0u;
    uint8_t i;

    if (response == NULL || buf == NULL || len == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    if (response->function != MODLET_FC_READ_DEVICE_IDENTIFICATION ||
        response->mei != MODLET_MEI_READ_DEVICE_IDENTIFICATION) {
        return MODLET_ERR_UNSUPPORTED_FUNCTION;
    }
    if (!read_code_valid(response->read_code)) {
        return MODLET_ERR_VALUE;
    }
    if (!conformity_valid(response->conformity)) {
        return MODLET_ERR_VALUE;
    }
    if (!more_follows_valid(response->more_follows)) {
        return MODLET_ERR_VALUE;
    }
    if (response->count == 0u) {
        return MODLET_ERR_VALUE;
    }
    if (response->objects == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    if (response->read_code == MODLET_DEVID_SPECIFIC && response->count != 1u) {
        return MODLET_ERR_VALUE;
    }

    required = DEVICE_ID_HEADER_SIZE;
    for (i = 0; i < response->count; i++) {
        const modlet_device_id_object_t *object = &response->objects[i];

        if (object->length == 0u || object->length > MODLET_MAX_DEVICE_ID_OBJECT_LENGTH) {
            return MODLET_ERR_VALUE;
        }
        if (object->value == NULL) {
            return MODLET_ERR_NULL_POINTER;
        }
        if (!modlet_device_id_object_allowed(response->read_code, object->id)) {
            return MODLET_ERR_VALUE;
        }
        if (!conformity_supports_object(response->conformity, object->id)) {
            return MODLET_ERR_VALUE;
        }
        if (i > 0u && object->id <= previous_id) {
            return MODLET_ERR_VALUE;
        }
        if (DEVICE_ID_OBJECT_PREFIX + (size_t)object->length > MODLET_MAX_PDU - required) {
            return MODLET_ERR_MALFORMED;
        }
        required += DEVICE_ID_OBJECT_PREFIX + (size_t)object->length;
        previous_id = object->id;
    }
    if (!continuation_valid(response->read_code, response->conformity, response->more_follows,
                            response->next_object_id, previous_id)) {
        return MODLET_ERR_VALUE;
    }
    if (cap < required) {
        return MODLET_ERR_BUFFER_TOO_SMALL;
    }

    modlet_writer_init(&writer, buf, cap);
    modlet_writer_put_u8(&writer, response->function);
    modlet_writer_put_u8(&writer, response->mei);
    modlet_writer_put_u8(&writer, response->read_code);
    modlet_writer_put_u8(&writer, response->conformity);
    modlet_writer_put_u8(&writer, response->more_follows);
    modlet_writer_put_u8(&writer, response->next_object_id);
    modlet_writer_put_u8(&writer, response->count);
    for (i = 0; i < response->count; i++) {
        modlet_writer_put_u8(&writer, response->objects[i].id);
        modlet_writer_put_u8(&writer, response->objects[i].length);
        modlet_writer_put(&writer, response->objects[i].value, response->objects[i].length);
    }
    if (modlet_writer_status(&writer) != MODLET_OK) {
        return modlet_writer_status(&writer);
    }

    *len = modlet_writer_size(&writer);
    return MODLET_OK;
}

modlet_err_t modlet_read_device_id_response_decode(const uint8_t *buf, size_t len,
                                                   modlet_read_device_id_response_t *response,
                                                   modlet_device_id_object_t *objects, size_t cap) {
    modlet_reader_t reader;
    uint8_t function;
    uint8_t mei;
    uint8_t read_code;
    uint8_t conformity;
    uint8_t more_follows;
    uint8_t next_object_id;
    uint8_t count;
    uint8_t previous_id = 0u;
    uint8_t i;

    if (response == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    if (len > MODLET_MAX_PDU) {
        return MODLET_ERR_MALFORMED;
    }

    modlet_reader_init(&reader, buf, len);
    function = modlet_reader_get_u8(&reader);
    mei = modlet_reader_get_u8(&reader);
    read_code = modlet_reader_get_u8(&reader);
    conformity = modlet_reader_get_u8(&reader);
    more_follows = modlet_reader_get_u8(&reader);
    next_object_id = modlet_reader_get_u8(&reader);
    count = modlet_reader_get_u8(&reader);
    if (modlet_reader_status(&reader) != MODLET_OK) {
        return modlet_reader_status(&reader);
    }
    if (function != MODLET_FC_READ_DEVICE_IDENTIFICATION ||
        mei != MODLET_MEI_READ_DEVICE_IDENTIFICATION) {
        return MODLET_ERR_UNSUPPORTED_FUNCTION;
    }
    if (!read_code_valid(read_code)) {
        return MODLET_ERR_VALUE;
    }
    if (!conformity_valid(conformity)) {
        return MODLET_ERR_VALUE;
    }
    if (!more_follows_valid(more_follows)) {
        return MODLET_ERR_VALUE;
    }
    if (count == 0u) {
        return MODLET_ERR_VALUE;
    }
    if (objects == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    if ((size_t)count > cap) {
        return MODLET_ERR_BUFFER_TOO_SMALL;
    }
    if (read_code == MODLET_DEVID_SPECIFIC && count != 1u) {
        return MODLET_ERR_VALUE;
    }

    for (i = 0; i < count; i++) {
        uint8_t id = modlet_reader_get_u8(&reader);
        uint8_t length = modlet_reader_get_u8(&reader);
        const uint8_t *value;

        if (modlet_reader_status(&reader) != MODLET_OK) {
            return modlet_reader_status(&reader);
        }
        if (length == 0u || length > MODLET_MAX_DEVICE_ID_OBJECT_LENGTH) {
            return MODLET_ERR_VALUE;
        }
        if (!modlet_device_id_object_allowed(read_code, id)) {
            return MODLET_ERR_VALUE;
        }
        if (!conformity_supports_object(conformity, id)) {
            return MODLET_ERR_VALUE;
        }
        if (i > 0u && id <= previous_id) {
            return MODLET_ERR_VALUE;
        }
        value = modlet_reader_take(&reader, length);
        if (value == NULL) {
            return modlet_reader_status(&reader);
        }

        objects[i].id = id;
        objects[i].length = length;
        objects[i].value = value;
        previous_id = id;
    }
    if (modlet_reader_remaining(&reader) != 0u) {
        return MODLET_ERR_MALFORMED;
    }
    if (!continuation_valid(read_code, conformity, more_follows, next_object_id, previous_id)) {
        return MODLET_ERR_VALUE;
    }

    response->function = function;
    response->mei = mei;
    response->read_code = read_code;
    response->conformity = conformity;
    response->more_follows = more_follows;
    response->next_object_id = next_object_id;
    response->count = count;
    response->objects = objects;
    return MODLET_OK;
}
