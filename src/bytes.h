#ifndef MODLET_BYTES_H
#define MODLET_BYTES_H

#include "modlet/types.h"

/* Wire values are big-endian. Helpers operate on exactly two bytes and do
   not read or write beyond them. */
static inline uint16_t modlet_be16_get(const uint8_t *p) {
    return (uint16_t)(((uint16_t)p[0] << 8) | (uint16_t)p[1]);
}

static inline void modlet_be16_put(uint8_t *p, uint16_t value) {
    p[0] = (uint8_t)(value >> 8);
    p[1] = (uint8_t)(value & 0xFFu);
}

#endif /* MODLET_BYTES_H */
