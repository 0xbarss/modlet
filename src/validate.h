#ifndef MODLET_VALIDATE_H
#define MODLET_VALIDATE_H

#include "modlet/types.h"

/* Shared request validation. The quantity limit depends on the function
   code; zero is not a valid limit, so unsupported functions fail. */
int modlet_quantity_valid(uint8_t function, uint16_t quantity);

/* True when quantity is between 1 and limit inclusive. A zero limit fails. */
int modlet_quantity_in_range(uint16_t quantity, uint16_t limit);

/* True when start + quantity stays inside the 16-bit address space. */
int modlet_address_range_valid(uint16_t start, uint16_t quantity);

/* True when a file-record interval stays within record numbers 0 to 9999. */
int modlet_file_record_range_valid(uint16_t start, uint16_t quantity);

/* True when the object ID is valid for the read code. Basic covers 0x00 to
   0x02, regular covers 0x00 to 0x06, and extended or specific access covers
   0x00 to 0x06 plus the private range 0x80 to 0xFF. IDs 0x07 to 0x7F are
   reserved. */
int modlet_device_id_object_allowed(uint8_t read_code, uint8_t object_id);

/* Packed bit helpers. The final byte may contain padding bits beyond
   quantity; those bits are cleared. */
size_t modlet_bit_byte_count(uint16_t quantity);
void modlet_clear_padding_bits(uint8_t *bytes, size_t byte_count, uint16_t quantity);

#endif /* MODLET_VALIDATE_H */
