#include "modlet/types.h"

#include "bytes.h"
#include "cursor.h"

void modlet_reader_init(modlet_reader_t *r, const uint8_t *data, size_t len) {
    if (r == NULL) {
        return;
    }

    r->data = data;
    r->len = len;
    r->pos = 0;
    r->err = (data == NULL && len != 0) ? MODLET_ERR_NULL_POINTER : MODLET_OK;
}

modlet_err_t modlet_reader_status(const modlet_reader_t *r) {
    return r == NULL ? MODLET_ERR_NULL_POINTER : r->err;
}

size_t modlet_reader_remaining(const modlet_reader_t *r) {
    return r == NULL ? 0 : r->len - r->pos;
}

void modlet_reader_fail(modlet_reader_t *r, modlet_err_t err) {
    if (r == NULL || r->err != MODLET_OK || err == MODLET_OK) {
        return;
    }

    r->err = err;
}

const uint8_t *modlet_reader_take(modlet_reader_t *r, size_t n) {
    const uint8_t *p;

    if (r == NULL || r->err != MODLET_OK) {
        return NULL;
    }
    if (n > r->len - r->pos) {
        r->err = MODLET_ERR_TRUNCATED;
        return NULL;
    }
    if (n == 0) {
        return r->data;
    }

    p = r->data + r->pos;
    r->pos += n;
    return p;
}

uint8_t modlet_reader_get_u8(modlet_reader_t *r) {
    const uint8_t *p = modlet_reader_take(r, 1);

    return p == NULL ? 0 : p[0];
}

uint16_t modlet_reader_get_u16(modlet_reader_t *r) {
    const uint8_t *p = modlet_reader_take(r, 2);

    return p == NULL ? 0 : modlet_be16_get(p);
}

void modlet_writer_init(modlet_writer_t *w, uint8_t *data, size_t cap) {
    if (w == NULL) {
        return;
    }

    w->data = data;
    w->cap = cap;
    w->pos = 0;
    w->err = (data == NULL && cap != 0) ? MODLET_ERR_NULL_POINTER : MODLET_OK;
}

modlet_err_t modlet_writer_status(const modlet_writer_t *w) {
    return w == NULL ? MODLET_ERR_NULL_POINTER : w->err;
}

size_t modlet_writer_size(const modlet_writer_t *w) {
    return w == NULL ? 0 : w->pos;
}

void modlet_writer_fail(modlet_writer_t *w, modlet_err_t err) {
    if (w == NULL || w->err != MODLET_OK || err == MODLET_OK) {
        return;
    }

    w->err = err;
}

void modlet_writer_put_u8(modlet_writer_t *w, uint8_t value) {
    if (w == NULL || w->err != MODLET_OK) {
        return;
    }
    if (w->cap - w->pos < 1) {
        w->err = MODLET_ERR_BUFFER_TOO_SMALL;
        return;
    }

    w->data[w->pos] = value;
    w->pos += 1;
}

void modlet_writer_put_u16(modlet_writer_t *w, uint16_t value) {
    if (w == NULL || w->err != MODLET_OK) {
        return;
    }
    if (w->cap - w->pos < 2) {
        w->err = MODLET_ERR_BUFFER_TOO_SMALL;
        return;
    }

    modlet_be16_put(w->data + w->pos, value);
    w->pos += 2;
}

void modlet_writer_put(modlet_writer_t *w, const uint8_t *data, size_t n) {

    if (w == NULL || w->err != MODLET_OK) {
        return;
    }
    if (data == NULL && n != 0) {
        w->err = MODLET_ERR_NULL_POINTER;
        return;
    }
    if (n > w->cap - w->pos) {
        w->err = MODLET_ERR_BUFFER_TOO_SMALL;
        return;
    }

    if (n == 0) {
        return;
    }

    modlet_memcpy(w->data + w->pos, data, n);
    w->pos += n;
}
