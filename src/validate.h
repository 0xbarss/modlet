#ifndef MODLET_VALIDATE_H
#define MODLET_VALIDATE_H

#include "modlet/types.h"

/* Shared request validation. The quantity limit depends on the function
   code; zero is not a valid limit, so unsupported functions fail. */
int modlet_quantity_valid(u8 function, u16 quantity);

/* True when quantity is between 1 and limit inclusive. A zero limit fails. */
int modlet_quantity_in_range(u16 quantity, u16 limit);

/* True when start + quantity stays inside the 16-bit address space. */
int modlet_address_range_valid(u16 start, u16 quantity);

/* True when a file-record interval stays within record numbers 0 to 9999. */
int modlet_file_record_range_valid(u16 start, u16 quantity);

/* True when the object ID is valid for the read code. Basic covers 0x00 to
   0x02, regular covers 0x00 to 0x06, and extended or specific access covers
   0x00 to 0x06 plus the private range 0x80 to 0xFF. IDs 0x07 to 0x7F are
   reserved. */
int modlet_device_id_object_allowed(u8 read_code, u8 object_id);

/* Packed bit helpers. The final byte may contain padding bits beyond
   quantity; those bits are cleared. */
usize modlet_bit_byte_count(u16 quantity);
void modlet_clear_padding_bits(u8 *bytes, usize byte_count, u16 quantity);

#endif /* MODLET_VALIDATE_H */
