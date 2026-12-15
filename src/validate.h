#ifndef MODLET_VALIDATE_H
#define MODLET_VALIDATE_H

#include "types.h"

/* Shared request validation. The quantity limit depends on the function
   code; zero is not a valid limit, so unsupported functions fail. */
int modlet_quantity_valid(u8 function, u16 quantity);

/* True when quantity is between 1 and limit inclusive. A zero limit fails. */
int modlet_quantity_in_range(u16 quantity, u16 limit);

/* True when start + quantity stays inside the 16-bit address space. */
int modlet_address_range_valid(u16 start, u16 quantity);

/* Packed bit helpers. The final byte may contain padding bits beyond
   quantity; those bits are cleared. */
usize modlet_bit_byte_count(u16 quantity);
void modlet_clear_padding_bits(u8 *bytes, usize byte_count, u16 quantity);

#endif /* MODLET_VALIDATE_H */
