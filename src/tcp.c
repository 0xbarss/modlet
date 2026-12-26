#include "modlet/types.h"

#include <string.h>

#include "bytes.h"
#include "cursor.h"
#include "modlet/modlet.h"

#define MODLET_TCP_MBAP_LEN 6u
#define MODLET_TCP_MIN_LENGTH 2u
#define MODLET_TCP_MAX_LENGTH (MODLET_MAX_TCP_ADU - MODLET_TCP_MBAP_LEN)

static modlet_err_t read_header(const uint8_t *buf, size_t len, uint16_t *length) {
    uint16_t value;

    if (len < MODLET_TCP_MBAP_LEN) {
        return MODLET_ERR_TRUNCATED;
    }
    if (modlet_be16_get(buf + 2) != 0u) {
        return MODLET_ERR_PROTOCOL_ID;
    }

    value = modlet_be16_get(buf + 4);
    if (value < MODLET_TCP_MIN_LENGTH || value > MODLET_TCP_MAX_LENGTH) {
        return MODLET_ERR_MALFORMED;
    }

    *length = value;
    return MODLET_OK;
}

modlet_err_t modlet_tcp_adu_encode(uint16_t transaction_id, uint8_t unit, const modlet_pdu_t *pdu, uint8_t *buf,
                                   size_t cap, size_t *len) {
    modlet_writer_t writer;

    if (pdu == NULL || buf == NULL || len == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    if (pdu->data == NULL && pdu->len != 0u) {
        return MODLET_ERR_NULL_POINTER;
    }
    if (pdu->len == 0u) {
        return MODLET_ERR_TRUNCATED;
    }
    if (pdu->len > MODLET_MAX_PDU) {
        return MODLET_ERR_MALFORMED;
    }
    if (cap < pdu->len + MODLET_TCP_MBAP_LEN + 1u) {
        return MODLET_ERR_BUFFER_TOO_SMALL;
    }

    modlet_writer_init(&writer, buf, cap);
    modlet_writer_put_u16(&writer, transaction_id);
    modlet_writer_put_u16(&writer, 0u);
    modlet_writer_put_u16(&writer, (uint16_t)(pdu->len + 1u));
    modlet_writer_put_u8(&writer, unit);
    modlet_writer_put(&writer, pdu->data, pdu->len);
    if (modlet_writer_status(&writer) != MODLET_OK) {
        return modlet_writer_status(&writer);
    }

    *len = modlet_writer_size(&writer);
    return MODLET_OK;
}

modlet_err_t modlet_tcp_adu_decode(const uint8_t *buf, size_t len, modlet_tcp_adu_t *adu) {
    size_t expected;
    uint16_t length;
    modlet_err_t err;

    if (buf == NULL || adu == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    if (len > MODLET_MAX_TCP_ADU) {
        return MODLET_ERR_MALFORMED;
    }

    err = read_header(buf, len, &length);
    if (err != MODLET_OK) {
        return err;
    }

    expected = MODLET_TCP_MBAP_LEN + (size_t)length;
    if (len < expected) {
        return MODLET_ERR_TRUNCATED;
    }
    if (len > expected) {
        return MODLET_ERR_MALFORMED;
    }

    adu->transaction_id = modlet_be16_get(buf);
    adu->unit = buf[MODLET_TCP_MBAP_LEN];
    adu->pdu.data = buf + MODLET_TCP_MBAP_LEN + 1u;
    adu->pdu.len = (size_t)length - 1u;
    return MODLET_OK;
}

void modlet_tcp_parser_init(modlet_tcp_parser_t *parser) {
    if (parser == NULL) {
        return;
    }

    parser->start = 0;
    parser->end = 0;
}

static void parser_compact(modlet_tcp_parser_t *parser) {
    size_t remaining = parser->end - parser->start;

    memmove(parser->buffer, parser->buffer + parser->start, remaining);
    parser->start = 0;
    parser->end = remaining;
}

modlet_err_t modlet_tcp_parser_feed(modlet_tcp_parser_t *parser, const uint8_t *data, size_t len,
                                    size_t *consumed) {
    size_t free;
    size_t count;

    if (parser == NULL || consumed == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    *consumed = 0;
    if (data == NULL) {
        return len == 0u ? MODLET_OK : MODLET_ERR_NULL_POINTER;
    }
    if (len == 0u) {
        return MODLET_OK;
    }

    free = sizeof(parser->buffer) - parser->end;
    if (len > free && parser->start > 0u) {
        parser_compact(parser);
        free = sizeof(parser->buffer) - parser->end;
    }

    count = len < free ? len : free;
    memcpy(parser->buffer + parser->end, data, count);
    parser->end += count;
    *consumed = count;
    return MODLET_OK;
}

modlet_err_t modlet_tcp_parser_next(modlet_tcp_parser_t *parser, modlet_tcp_adu_t *adu) {
    const uint8_t *frame;
    size_t available;
    size_t expected;
    uint16_t length;
    modlet_err_t err;

    if (parser == NULL || adu == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }

    available = parser->end - parser->start;
    frame = parser->buffer + parser->start;
    err = read_header(frame, available, &length);
    if (err != MODLET_OK) {
        return err;
    }

    expected = MODLET_TCP_MBAP_LEN + (size_t)length;
    if (available < expected) {
        return MODLET_ERR_TRUNCATED;
    }

    err = modlet_tcp_adu_decode(frame, expected, adu);
    if (err != MODLET_OK) {
        return err;
    }

    parser->start += expected;
    if (parser->start == parser->end) {
        parser->start = 0;
        parser->end = 0;
    }
    return MODLET_OK;
}
