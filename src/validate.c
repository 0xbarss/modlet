#include "modlet/types.h"

#include "modlet/modlet.h"
#include "validate.h"

static uint16_t quantity_limit(uint8_t function) {
    switch (function) {
    case MODLET_FC_READ_COILS:
    case MODLET_FC_READ_DISCRETE_INPUTS:
        return MODLET_MAX_READ_COILS;
    case MODLET_FC_READ_HOLDING_REGISTERS:
    case MODLET_FC_READ_INPUT_REGISTERS:
        return MODLET_MAX_READ_REGISTERS;
    case MODLET_FC_WRITE_MULTIPLE_COILS:
        return MODLET_MAX_WRITE_COILS;
    case MODLET_FC_WRITE_MULTIPLE_REGISTERS:
        return MODLET_MAX_WRITE_REGISTERS;
    default:
        return 0u;
    }
}

int modlet_quantity_valid(uint8_t function, uint16_t quantity) {
    return modlet_quantity_in_range(quantity, quantity_limit(function));
}

int modlet_quantity_in_range(uint16_t quantity, uint16_t limit) {
    return limit != 0u && quantity >= 1u && quantity <= limit;
}

int modlet_address_range_valid(uint16_t start, uint16_t quantity) {
    return (uint32_t)start + (uint32_t)quantity <= 0x10000u;
}

int modlet_file_record_range_valid(uint16_t start, uint16_t quantity) {
    return quantity != 0u &&
           (uint32_t)start + (uint32_t)quantity <= (uint32_t)MODLET_MAX_FILE_RECORD_NUMBER + 1u;
}

int modlet_device_id_object_allowed(uint8_t read_code, uint8_t object_id) {
    switch (read_code) {
    case MODLET_DEVID_BASIC:
        return object_id <= MODLET_DEVID_MAJOR_MINOR_REVISION;
    case MODLET_DEVID_REGULAR:
        return object_id <= MODLET_DEVID_USER_APPLICATION_NAME;
    case MODLET_DEVID_EXTENDED:
    case MODLET_DEVID_SPECIFIC:
        return object_id <= MODLET_DEVID_USER_APPLICATION_NAME || object_id >= 0x80u;
    default:
        return 0;
    }
}

size_t modlet_bit_byte_count(uint16_t quantity) {
    return ((size_t)quantity + 7u) / 8u;
}

void modlet_clear_padding_bits(uint8_t *bytes, size_t byte_count, uint16_t quantity) {
    uint16_t remainder = (uint16_t)(quantity % 8u);

    if (remainder != 0u) {
        bytes[byte_count - 1u] &= (uint8_t)((1u << remainder) - 1u);
    }
}
