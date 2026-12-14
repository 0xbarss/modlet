#include "modlet/modlet.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    modlet_rtu_adu_t adu;
    modlet_pdu_t pdu;
    u8 encoded[MODLET_MAX_RTU_ADU];
    usize encoded_len = 0;

    if (size > MODLET_MAX_RTU_ADU) {
        return 0;
    }
    if (modlet_rtu_adu_decode(data, (usize)size, &adu) != MODLET_OK) {
        return 0;
    }
    if (adu.pdu.len == 0u || adu.pdu.len > MODLET_MAX_PDU) {
        return 0;
    }

    pdu = adu.pdu;
    if (modlet_rtu_adu_encode(adu.unit, &pdu, encoded, sizeof(encoded), &encoded_len) ==
        MODLET_OK) {
        if (encoded_len != (usize)size || memcmp(encoded, data, size) != 0) {
            __builtin_trap();
        }
    }
    return 0;
}
