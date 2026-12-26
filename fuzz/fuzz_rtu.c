#include "modlet/modlet.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    modlet_rtu_adu_t adu;
    modlet_pdu_t pdu;
    uint8_t encoded[MODLET_MAX_RTU_ADU];
    size_t encoded_len = 0;

    if (size > MODLET_MAX_RTU_ADU) {
        return 0;
    }
    if (modlet_rtu_adu_decode(data, (size_t)size, &adu) != MODLET_OK) {
        return 0;
    }
    if (adu.pdu.len == 0u || adu.pdu.len > MODLET_MAX_PDU) {
        return 0;
    }

    pdu = adu.pdu;
    if (modlet_rtu_adu_encode(adu.unit, &pdu, encoded, sizeof(encoded), &encoded_len) ==
        MODLET_OK) {
        if (encoded_len != (size_t)size || memcmp(encoded, data, size) != 0) {
            __builtin_trap();
        }
    }
    return 0;
}
