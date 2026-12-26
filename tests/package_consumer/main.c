#include "modlet/modlet.h"

int main(void) {
#if MODLET_PACKAGE_HAS_POSIX
    (void)modlet_posix_clock(0);
#endif
    uint8_t response[2];
    size_t len = 0u;
    modlet_exception_response_t exception = {3u, MODLET_EXC_ILLEGAL_DATA_ADDRESS};
    if (modlet_exception_response_encode(&exception, response, sizeof(response), &len) !=
            MODLET_OK ||
        len != sizeof(response) || response[0] != 0x83u || response[1] != 0x02u) {
        return 1;
    }
#if MODLET_ENABLE_RTU
    if (modlet_crc16((const uint8_t *)"123456789", 9u) != 0x4B37u) {
        return 1;
    }
#endif
    return 0;
}
