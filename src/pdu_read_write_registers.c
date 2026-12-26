#include "modlet/types.h"

#include "bytes.h"
#include "cursor.h"
#include "modlet/modlet.h"
#include "validate.h"

modlet_err_t
modlet_read_write_registers_request_encode(const modlet_read_write_registers_request_t *request,
                                           uint8_t *buf, size_t cap, size_t *len) {
    modlet_writer_t writer;
    size_t required;
    uint16_t i;

    if (request == NULL || buf == NULL || len == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    if (request->function != MODLET_FC_READ_WRITE_MULTIPLE_REGISTERS) {
        return MODLET_ERR_UNSUPPORTED_FUNCTION;
    }
    if (!modlet_quantity_in_range(request->read_quantity, MODLET_MAX_READ_REGISTERS)) {
        return MODLET_ERR_QUANTITY;
    }
    if (!modlet_quantity_in_range(request->write_quantity, MODLET_MAX_FC17_WRITE_REGISTERS)) {
        return MODLET_ERR_QUANTITY;
    }
    if (!modlet_address_range_valid(request->read_start, request->read_quantity)) {
        return MODLET_ERR_ADDRESS;
    }
    if (!modlet_address_range_valid(request->write_start, request->write_quantity)) {
        return MODLET_ERR_ADDRESS;
    }
    if (request->values == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }

    required = 10u + (size_t)request->write_quantity * 2u;
    if (cap < required) {
        return MODLET_ERR_BUFFER_TOO_SMALL;
    }

    modlet_writer_init(&writer, buf, cap);
    modlet_writer_put_u8(&writer, request->function);
    modlet_writer_put_u16(&writer, request->read_start);
    modlet_writer_put_u16(&writer, request->read_quantity);
    modlet_writer_put_u16(&writer, request->write_start);
    modlet_writer_put_u16(&writer, request->write_quantity);
    modlet_writer_put_u8(&writer, (uint8_t)(request->write_quantity * 2u));
    for (i = 0; i < request->write_quantity; i++) {
        modlet_writer_put_u16(&writer, request->values[i]);
    }
    if (modlet_writer_status(&writer) != MODLET_OK) {
        return modlet_writer_status(&writer);
    }

    *len = modlet_writer_size(&writer);
    return MODLET_OK;
}

modlet_err_t
modlet_read_write_registers_request_decode(const uint8_t *buf, size_t len,
                                           modlet_read_write_registers_request_t *request,
                                           uint16_t *values, size_t cap) {
    modlet_reader_t reader;
    const uint8_t *input;
    uint8_t function;
    uint16_t read_start;
    uint16_t read_quantity;
    uint16_t write_start;
    uint16_t write_quantity;
    uint8_t byte_count;
    uint16_t i;

    if (request == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }

    modlet_reader_init(&reader, buf, len);
    function = modlet_reader_get_u8(&reader);
    read_start = modlet_reader_get_u16(&reader);
    read_quantity = modlet_reader_get_u16(&reader);
    write_start = modlet_reader_get_u16(&reader);
    write_quantity = modlet_reader_get_u16(&reader);
    byte_count = modlet_reader_get_u8(&reader);
    if (modlet_reader_status(&reader) != MODLET_OK) {
        return modlet_reader_status(&reader);
    }
    if (function != MODLET_FC_READ_WRITE_MULTIPLE_REGISTERS) {
        return MODLET_ERR_UNSUPPORTED_FUNCTION;
    }
    if (!modlet_quantity_in_range(read_quantity, MODLET_MAX_READ_REGISTERS)) {
        return MODLET_ERR_QUANTITY;
    }
    if (!modlet_quantity_in_range(write_quantity, MODLET_MAX_FC17_WRITE_REGISTERS)) {
        return MODLET_ERR_QUANTITY;
    }
    if ((size_t)byte_count != (size_t)write_quantity * 2u) {
        return MODLET_ERR_MALFORMED;
    }

    input = modlet_reader_take(&reader, byte_count);
    if (input == NULL) {
        return modlet_reader_status(&reader);
    }
    if (modlet_reader_remaining(&reader) != 0u) {
        return MODLET_ERR_MALFORMED;
    }
    if (!modlet_address_range_valid(read_start, read_quantity) ||
        !modlet_address_range_valid(write_start, write_quantity)) {
        return MODLET_ERR_ADDRESS;
    }
    if (values == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    if ((size_t)write_quantity > cap) {
        return MODLET_ERR_BUFFER_TOO_SMALL;
    }

    for (i = 0; i < write_quantity; i++) {
        values[i] = modlet_be16_get(input + (size_t)i * 2u);
    }

    request->function = function;
    request->read_start = read_start;
    request->read_quantity = read_quantity;
    request->write_start = write_start;
    request->write_quantity = write_quantity;
    request->values = values;
    return MODLET_OK;
}

modlet_err_t
modlet_read_write_registers_response_encode(const modlet_read_write_registers_response_t *response,
                                            uint8_t *buf, size_t cap, size_t *len) {
    modlet_writer_t writer;
    size_t required;
    uint16_t i;

    if (response == NULL || buf == NULL || len == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    if (response->function != MODLET_FC_READ_WRITE_MULTIPLE_REGISTERS) {
        return MODLET_ERR_UNSUPPORTED_FUNCTION;
    }
    if (!modlet_quantity_in_range(response->quantity, MODLET_MAX_READ_REGISTERS)) {
        return MODLET_ERR_QUANTITY;
    }
    if (response->registers == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }

    required = 2u + (size_t)response->quantity * 2u;
    if (cap < required) {
        return MODLET_ERR_BUFFER_TOO_SMALL;
    }

    modlet_writer_init(&writer, buf, cap);
    modlet_writer_put_u8(&writer, response->function);
    modlet_writer_put_u8(&writer, (uint8_t)(response->quantity * 2u));
    for (i = 0; i < response->quantity; i++) {
        modlet_writer_put_u16(&writer, response->registers[i]);
    }
    if (modlet_writer_status(&writer) != MODLET_OK) {
        return modlet_writer_status(&writer);
    }

    *len = modlet_writer_size(&writer);
    return MODLET_OK;
}

modlet_err_t
modlet_read_write_registers_response_decode(const uint8_t *buf, size_t len,
                                            modlet_read_write_registers_response_t *response,
                                            uint16_t *registers, size_t cap) {
    modlet_reader_t reader;
    const uint8_t *values;
    uint8_t function;
    uint8_t byte_count;
    uint16_t quantity;
    uint16_t i;

    if (response == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }

    modlet_reader_init(&reader, buf, len);
    function = modlet_reader_get_u8(&reader);
    byte_count = modlet_reader_get_u8(&reader);
    if (modlet_reader_status(&reader) != MODLET_OK) {
        return modlet_reader_status(&reader);
    }
    if (function != MODLET_FC_READ_WRITE_MULTIPLE_REGISTERS) {
        return MODLET_ERR_UNSUPPORTED_FUNCTION;
    }
    if ((byte_count & 1u) != 0u) {
        return MODLET_ERR_MALFORMED;
    }

    quantity = (uint16_t)(byte_count / 2u);
    if (!modlet_quantity_in_range(quantity, MODLET_MAX_READ_REGISTERS)) {
        return MODLET_ERR_QUANTITY;
    }

    values = modlet_reader_take(&reader, byte_count);
    if (values == NULL) {
        return modlet_reader_status(&reader);
    }
    if (modlet_reader_remaining(&reader) != 0u) {
        return MODLET_ERR_MALFORMED;
    }
    if (registers == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    if ((size_t)quantity > cap) {
        return MODLET_ERR_BUFFER_TOO_SMALL;
    }

    for (i = 0; i < quantity; i++) {
        registers[i] = modlet_be16_get(values + (size_t)i * 2u);
    }

    response->function = function;
    response->quantity = quantity;
    response->registers = registers;
    return MODLET_OK;
}
