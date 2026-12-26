#include "modlet/types.h"

#include "bytes.h"
#include "cursor.h"
#include "modlet/modlet.h"
#include "validate.h"

static modlet_err_t validate_write_subrequest(u8 reference_type, u16 record_number,
                                              u16 record_length) {
    if (reference_type != MODLET_FILE_RECORD_REFERENCE_TYPE) {
        return MODLET_ERR_VALUE;
    }
    if (!modlet_quantity_in_range(record_length, MODLET_MAX_FC15_RECORDS)) {
        return MODLET_ERR_QUANTITY;
    }
    if (!modlet_file_record_range_valid(record_number, record_length)) {
        return MODLET_ERR_ADDRESS;
    }
    return MODLET_OK;
}

modlet_err_t
modlet_write_file_record_request_encode(const modlet_write_file_record_request_t *request, u8 *buf,
                                        usize cap, usize *len) {
    modlet_writer_t writer;
    usize byte_count = 0u;
    usize required;
    u8 i;
    u16 j;

    if (request == NULL || buf == NULL || len == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    if (request->function != MODLET_FC_WRITE_FILE_RECORD) {
        return MODLET_ERR_UNSUPPORTED_FUNCTION;
    }
    if (request->count == 0u || request->count > MODLET_MAX_FC15_SUBREQUESTS) {
        return MODLET_ERR_QUANTITY;
    }
    if (request->subrequests == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    for (i = 0u; i < request->count; i++) {
        const modlet_write_file_record_subrequest_t *subrequest = &request->subrequests[i];
        usize entry_size;

        if (subrequest->registers == NULL) {
            return MODLET_ERR_NULL_POINTER;
        }
        if (!modlet_quantity_in_range(subrequest->record_length, MODLET_MAX_FC15_RECORDS)) {
            return MODLET_ERR_QUANTITY;
        }
        if (!modlet_file_record_range_valid(subrequest->record_number, subrequest->record_length)) {
            return MODLET_ERR_ADDRESS;
        }
        entry_size = 7u + (usize)subrequest->record_length * 2u;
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
    modlet_writer_put_u8(&writer, request->function);
    modlet_writer_put_u8(&writer, (u8)byte_count);
    for (i = 0u; i < request->count; i++) {
        const modlet_write_file_record_subrequest_t *subrequest = &request->subrequests[i];

        modlet_writer_put_u8(&writer, MODLET_FILE_RECORD_REFERENCE_TYPE);
        modlet_writer_put_u16(&writer, subrequest->file_number);
        modlet_writer_put_u16(&writer, subrequest->record_number);
        modlet_writer_put_u16(&writer, subrequest->record_length);
        for (j = 0u; j < subrequest->record_length; j++) {
            modlet_writer_put_u16(&writer, subrequest->registers[j]);
        }
    }
    if (modlet_writer_status(&writer) != MODLET_OK) {
        return modlet_writer_status(&writer);
    }

    *len = modlet_writer_size(&writer);
    return MODLET_OK;
}

modlet_err_t modlet_write_file_record_request_validate(
    const u8 *buf, usize len, usize *count, usize *total_registers) {
    modlet_reader_t reader;
    const u8 *payload;
    u8 function;
    u8 byte_count;
    usize offset = 0u;
    usize c = 0u;
    usize total_regs = 0u;

    if (buf == NULL || count == NULL || total_registers == NULL) {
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
    if (function != MODLET_FC_WRITE_FILE_RECORD) {
        return MODLET_ERR_UNSUPPORTED_FUNCTION;
    }
    if (byte_count < 9u || byte_count > MODLET_MAX_PDU - 2u) {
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
        u16 record_number;
        u16 record_length;
        usize entry_size;

        if ((usize)byte_count - offset < 7u) {
            return MODLET_ERR_MALFORMED;
        }
        record_number = modlet_be16_get(payload + offset + 3u);
        record_length = modlet_be16_get(payload + offset + 5u);
        if (payload[offset] != MODLET_FILE_RECORD_REFERENCE_TYPE) {
            return MODLET_ERR_VALUE;
        }
        if (!modlet_quantity_in_range(record_length, MODLET_MAX_FC15_RECORDS)) {
            return MODLET_ERR_QUANTITY;
        }
        if (!modlet_file_record_range_valid(record_number, record_length)) {
            return MODLET_ERR_ADDRESS;
        }
        entry_size = 7u + (usize)record_length * 2u;
        if (entry_size > (usize)byte_count - offset) {
            return MODLET_ERR_MALFORMED;
        }
        c++;
        if (c > MODLET_MAX_FC15_SUBREQUESTS) {
            return MODLET_ERR_MALFORMED;
        }
        total_regs += record_length;
        offset += entry_size;
    }

    *count = c;
    *total_registers = total_regs;
    return MODLET_OK;
}

modlet_err_t
modlet_write_file_record_request_decode(const u8 *buf, usize len,
                                        modlet_write_file_record_request_t *request,
                                        modlet_write_file_record_subrequest_t *subrequests,
                                        usize subrequest_cap, u16 *registers, usize register_cap) {
    modlet_reader_t reader;
    const u8 *payload;
    u8 function;
    u8 byte_count;
    usize offset = 0u;
    usize count = 0u;
    usize total_registers = 0u;
    usize i;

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
    if (function != MODLET_FC_WRITE_FILE_RECORD) {
        return MODLET_ERR_UNSUPPORTED_FUNCTION;
    }
    if (byte_count < 9u || byte_count > MODLET_MAX_PDU - 2u) {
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
        const u8 *subrequest;
        u16 record_number;
        u16 record_length;
        usize entry_size;
        modlet_err_t status;

        if ((usize)byte_count - offset < 7u) {
            return MODLET_ERR_MALFORMED;
        }
        subrequest = payload + offset;
        record_number = modlet_be16_get(subrequest + 3u);
        record_length = modlet_be16_get(subrequest + 5u);
        status = validate_write_subrequest(subrequest[0], record_number, record_length);
        if (status != MODLET_OK) {
            return status;
        }
        entry_size = 7u + (usize)record_length * 2u;
        if (entry_size > (usize)byte_count - offset) {
            return MODLET_ERR_MALFORMED;
        }
        count++;
        if (count > MODLET_MAX_FC15_SUBREQUESTS) {
            return MODLET_ERR_MALFORMED;
        }
        total_registers += record_length;
        offset += entry_size;
    }
    if (subrequests == NULL || registers == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    if (count > subrequest_cap || total_registers > register_cap) {
        return MODLET_ERR_BUFFER_TOO_SMALL;
    }

    offset = 0u;
    total_registers = 0u;
    for (i = 0u; i < count; i++) {
        const u8 *subrequest = payload + offset;
        u16 record_length = modlet_be16_get(subrequest + 5u);
        u16 j;

        subrequests[i].file_number = modlet_be16_get(subrequest + 1u);
        subrequests[i].record_number = modlet_be16_get(subrequest + 3u);
        subrequests[i].record_length = record_length;
        subrequests[i].registers = registers + total_registers;
        for (j = 0u; j < record_length; j++) {
            registers[total_registers + j] = modlet_be16_get(subrequest + 7u + (usize)j * 2u);
        }
        total_registers += record_length;
        offset += 7u + (usize)record_length * 2u;
    }

    request->function = function;
    request->count = (u8)count;
    request->subrequests = subrequests;
    return MODLET_OK;
}

modlet_err_t
modlet_write_file_record_response_encode(const modlet_write_file_record_response_t *response,
                                         u8 *buf, usize cap, usize *len) {
    modlet_writer_t writer;
    usize byte_count = 0u;
    usize required;
    u8 i;
    u16 j;

    if (response == NULL || buf == NULL || len == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    if (response->function != MODLET_FC_WRITE_FILE_RECORD) {
        return MODLET_ERR_UNSUPPORTED_FUNCTION;
    }
    if (response->count == 0u || response->count > MODLET_MAX_FC15_SUBREQUESTS) {
        return MODLET_ERR_QUANTITY;
    }
    if (response->subresponses == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    for (i = 0u; i < response->count; i++) {
        const modlet_write_file_record_response_subrequest_t *subresponse =
            &response->subresponses[i];
        usize entry_size;

        if (!modlet_quantity_in_range(subresponse->record_length, MODLET_MAX_FC15_RECORDS)) {
            return MODLET_ERR_QUANTITY;
        }
        if (!modlet_file_record_range_valid(subresponse->record_number,
                                            subresponse->record_length)) {
            return MODLET_ERR_ADDRESS;
        }
        if (subresponse->registers == NULL) {
            return MODLET_ERR_NULL_POINTER;
        }
        entry_size = 7u + (usize)subresponse->record_length * 2u;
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
        const modlet_write_file_record_response_subrequest_t *subresponse =
            &response->subresponses[i];

        modlet_writer_put_u8(&writer, MODLET_FILE_RECORD_REFERENCE_TYPE);
        modlet_writer_put_u16(&writer, subresponse->file_number);
        modlet_writer_put_u16(&writer, subresponse->record_number);
        modlet_writer_put_u16(&writer, subresponse->record_length);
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

modlet_err_t modlet_write_file_record_response_decode(
    const u8 *buf, usize len, modlet_write_file_record_response_t *response,
    modlet_write_file_record_response_subrequest_t *subresponses, usize subresponse_cap,
    u16 *registers, usize register_cap) {
    modlet_reader_t reader;
    const u8 *payload;
    u8 function;
    u8 byte_count;
    usize offset = 0u;
    usize count = 0u;
    usize total_registers = 0u;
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
    if (function != MODLET_FC_WRITE_FILE_RECORD) {
        return MODLET_ERR_UNSUPPORTED_FUNCTION;
    }
    if (byte_count < 9u || byte_count > MODLET_MAX_PDU - 2u) {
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
        const u8 *subresponse;
        u16 record_number;
        u16 record_length;
        usize entry_size;
        modlet_err_t status;

        if ((usize)byte_count - offset < 7u) {
            return MODLET_ERR_MALFORMED;
        }
        subresponse = payload + offset;
        record_number = modlet_be16_get(subresponse + 3u);
        record_length = modlet_be16_get(subresponse + 5u);
        status = validate_write_subrequest(subresponse[0], record_number, record_length);
        if (status != MODLET_OK) {
            return status;
        }
        entry_size = 7u + (usize)record_length * 2u;
        if (entry_size > (usize)byte_count - offset) {
            return MODLET_ERR_MALFORMED;
        }
        count++;
        if (count > MODLET_MAX_FC15_SUBREQUESTS) {
            return MODLET_ERR_MALFORMED;
        }
        total_registers += record_length;
        offset += entry_size;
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
        const u8 *subresponse = payload + offset;
        u16 record_length = modlet_be16_get(subresponse + 5u);
        u16 j;

        subresponses[i].file_number = modlet_be16_get(subresponse + 1u);
        subresponses[i].record_number = modlet_be16_get(subresponse + 3u);
        subresponses[i].record_length = record_length;
        subresponses[i].registers = registers + total_registers;
        for (j = 0u; j < record_length; j++) {
            registers[total_registers + j] = modlet_be16_get(subresponse + 7u + (usize)j * 2u);
        }
        total_registers += record_length;
        offset += 7u + (usize)record_length * 2u;
    }

    response->function = function;
    response->count = (u8)count;
    response->subresponses = subresponses;
    return MODLET_OK;
}
