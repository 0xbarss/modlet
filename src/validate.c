#include "modlet/types.h"

#include "modlet/modlet.h"
#include "validate.h"

static u16 quantity_limit(u8 function) {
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

int modlet_quantity_valid(u8 function, u16 quantity) {
    return modlet_quantity_in_range(quantity, quantity_limit(function));
}

int modlet_quantity_in_range(u16 quantity, u16 limit) {
    return limit != 0u && quantity >= 1u && quantity <= limit;
}

int modlet_address_range_valid(u16 start, u16 quantity) {
    return (u32)start + (u32)quantity <= 0x10000u;
}

int modlet_file_record_range_valid(u16 start, u16 quantity) {
    return quantity != 0u && (u32)start + (u32)quantity <= (u32)MODLET_MAX_FILE_RECORD_NUMBER + 1u;
}

int modlet_device_id_object_allowed(u8 read_code, u8 object_id) {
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

usize modlet_bit_byte_count(u16 quantity) {
    return ((usize)quantity + 7u) / 8u;
}

void modlet_clear_padding_bits(u8 *bytes, usize byte_count, u16 quantity) {
    u16 remainder = (u16)(quantity % 8u);

    if (remainder != 0u) {
        bytes[byte_count - 1u] &= (u8)((1u << remainder) - 1u);
    }
}
