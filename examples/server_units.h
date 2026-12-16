#ifndef MODLET_EXAMPLE_SERVER_UNITS_H
#define MODLET_EXAMPLE_SERVER_UNITS_H

#include "modlet/modlet.h"

#if MODLET_ENABLE_TCP
static int modlet_example_should_process_tcp_unit(u8 unit, u8 server_unit) {
    return unit == server_unit;
}
#endif

#if MODLET_ENABLE_RTU
static int modlet_example_should_process_serial_unit(u8 unit, u8 server_unit) {
    return unit == server_unit || unit == 0u;
}
#endif

#endif
