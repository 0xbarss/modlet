#include "modlet/types.h"

#include "bytes.h"
#include "cursor.h"
#include "modlet/modlet.h"
#include "validate.h"

static modlet_err_t validate_read_subrequest(uint8_t reference_type, uint16_t record_number,
                                             uint16_t record_length) {
    if (reference_type != MODLET_FILE_RECORD_REFERENCE_TYPE) {
        return MODLET_ERR_VALUE;
    }
    if (!modlet_quantity_in_range(record_length, MODLET_MAX_FC14_RECORDS)) {
        return MODLET_ERR_QUANTITY;
    }
    if (!modlet_file_record_range_valid(record_number, record_length)) {
        return MODLET_ERR_ADDRESS;
    }
    return MODLET_OK;
}

modlet_err_t
modlet_read_file_record_request_encode(const modlet_read_file_record_request_t *request, uint8_t *buf,
                                       size_t cap, size_t *len) {
    modlet_writer_t writer;
    size_t required;
    uint8_t i;

    if (request == NULL || buf == NULL || len == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    if (request->function != MODLET_FC_READ_FILE_RECORD) {
        return MODLET_ERR_UNSUPPORTED_FUNCTION;
    }
    if (request->count == 0u || request->count > MODLET_MAX_FC14_SUBREQUESTS) {
        return MODLET_ERR_QUANTITY;
    }
    if (request->subrequests == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    for (i = 0u; i < request->count; i++) {
        modlet_err_t status = validate_read_subrequest(MODLET_FILE_RECORD_REFERENCE_TYPE,
                                                       request->subrequests[i].record_number,
                                                       request->subrequests[i].record_length);

        if (status != MODLET_OK) {
            return status;
        }
    }

    required = 2u + (size_t)request->count * 7u;
    if (cap < required) {
        return MODLET_ERR_BUFFER_TOO_SMALL;
    }

    modlet_writer_init(&writer, buf, cap);
    modlet_writer_put_u8(&writer, request->function);
    modlet_writer_put_u8(&writer, (uint8_t)(request->count * 7u));
    for (i = 0u; i < request->count; i++) {
        const modlet_read_file_record_subrequest_t *subrequest = &request->subrequests[i];

        modlet_writer_put_u8(&writer, MODLET_FILE_RECORD_REFERENCE_TYPE);
        modlet_writer_put_u16(&writer, subrequest->file_number);
        modlet_writer_put_u16(&writer, subrequest->record_number);
        modlet_writer_put_u16(&writer, subrequest->record_length);
    }
    if (modlet_writer_status(&writer) != MODLET_OK) {
        return modlet_writer_status(&writer);
    }

    *len = modlet_writer_size(&writer);
    return MODLET_OK;
}

modlet_err_t modlet_read_file_record_request_decode(
    const uint8_t *buf, size_t len, modlet_read_file_record_request_t *request,
    modlet_read_file_record_subrequest_t *subrequests, size_t cap) {
    modlet_reader_t reader;
    const uint8_t *descriptors;
    uint8_t function;
    uint8_t byte_count;
    uint8_t count;
    uint8_t i;

    if (request == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    if (len > MODLET_MAX_PDU) {
        return MODLET_ERR_MALFORMED;
    }
    modlet_reader_init(&reader, buf, len);
    function = modlet_reader_get_u8(&reader);
    byte_count = modlet_reader_get_u8(&reader);
    if (modlet_reader_status(&reader) != MODLET_OK) {
        return modlet_reader_status(&reader);
    }
    if (function != MODLET_FC_READ_FILE_RECORD) {
        return MODLET_ERR_UNSUPPORTED_FUNCTION;
    }
    if (byte_count == 0u) {
        return MODLET_ERR_MALFORMED;
    }

    count = 0u;
    while ((size_t)count * 7u < (size_t)byte_count) {
        count++;
    }
    if ((size_t)count * 7u != (size_t)byte_count) {
        return MODLET_ERR_MALFORMED;
    }

    descriptors = modlet_reader_take(&reader, byte_count);
    if (descriptors == NULL) {
        return modlet_reader_status(&reader);
    }
    if (modlet_reader_remaining(&reader) != 0u) {
        return MODLET_ERR_MALFORMED;
    }

    if (count > MODLET_MAX_FC14_SUBREQUESTS) {
        return MODLET_ERR_MALFORMED;
    }
    if (subrequests == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    if ((size_t)count > cap) {
        return MODLET_ERR_BUFFER_TOO_SMALL;
    }

    for (i = 0u; i < count; i++) {
        const uint8_t *descriptor = descriptors + (size_t)i * 7u;
        uint16_t record_number = modlet_be16_get(descriptor + 3u);
        uint16_t record_length = modlet_be16_get(descriptor + 5u);
        modlet_err_t status = validate_read_subrequest(descriptor[0], record_number, record_length);

        if (status != MODLET_OK) {
            return status;
        }
    }

    for (i = 0u; i < count; i++) {
        const uint8_t *descriptor = descriptors + (size_t)i * 7u;

        subrequests[i].file_number = modlet_be16_get(descriptor + 1u);
        subrequests[i].record_number = modlet_be16_get(descriptor + 3u);
        subrequests[i].record_length = modlet_be16_get(descriptor + 5u);
    }

    request->function = function;
    request->count = count;
    request->subrequests = subrequests;
    return MODLET_OK;
}

modlet_err_t
modlet_read_file_record_response_encode(const modlet_read_file_record_response_t *response, uint8_t *buf,
                                        size_t cap, size_t *len) {
    modlet_writer_t writer;
    size_t byte_count = 0u;
    size_t required;
    uint8_t i;
    uint8_t j;

    if (response == NULL || buf == NULL || len == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    if (response->function != MODLET_FC_READ_FILE_RECORD) {
        return MODLET_ERR_UNSUPPORTED_FUNCTION;
    }
    if (response->count == 0u || response->count > MODLET_MAX_FC14_SUBRESPONSES) {
        return MODLET_ERR_QUANTITY;
    }
    if (response->subresponses == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    for (i = 0u; i < response->count; i++) {
        const modlet_read_file_record_subresponse_t *subresponse = &response->subresponses[i];
        size_t entry_size;

        if (!modlet_quantity_in_range(subresponse->record_length, MODLET_MAX_FC14_RECORDS)) {
            return MODLET_ERR_QUANTITY;
        }
        if (subresponse->registers == NULL) {
            return MODLET_ERR_NULL_POINTER;
        }
        entry_size = 2u + (size_t)subresponse->record_length * 2u;
        if (entry_size > MODLET_MAX_PDU - 2u - byte_count) {
            return MODLET_ERR_MALFORMED;
        }
        byte_count += entry_size;
    }
    required = 2u + byte_count;
    if (cap < required) {
        return MODLET_ERR_BUFFER_TOO_SMALL;
    }

    modlet_writer_init(&writer, buf, cap);
    modlet_writer_put_u8(&writer, response->function);
    modlet_writer_put_u8(&writer, (uint8_t)byte_count);
    for (i = 0u; i < response->count; i++) {
        const modlet_read_file_record_subresponse_t *subresponse = &response->subresponses[i];

        modlet_writer_put_u8(&writer, (uint8_t)(1u + 2u * subresponse->record_length));
        modlet_writer_put_u8(&writer, MODLET_FILE_RECORD_REFERENCE_TYPE);
        for (j = 0u; j < subresponse->record_length; j++) {
            modlet_writer_put_u16(&writer, subresponse->registers[j]);
        }
    }
    if (modlet_writer_status(&writer) != MODLET_OK) {
        return modlet_writer_status(&writer);
    }

    *len = modlet_writer_size(&writer);
    return MODLET_OK;
}

modlet_err_t
modlet_read_file_record_response_decode(const uint8_t *buf, size_t len,
                                        modlet_read_file_record_response_t *response,
                                        modlet_read_file_record_subresponse_t *subresponses,
                                        size_t subresponse_cap, uint16_t *registers, size_t register_cap) {
    modlet_reader_t reader;
    const uint8_t *payload;
    uint8_t function;
    uint8_t byte_count;
    size_t offset = 0u;
    size_t total_registers = 0u;
    size_t count = 0u;
    size_t i;

    if (response == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    if (len > MODLET_MAX_PDU) {
        return MODLET_ERR_MALFORMED;
    }
    modlet_reader_init(&reader, buf, len);
    function = modlet_reader_get_u8(&reader);
    byte_count = modlet_reader_get_u8(&reader);
    if (modlet_reader_status(&reader) != MODLET_OK) {
        return modlet_reader_status(&reader);
    }
    if (function != MODLET_FC_READ_FILE_RECORD) {
        return MODLET_ERR_UNSUPPORTED_FUNCTION;
    }
    if (byte_count == 0u) {
        return MODLET_ERR_MALFORMED;
    }

    payload = modlet_reader_take(&reader, byte_count);
    if (payload == NULL) {
        return modlet_reader_status(&reader);
    }
    if (modlet_reader_remaining(&reader) != 0u) {
        return MODLET_ERR_MALFORMED;
    }

    while (offset < byte_count) {
        uint8_t record_bytes;
        uint16_t record_length;

        if ((size_t)byte_count - offset < 1u) {
            return MODLET_ERR_MALFORMED;
        }
        record_bytes = payload[offset];
        if (record_bytes < 3u || (record_bytes & 1u) == 0u ||
            (size_t)record_bytes + 1u > (size_t)byte_count - offset) {
            return MODLET_ERR_MALFORMED;
        }
        if (payload[offset + 1u] != MODLET_FILE_RECORD_REFERENCE_TYPE) {
            return MODLET_ERR_VALUE;
        }
        record_length = (uint16_t)((record_bytes - 1u) / 2u);
        if (!modlet_quantity_in_range(record_length, MODLET_MAX_FC14_RECORDS)) {
            return MODLET_ERR_QUANTITY;
        }
        total_registers += record_length;
        count++;
        offset += (size_t)record_bytes + 1u;
    }
    if (count == 0u || count > MODLET_MAX_FC14_SUBRESPONSES) {
        return MODLET_ERR_MALFORMED;
    }
    if (subresponses == NULL || registers == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    if (count > subresponse_cap || total_registers > register_cap) {
        return MODLET_ERR_BUFFER_TOO_SMALL;
    }

    offset = 0u;
    total_registers = 0u;
    for (i = 0u; i < count; i++) {
        uint8_t record_bytes = payload[offset];
        uint16_t record_length = (uint16_t)((record_bytes - 1u) / 2u);
        uint16_t j;

        subresponses[i].record_length = record_length;
        subresponses[i].registers = registers + total_registers;
        for (j = 0u; j < record_length; j++) {
            registers[total_registers + j] = modlet_be16_get(payload + offset + 2u + (size_t)j * 2u);
        }
        total_registers += record_length;
        offset += (size_t)record_bytes + 1u;
    }

    response->function = function;
    response->count = (uint8_t)count;
    response->subresponses = subresponses;
    return MODLET_OK;
}
