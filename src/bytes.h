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

#if defined(__unix__)
#include <string.h>
#define modlet_memcpy(dst, src, n) memcpy((dst), (src), (n))
#define modlet_memmove(dst, src, n) memmove((dst), (src), (n))
#define modlet_memset(dst, val, n) memset((dst), (val), (n))
#else
/* Portable memory ops for bare-metal targets without a C library. */
static inline void *modlet_memcpy(void *dst, const void *src, size_t n) {
    uint8_t *d = (uint8_t *)dst;
    const uint8_t *s = (const uint8_t *)src;
    for (size_t i = 0; i < n; i++) {
        d[i] = s[i];
    }
    return dst;
}

static inline void *modlet_memmove(void *dst, const void *src, size_t n) {
    uint8_t *d = (uint8_t *)dst;
    const uint8_t *s = (const uint8_t *)src;
    if (d < s) {
        for (size_t i = 0; i < n; i++) {
            d[i] = s[i];
        }
    } else if (d > s) {
        for (size_t i = n; i > 0; i--) {
            d[i - 1] = s[i - 1];
        }
    }
    return dst;
}

static inline void *modlet_memset(void *dst, int val, size_t n) {
    uint8_t *d = (uint8_t *)dst;
    uint8_t v = (uint8_t)val;
    for (size_t i = 0; i < n; i++) {
        d[i] = v;
    }
    return dst;
}
#endif
