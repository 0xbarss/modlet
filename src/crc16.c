#include "types.h"

#include "modlet/modlet.h"

/* CRC-16/MODBUS: reflected polynomial 0xA001, initial value 0xFFFF, no final
   xor. The wire order is low byte first, which the RTU framing layer handles. */
u16 modlet_crc16(const u8 *data, usize len) {
    u16 crc = 0xFFFFu;
    usize i;

    if (data == NULL) {
        return crc;
    }

    for (i = 0; i < len; i++) {
        u8 bit;

        crc ^= (u16)data[i];
        for (bit = 0; bit < 8u; bit++) {
            if ((crc & 1u) != 0u) {
                crc = (u16)((crc >> 1) ^ 0xA001u);
            } else {
                crc = (u16)(crc >> 1);
            }
        }
    }

    return crc;
}
