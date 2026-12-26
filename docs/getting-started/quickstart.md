# Quick Start — modlet

Connect to a Modbus device from C in 3 steps.

## 1. Build modlet

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

This builds `libmodlet.a` and `libmodlet_posix.a` with all features on (client, server, RTU, TCP).
The test build fetches Unity 2.7.0, so it needs network access the first time. For an offline
library build, add `-DBUILD_TESTING=OFF`.

## 2. Connect from C

Include `modlet/modlet.h`. All buffers and contexts are caller-owned.

Here is a minimal TCP client that reads two holding registers from unit 1:

```c
#define _POSIX_C_SOURCE 200809L

#include "modlet/modlet.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static void sleep_ms(long ms) {
    struct timespec ts;
    ts.tv_sec = ms / 1000;
    ts.tv_nsec = (ms % 1000) * 1000000L;
    nanosleep(&ts, NULL);
}

static modlet_err_t transact(modlet_client_t *client, const modlet_pdu_t *request,
                             modlet_pdu_t *response) {
    modlet_err_t err = modlet_client_start(client, 0x0001u, request);
    if (err != MODLET_OK) {
        return err;
    }

    for (;;) {
        modlet_client_state_t state;

        err = modlet_client_poll(client);
        state = modlet_client_state(client);
        if (state == MODLET_CLIENT_COMPLETE) {
            if (err != MODLET_OK) {
                return err;
            }
            return modlet_client_response(client, response);
        }
        if (state == MODLET_CLIENT_FAILED) {
            return err != MODLET_OK ? err : MODLET_ERR_STATE;
        }
        if (err != MODLET_OK) {
            return err;
        }
        sleep_ms(1);
    }
}

int main(void) {
    modlet_posix_socket_t socket = {0};
    modlet_client_config_t config;
    modlet_client_t client;
    modlet_pdu_t request, response;

    /* Connect to a Modbus TCP server on port 15020. */
    if (modlet_posix_tcp_connect(&socket, "127.0.0.1", 15020) != MODLET_OK) {
        fprintf(stderr, "connect failed\n");
        return 1;
    }

    memset(&config, 0, sizeof(config));
    config.transport = modlet_posix_socket_transport(&socket);
    config.clock = modlet_posix_clock;
    config.unit = 1;
    config.timeout_ms = 2000;

    if (modlet_client_init(&client, &config) != MODLET_OK) {
        fprintf(stderr, "client init failed\n");
        return 1;
    }

    /* Build a Read Holding Registers request (FC 03), address 0, quantity 2. */
    uint8_t req_buf[MODLET_MAX_PDU];
    size_t req_len = 0;
    modlet_read_registers_request_t req = {3, 0x0000u, 2};
    if (modlet_read_registers_request_encode(&req, req_buf, sizeof(req_buf), &req_len) !=
        MODLET_OK) {
        fprintf(stderr, "build request failed\n");
        return 1;
    }

    request.data = req_buf;
    request.len = req_len;

    uint8_t resp_buf[MODLET_MAX_PDU];
    response.data = resp_buf;
    response.len = sizeof(resp_buf);

    if (transact(&client, &request, &response) != MODLET_OK) {
        fprintf(stderr, "transaction failed\n");
        return 1;
    }

    printf("transaction complete: %u response bytes\n", (unsigned)response.len);

    modlet_posix_socket_close(&socket);
    return 0;
}
```

Build it against the installed package:

```sh
gcc -std=c99 -Wall -Wextra -Wpedantic -Werror \
  -I build/prefix/include \
  my_client.c -o my_client \
  -L build/prefix/lib -lmodlet -lmodlet_posix
```

## 3. Run the examples

modlet ships with TCP/serial server and client examples plus a bare-metal RTU server example.

TCP, in two terminals:

```sh
./build/modlet_example_server tcp 127.0.0.1 15020
./build/modlet_example_client tcp 127.0.0.1 15020
```

Serial over pseudo-terminals:

```sh
socat -d -d pty,raw,echo=0 pty,raw,echo=0
./build/modlet_example_server serial /dev/pts/5 115200
./build/modlet_example_client serial /dev/pts/6 115200
```

Bare-metal RTU server (compile-only ARM check):

```sh
arm-none-eabi-gcc -std=c99 -Wall -Wextra -Wpedantic -Werror \
  -mcpu=cortex-m0plus -mthumb \
  -DMODLET_ENABLE_RTU=1 -DMODLET_ENABLE_SERVER=1 \
  -I include -c examples/bare_metal_server.c -o /dev/null
```

## Next Steps

- [Public API](../reference/api.md) — full API reference, feature selection, ownership, and error handling
- [Modbus Wire Protocol](../reference/protocol.md) — framing, PDU formats, exception and broadcast rules
- [Architecture & Design](../concepts/architecture.md) — layered core/edge architecture and state machines
- [Testing, Fuzzing, and Verification](../guides/testing.md) — how quality is verified
- [Troubleshooting](../troubleshooting.md) — common issues and fixes
