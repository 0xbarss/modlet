# modlet

[![CI](https://github.com/0xbarss/modlet/actions/workflows/ci.yml/badge.svg)](https://github.com/0xbarss/modlet/actions/workflows/ci.yml)
![C99](https://img.shields.io/badge/C-C99-blue)
![Version](https://img.shields.io/badge/version-v0.2.0-blue)
![License](https://img.shields.io/badge/license-MIT-green)

modlet is a portable, allocation-free Modbus RTU/TCP library in C99. The core has no
allocation, no global mutable state, and no I/O; protocol framing and POSIX host ports sit at
the edges.

## Contents

- [Why modlet?](#why-modlet)
- [Features](#features)
- [Architecture](#architecture)
- [Documentation](#documentation)
- [Install with CMake](#install-with-cmake)
- [Protocol notes](#protocol-notes)
- [Repository layout](#repository-layout)
- [Build and test](#build-and-test)
- [Examples](#examples)
- [API overview](#api-overview)
- [Verification and footprint](#verification-and-footprint)
- [Non-goals](#non-goals)
- [Troubleshooting](#troubleshooting)
- [Author and contributions](#author-and-contributions)
- [License](#license)

## Why modlet?

Many Modbus implementations tie protocol code to an RTOS, a UART driver, or a heap. modlet
keeps the PDU codec independent from framing, and framing independent from the host. A caller
supplies buffers, a transport, and a millisecond clock. The same core builds for a POSIX host
and cross-compiles for a Cortex-M0+ target.

The API covers common read/write operations, file records, and server/client functions. It is
intentionally smaller than libraries that implement every Modbus function code.

## Features

- C99 core with no `malloc`, no global mutable state, and no I/O.
- Function codes 01, 02, 03, 04, 05, 06, 0F, 10, 14, 15, 16, 17, and 2B/0E.
- Server role that decodes requests, validates them, calls application callbacks, and returns
  normal or exception responses.
- Non-blocking client with injected transport and clock; TCP matches transaction IDs, unit IDs,
  and function codes, while RTU matches unit addresses and function codes (and completes
  broadcasts after transmission).
- RTU framing with CRC-16/MODBUS, and TCP framing with the MBAP header and a streaming parser.
- POSIX serial, IPv4 TCP, and monotonic clock ports in a separate `modlet_posix` library.
- Unit tests, sanitizer builds, fuzz targets, pymodbus interoperability checks, coverage, and an
  ARM cross-compile in CI.

## Architecture

The library is split along protocol boundaries:

```text
Application callbacks                       Application requests
        |                                           |
        v                                           v
+----------------+       PDU codecs        +----------------+
| modlet_server  |<----------------------->| modlet_client  |
+----------------+                         +----------------+
        |                                           |
        +-------------- RTU / TCP framing ----------+
                              |
                     modlet_transport_t
                         /           \
                 POSIX serial      POSIX TCP
```

Layers from the wire inward:

1. **Byte helpers and CRC.** Fixed-width values are read and written byte by byte.
   Multi-byte values are big-endian. CRC-16/MODBUS is sent low byte first.
2. **Safe cursor.** A bounds-checked reader and writer carry a position and an error state.
3. **PDU codecs.** Requests, normal responses, and exception responses for the supported
   function codes. This layer has no transport knowledge.
4. **ADU framing.** RTU adds a unit address and CRC. TCP adds the MBAP header. Both wrap the
   same PDU bytes.
5. **Server and client.** The server dispatches to callbacks. The client drives a non-blocking
   send/receive transaction.
6. **Ports.** POSIX serial, sockets, and a monotonic clock. Ports are optional.

The client state machine is:

```text
IDLE -> SENDING -> WAITING -> COMPLETE
                 \-> FAILED
```

An active transaction can also be cancelled from `SENDING` or `WAITING`, entering
`CANCELLED`.

A context is caller-owned and must not be used by two threads at the same time or re-entered
from one of its callbacks. Separate contexts can run concurrently, but the library does not
synchronize application-owned callback, transport, clock, or data-table state shared between
them. Configuration is copied by value; pointers in it remain caller-owned and must outlive use.

## Documentation

Engineering guides are available in `docs/`:

- [Architecture & Design](docs/architecture.md) — layered core/edge architecture, memory ownership, client state machine, and server invariants.
- [Modbus Wire Protocol Specification](docs/protocol.md) — RTU and TCP/MBAP framing, PDU formats, limits, and exception/broadcast rules.
- [Engineering & Architectural Decisions](docs/decisions.md) — rationale and trade-offs for zero-allocation codecs, transport injection, and protocol handling.
- [Testing, Fuzzing, and Verification Strategy](docs/testing.md) — Unity unit suites, sanitizers, libFuzzer targets, `pymodbus` interop, and CI jobs.
- [Public API](docs/api.md) — CMake package use, feature selection, ownership, errors, client flow, and server callbacks.
- [Compatibility and Deprecation](docs/compatibility.md) — source/API and wire-compatibility guarantees, versioning, and removal notices.
- [Benchmark Results](docs/benchmarks.md) — recorded local codec performance and measurement environment.
- [Releases](docs/releases.md) — tag requirements, release packages, and checksums.
- [Changelog](CHANGELOG.md) — unreleased changes and release history.

## Protocol notes

| Item | v0.2 behavior |
|---|---|
| PDU | 1 to 253 bytes |
| RTU ADU | `unit (1) | PDU (1..253) | CRC low (1) | CRC high (1)`, 4 to 256 bytes |
| TCP ADU | `transaction ID (2) | protocol ID (2) | length (2) | unit (1) | PDU` |
| TCP length | Counts the unit ID plus PDU, 2 to 254 |
| TCP protocol ID | Must be zero |
| Read coils or discrete inputs | 1 to 2000 items |
| Read registers | 1 to 125 registers |
| Write coils | 1 to 1968 items |
| Write registers | 1 to 123 registers |
| Read/write multiple registers | 1 to 125 read, 1 to 121 write |
| RTU individual address | 1 to 247 |
| RTU broadcast address | 0 |

RTU frame boundaries come from the port, not from the core. The POSIX serial port returns one
frame after the line has been idle for 3.5 characters at the configured baud rate, clamped to at
least 2 ms, and discards oversized (`> 256`-byte) frames until the line goes idle. RTU frames
for another unit address are ignored by the server example, while supported broadcast writes to
unit 0 are processed without transmitting a response; the ADU decoder itself only checks length
and CRC.

TCP requests may arrive split across reads or several frames may arrive in one read. The stream
parser buffers incomplete frames and returns complete frames one at a time. A client response
with a mismatched transaction ID, unit ID, or function code is discarded while the request
remains outstanding.

The server generates exception codes 01 to 04:

| Library result | Exception code |
|---|---|
| Unsupported function | 01, illegal function |
| Invalid address or callback `MODLET_ERR_ADDRESS` | 02, illegal data address |
| Invalid quantity, value, or malformed request | 03, illegal data value |
| Any other callback error | 04, server device failure |

Codes 0A and 0B are defined for gateway responses but are not generated by the core. A
received exception code outside the known set is treated as malformed.

## Repository layout

```text
include/modlet/modlet.h   public API
include/modlet/types.h    uint8_t, uint16_t, uint32_t, size_t types
src/                      PDU codecs, CRC, server, client, RTU, TCP, ports
docs/                     architecture, protocol, decisions, and testing guides
tests/                    Unity suites and negative tests
examples/                 serial/TCP server and client demos
fuzz/                     Clang libFuzzer targets
interop/                  pymodbus interoperability harness and runner
```

## Build and test

Requirements: a C99 compiler, CMake 3.20 or newer, and a POSIX host for the port library.
The test build fetches Unity 2.7.0, so it needs network access the first time.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

Client, server, RTU, and TCP support can be disabled independently with
`MODLET_ENABLE_CLIENT`, `MODLET_ENABLE_SERVER`, `MODLET_ENABLE_RTU`, and
`MODLET_ENABLE_TCP`. All default to `ON`; a client requires at least one transport, while a
server can be built with both transports disabled for PDU-only use. CMake propagates the selected
values to consumers. Direct-source builds may define the same macros as `0` or `1` when compiling
both the library and its callers; an omitted macro defaults to enabled in the public header.

The `make` wrapper runs the same Debug configure, build, and test flow:

```sh
make
make test
```

To build the libraries and examples without fetching Unity:

```sh
cmake -S . -B build -DBUILD_TESTING=OFF
cmake --build build --parallel
```

## Install with CMake

Install the libraries, public headers, and CMake package:

```sh
cmake -S . -B build/install -DBUILD_TESTING=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build build/install --parallel
cmake --install build/install --prefix "$PWD/build/prefix"
```

In a consumer project, call `find_package(modlet CONFIG REQUIRED)` and link
`modlet::modlet`. The optional POSIX adapters are available as `modlet::modlet_posix` when the
build includes them. See the [public API guide](docs/api.md) for feature selection, ownership,
and error-handling details.

The library is compiled with `-ffunction-sections -fdata-sections`, so each function and object
lives in its own ELF section. To remove unused code, link your application with
`-Wl,--gc-sections`; otherwise the full archive is linked and no size savings are realized.

Link-time optimization (LTO) is opt-in via `MODLET_LTO=ON`. Because LTO archives are
compiler-version-tied, the option defaults to OFF. Enable it for minimal linked size:

```sh
cmake -S . -B build/lto -DCMAKE_BUILD_TYPE=Release -DMODLET_LTO=ON
cmake --build build/lto --parallel
```

FC 14/15 file-record codecs and server dispatch are enabled by default via
`MODLET_ENABLE_FILE_RECORDS=ON`. Disable them to omit file-record handling from
size-constrained builds:

```sh
cmake -S . -B build/norecords -DCMAKE_BUILD_TYPE=Release -DMODLET_ENABLE_FILE_RECORDS=OFF
cmake --build build/norecords --parallel
```

When OFF, FC 14 and FC 15 requests return exception 01 (illegal function), and the
file-record codec translation units are not compiled.

FC 2B/0E device-identification handling is enabled by default via
`MODLET_ENABLE_DEVICE_ID=ON`. Disable it to omit device-identification handling from
size-constrained builds:

```sh
cmake -S . -B build/nodeviceid -DCMAKE_BUILD_TYPE=Release -DMODLET_ENABLE_DEVICE_ID=OFF
cmake --build build/nodeviceid --parallel
```

When OFF, FC 2B requests return exception 01 (illegal function), and the device-ID
codec translation unit is not compiled.

Sanitizer build:

```sh
cmake -S . -B build/sanitize -DCMAKE_BUILD_TYPE=Debug -DMODLET_SANITIZE=ON
cmake --build build/sanitize --parallel
ctest --test-dir build/sanitize --output-on-failure
```

## Examples

The examples expose unit 1 with 16 coils, discrete inputs, holding registers, input registers, and
file 0 with 16 records. The server also serves a small device identification table through FC
`2B`/`0E`. The server handles one connection (TCP) or exits after 5 seconds of serial idle time.
The client exercises the supported function codes against it. CMake builds each role's example
when that role and at least one of its transport features are enabled; the same executable accepts only the
transports enabled for that build.

TCP, in two terminals:

```sh
./build/modlet_example_server tcp 127.0.0.1 15020
./build/modlet_example_client tcp 127.0.0.1 15020
```

Serial over a pair of pseudo-terminals:

```sh
socat -d -d pty,raw,echo=0 pty,raw,echo=0
```

Start the server on one printed path and the client on the other:

```sh
./build/modlet_example_server serial /dev/pts/5 115200
./build/modlet_example_client serial /dev/pts/6 115200
```

The client prints the decoded responses and exits with status 0 when every transaction
completes.

Bare-metal RTU server:

`examples/bare_metal_server.c` demonstrates integrating modlet with a bare-metal UART driver
using idle-line frame detection. It uses only the core `libmodlet.a` API (RTU framing, PDU
codecs, CRC-16, server dispatcher) — no POSIX headers — and cross-compiles for ARM Cortex-M
targets. The UART layer is a function-pointer abstraction you map to your MCU's registers and
interrupt handler. Build it with:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target modlet_example_bare_metal_server
```

For compile-only ARM cross-checking:

```sh
arm-none-eabi-gcc -std=c99 -Wall -Wextra -Wpedantic -Werror \
  -mcpu=cortex-m0plus -mthumb \
  -DMODLET_ENABLE_RTU=1 -DMODLET_ENABLE_SERVER=1 \
  -I include -c examples/bare_metal_server.c -o /dev/null
```

To build either role with only one transport, disable the other transport and the unused role.
For example, a TCP-only client:

```sh
cmake -S . -B build/client-tcp -DBUILD_TESTING=OFF \
  -DMODLET_ENABLE_SERVER=OFF -DMODLET_ENABLE_RTU=OFF
cmake --build build/client-tcp --target modlet_example_client
./build/client-tcp/modlet_example_client tcp 127.0.0.1 15020
```

For a serial-only server, disable the client and TCP support:

```sh
cmake -S . -B build/server-serial -DBUILD_TESTING=OFF \
  -DMODLET_ENABLE_CLIENT=OFF -DMODLET_ENABLE_TCP=OFF
cmake --build build/server-serial --target modlet_example_server
./build/server-serial/modlet_example_server serial /dev/ttyUSB0 115200
```

The corresponding `modlet_example_client` and `modlet_example_server` targets are also available
for serial-only clients and TCP-only servers by selecting the role and transport options in the
same way.

## API overview

Include `modlet/modlet.h`. All buffers and contexts are caller-owned.

| API group | Main declarations |
|---|---|
| Common types | `modlet_err_t`, `modlet_pdu_t`, `uint8_t`, `uint16_t`, `uint32_t`, `size_t` |
| PDU codecs | `modlet_read_bits_*`, `modlet_read_registers_*`, `modlet_write_single_*`, `modlet_write_multiple_*`, `modlet_mask_write_register_*`, `modlet_read_write_registers_*`, `modlet_read_file_record_*`, `modlet_write_file_record_*`, `modlet_read_device_id_*` |
| Exceptions | `modlet_exception_response_encode`, `modlet_exception_response_decode` |
| Server | `modlet_server_t`, `modlet_server_callbacks_t`, `modlet_server_init`, `modlet_server_process` |
| RTU framing | `modlet_rtu_adu_encode`, `modlet_rtu_adu_decode`, `modlet_crc16` |
| TCP framing | `modlet_tcp_adu_encode`, `modlet_tcp_adu_decode`, `modlet_tcp_parser_*` |
| Client | `modlet_client_t`, `modlet_client_config_t`, `modlet_client_start`, `modlet_client_poll`, `modlet_client_response` |
| Ports | `modlet_posix_clock`, `modlet_posix_serial_*`, `modlet_posix_tcp_*`, `modlet_transport_t` |

The client does not block. Call `modlet_client_poll` until the state is `COMPLETE` or `FAILED`;
a completed response view remains valid until the next `start` or `init`.

## Verification and footprint

Validation snapshot from commit `3e81775` (16 December 2026):

| Check | Result |
|---|---|
| Unit tests | 19 Unity suites; 21 CTest checks including the feature probe and matrix |
| Coverage (`src/`) | 89.4% lines, 99.3% functions, 81.6% branches |
| pymodbus interoperability | 4/4 scenarios: client and server roles, TCP and serial |
| Fuzzing | 150,000 libFuzzer executions across RTU, TCP, and PDU targets, zero findings |
| Cortex-M0+ footprint | 12,376 bytes text, 0 bytes data, 0 bytes bss in `MinSizeRel` |

The footprint is measured with `arm-none-eabi-size -t` on the core `libmodlet.a` built with
`-mcpu=cortex-m0plus -mthumb` and `-ffunction-sections -fdata-sections`. It is a compile-only
measurement; no physical hardware validation is claimed.

Run the interoperability checks with a pinned pymodbus environment:

```sh
python3 -m venv build/interop-venv
build/interop-venv/bin/pip install -r interop/requirements.txt
build/interop-venv/bin/python interop/run_interop.py build/modlet_interop
```

Run a short fuzz smoke test with Clang:

```sh
cmake -S . -B build/fuzz -DCMAKE_C_COMPILER=clang -DBUILD_TESTING=OFF -DMODLET_FUZZ=ON
cmake --build build/fuzz --parallel
for target in pdu rtu tcp; do
  ./build/fuzz/fuzz_$target -runs=50000
done
```

## Non-goals

- Modbus ASCII and TLS.
- Optional function codes FC `07`, `08`, `0B`, `0C`, `11`, and `18`.
- Multi-master arbitration.
- Real-time guarantees on hardware.
- Allocation, dynamic dispatch, or hidden global state in the core.
- A hardware validation claim. The project is host-tested and cross-compiled.

## Troubleshooting

1. **CMake cannot fetch Unity.** The default test build uses Unity 2.7.0 over the network. Use
   `-DBUILD_TESTING=OFF` for an offline library build.
2. **The serial demo times out.** Check that both `socat` paths are used by different processes,
   both are raw, and both ends use the same baud rate. Only one process should open each pty.
3. **The TCP demo cannot connect.** Check that the server is running first and that port 15020 is
   free. The example listens only on the host passed on the command line.
4. **The server ignores a request.** The examples use unit 1. Frames addressed to another unit
   are ignored before dispatch, and malformed RTU frames are dropped.

## Author and contributions

Created and maintained by [@0xbarss](https://github.com/0xbarss). Open an issue or pull request
for bugs and changes. Include a test for behavioral changes and keep the core free of allocation
and host I/O.

## License

MIT. See [LICENSE](LICENSE).

The software is provided without warranty. RTU behavior on real hardware depends on the UART,
driver timing, and electrical setup; test on the target before deployment.
