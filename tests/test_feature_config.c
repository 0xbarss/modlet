#include "modlet/modlet.h"

int main(void) {
    if (modlet_exception_response_encode(NULL, NULL, 0u, NULL) != MODLET_ERR_NULL_POINTER) {
        return 1;
    }

#if MODLET_ENABLE_CLIENT
    if (modlet_client_state(NULL) != MODLET_CLIENT_IDLE) {
        return 1;
    }
#endif

#if MODLET_ENABLE_SERVER
    if (modlet_server_init(NULL, NULL) != MODLET_ERR_NULL_POINTER) {
        return 1;
    }
#endif

#if MODLET_ENABLE_RTU
    if (modlet_rtu_adu_encode(1u, NULL, NULL, 0u, NULL) != MODLET_ERR_NULL_POINTER) {
        return 1;
    }
#endif

#if MODLET_ENABLE_TCP
    if (modlet_tcp_adu_encode(0u, 1u, NULL, NULL, 0u, NULL) != MODLET_ERR_NULL_POINTER) {
        return 1;
    }
#endif

#if MODLET_ENABLE_RTU && (MODLET_ENABLE_CLIENT || MODLET_ENABLE_SERVER)
    if (modlet_posix_serial_open(NULL, NULL, 0u) != MODLET_ERR_NULL_POINTER) {
        return 1;
    }
#endif

#if MODLET_ENABLE_TCP && (MODLET_ENABLE_CLIENT || MODLET_ENABLE_SERVER)
    if (modlet_posix_tcp_listen(NULL, NULL, 0u, NULL) != MODLET_ERR_NULL_POINTER) {
        return 1;
    }
#endif

    return 0;
}
