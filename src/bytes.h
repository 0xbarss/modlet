#ifndef MODLET_BYTES_H
#define MODLET_BYTES_H

#include "modlet/types.h"

/* Wire values are big-endian. Helpers operate on exactly two bytes and do
   not read or write beyond them. */
static inline u16 modlet_be16_get(const u8 *p) {
    return (u16)(((u16)p[0] << 8) | (u16)p[1]);
}

static inline void modlet_be16_put(u8 *p, u16 value) {
    p[0] = (u8)(value >> 8);
    p[1] = (u8)(value & 0xFFu);
}

#endif /* MODLET_BYTES_H */
