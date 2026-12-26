#ifndef TYPES_H
#define TYPES_H

/*
 * types.h
 * Standard fixed-width and size types used by this project.
 *
 * Public headers expose only stdint/stddef types (uint8_t, uint16_t,
 * uint32_t, size_t) to avoid collisions with consumer typedefs. Internal
 * code may define short aliases (u8, u16, u32, usize) in a non-installed
 * header if desired.
 */

#include <stddef.h>
#include <stdint.h>

#endif /* TYPES_H */
