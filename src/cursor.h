#ifndef MODLET_CURSOR_H
#define MODLET_CURSOR_H

#include "modlet/modlet.h"

/* Bounds-checked byte cursors. A cursor carries a position and a sticky error
   state. After the first failure, later reads or writes do nothing and the
   position stops advancing. All multi-byte wire values are big-endian.

   A reader reports MODLET_ERR_TRUNCATED when a field extends past the input
   and MODLET_ERR_NULL_POINTER when a non-empty view has no data. A writer
   reports MODLET_ERR_BUFFER_TOO_SMALL when a field does not fit and
   MODLET_ERR_NULL_POINTER for a null source. */

typedef struct modlet_reader {
    const uint8_t *data;
    size_t len;
    size_t pos;
    modlet_err_t err;
} modlet_reader_t;

typedef struct modlet_writer {
    uint8_t *data;
    size_t cap;
    size_t pos;
    modlet_err_t err;
} modlet_writer_t;

void modlet_reader_init(modlet_reader_t *r, const uint8_t *data, size_t len);
modlet_err_t modlet_reader_status(const modlet_reader_t *r);
size_t modlet_reader_remaining(const modlet_reader_t *r);
void modlet_reader_fail(modlet_reader_t *r, modlet_err_t err);
uint8_t modlet_reader_get_u8(modlet_reader_t *r);
uint16_t modlet_reader_get_u16(modlet_reader_t *r);
const uint8_t *modlet_reader_take(modlet_reader_t *r, size_t n);

void modlet_writer_init(modlet_writer_t *w, uint8_t *data, size_t cap);
modlet_err_t modlet_writer_status(const modlet_writer_t *w);
size_t modlet_writer_size(const modlet_writer_t *w);
void modlet_writer_fail(modlet_writer_t *w, modlet_err_t err);
void modlet_writer_put_u8(modlet_writer_t *w, uint8_t value);
void modlet_writer_put_u16(modlet_writer_t *w, uint16_t value);
void modlet_writer_put(modlet_writer_t *w, const uint8_t *data, size_t n);

#endif /* MODLET_CURSOR_H */
