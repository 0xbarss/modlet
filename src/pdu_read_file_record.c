#include "modlet/types.h"

#include "bytes.h"
#include "cursor.h"
#include "modlet/modlet.h"
#include "validate.h"

static modlet_err_t validate_read_subrequest(u8 reference_type, u16 record_number,
                                             u16 record_length) {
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
modlet_read_file_record_request_encode(const modlet_read_file_record_request_t *request, u8 *buf,
                                       usize cap, usize *len) {
    modlet_writer_t writer;
    usize required;
    u8 i;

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

    required = 2u + (usize)request->count * 7u;
    if (cap < required) {
        return MODLET_ERR_BUFFER_TOO_SMALL;
    }

    modlet_writer_init(&writer, buf, cap);
    modlet_writer_put_u8(&writer, request->function);
    modlet_writer_put_u8(&writer, (u8)(request->count * 7u));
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
    const u8 *buf, usize len, modlet_read_file_record_request_t *request,
    modlet_read_file_record_subrequest_t *subrequests, usize cap) {
    modlet_reader_t reader;
    const u8 *descriptors;
    u8 function;
    u8 byte_count;
    u8 count;
    u8 i;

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
    while ((usize)count * 7u < (usize)byte_count) {
        count++;
    }
    if ((usize)count * 7u != (usize)byte_count) {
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
    if ((usize)count > cap) {
        return MODLET_ERR_BUFFER_TOO_SMALL;
    }

    for (i = 0u; i < count; i++) {
        const u8 *descriptor = descriptors + (usize)i * 7u;
        u16 record_number = modlet_be16_get(descriptor + 3u);
        u16 record_length = modlet_be16_get(descriptor + 5u);
        modlet_err_t status = validate_read_subrequest(descriptor[0], record_number, record_length);

        if (status != MODLET_OK) {
            return status;
        }
    }

    for (i = 0u; i < count; i++) {
        const u8 *descriptor = descriptors + (usize)i * 7u;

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
modlet_read_file_record_response_encode(const modlet_read_file_record_response_t *response, u8 *buf,
                                        usize cap, usize *len) {
    modlet_writer_t writer;
    usize byte_count = 0u;
    usize required;
    u8 i;
    u8 j;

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
        usize entry_size;

        if (!modlet_quantity_in_range(subresponse->record_length, MODLET_MAX_FC14_RECORDS)) {
            return MODLET_ERR_QUANTITY;
        }
        if (subresponse->registers == NULL) {
            return MODLET_ERR_NULL_POINTER;
        }
        entry_size = 2u + (usize)subresponse->record_length * 2u;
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
    modlet_writer_put_u8(&writer, (u8)byte_count);
    for (i = 0u; i < response->count; i++) {
        const modlet_read_file_record_subresponse_t *subresponse = &response->subresponses[i];

        modlet_writer_put_u8(&writer, (u8)(1u + 2u * subresponse->record_length));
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
modlet_read_file_record_response_decode(const u8 *buf, usize len,
                                        modlet_read_file_record_response_t *response,
                                        modlet_read_file_record_subresponse_t *subresponses,
                                        usize subresponse_cap, u16 *registers, usize register_cap) {
    modlet_reader_t reader;
    const u8 *payload;
    u8 function;
    u8 byte_count;
    usize offset = 0u;
    usize total_registers = 0u;
    usize count = 0u;
    usize i;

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
        u8 record_bytes;
        u16 record_length;

        if ((usize)byte_count - offset < 1u) {
            return MODLET_ERR_MALFORMED;
        }
        record_bytes = payload[offset];
        if (record_bytes < 3u || (record_bytes & 1u) == 0u ||
            (usize)record_bytes + 1u > (usize)byte_count - offset) {
            return MODLET_ERR_MALFORMED;
        }
        if (payload[offset + 1u] != MODLET_FILE_RECORD_REFERENCE_TYPE) {
            return MODLET_ERR_VALUE;
        }
        record_length = (u16)((record_bytes - 1u) / 2u);
        if (!modlet_quantity_in_range(record_length, MODLET_MAX_FC14_RECORDS)) {
            return MODLET_ERR_QUANTITY;
        }
        total_registers += record_length;
        count++;
        offset += (usize)record_bytes + 1u;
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
        u8 record_bytes = payload[offset];
        u16 record_length = (u16)((record_bytes - 1u) / 2u);
        u16 j;

        subresponses[i].record_length = record_length;
        subresponses[i].registers = registers + total_registers;
        for (j = 0u; j < record_length; j++) {
            registers[total_registers + j] = modlet_be16_get(payload + offset + 2u + (usize)j * 2u);
        }
        total_registers += record_length;
        offset += (usize)record_bytes + 1u;
    }

    response->function = function;
    response->count = (u8)count;
    response->subresponses = subresponses;
    return MODLET_OK;
}
