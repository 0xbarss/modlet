#include "types.h"

#include "cursor.h"
#include "modlet/modlet.h"

#define MODLET_RTU_MAX_UNIT 247u

modlet_err_t modlet_rtu_adu_encode(u8 unit, const modlet_pdu_t *pdu, u8 *buf, usize cap,
                                   usize *len) {
    modlet_writer_t writer;
    u16 crc;

    if (pdu == NULL || buf == NULL || len == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    if (pdu->data == NULL && pdu->len != 0u) {
        return MODLET_ERR_NULL_POINTER;
    }
    if (unit > MODLET_RTU_MAX_UNIT) {
        return MODLET_ERR_INVALID_ARGUMENT;
    }
    if (pdu->len == 0u) {
        return MODLET_ERR_TRUNCATED;
    }
    if (pdu->len > MODLET_MAX_PDU) {
        return MODLET_ERR_MALFORMED;
    }
    if (cap < pdu->len + 3u) {
        return MODLET_ERR_BUFFER_TOO_SMALL;
    }

    modlet_writer_init(&writer, buf, cap);
    modlet_writer_put_u8(&writer, unit);
    modlet_writer_put(&writer, pdu->data, pdu->len);
    if (modlet_writer_status(&writer) != MODLET_OK) {
        return modlet_writer_status(&writer);
    }

    crc = modlet_crc16(buf, modlet_writer_size(&writer));
    modlet_writer_put_u8(&writer, (u8)(crc & 0xFFu));
    modlet_writer_put_u8(&writer, (u8)(crc >> 8));
    if (modlet_writer_status(&writer) != MODLET_OK) {
        return modlet_writer_status(&writer);
    }

    *len = modlet_writer_size(&writer);
    return MODLET_OK;
}

modlet_err_t modlet_rtu_adu_decode(const u8 *buf, usize len, modlet_rtu_adu_t *adu) {
    u16 expected;
    u16 found;

    if (buf == NULL || adu == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    if (len < 4u) {
        return MODLET_ERR_TRUNCATED;
    }
    if (len > MODLET_MAX_RTU_ADU) {
        return MODLET_ERR_MALFORMED;
    }

    found = (u16)((u16)buf[len - 2u] | ((u16)buf[len - 1u] << 8));
    expected = modlet_crc16(buf, len - 2u);
    if (found != expected) {
        return MODLET_ERR_CRC;
    }

    adu->unit = buf[0];
    adu->pdu.data = buf + 1;
    adu->pdu.len = len - 3u;
    return MODLET_OK;
}
