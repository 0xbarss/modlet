<div align="center">

# modlet

[![CI](https://github.com/0xbarss/modlet/actions/workflows/ci.yml/badge.svg)](https://github.com/0xbarss/modlet/actions/workflows/ci.yml)
![C99](https://img.shields.io/badge/C-C99-blue)
![Version](https://img.shields.io/badge/version-v0.3.0-blue)
![License: MIT](https://img.shields.io/badge/License-MIT-green)


**An allocation-free Modbus RTU/TCP library in C99.**

`modlet` keeps PDU codecs independent of framing, and framing independent of the host. A caller
supplies buffers, a transport, and a millisecond clock. The same core builds on POSIX hosts and
cross-compiles for ARM Cortex-M0+ targets — with no `malloc`, no global mutable state, and no I/O
in the core library.

</div>

---

## Highlights

| Feature | Description |
|:---|:---|
| **Allocation-free core** | No `malloc`, no global mutable state, no I/O in `libmodlet.a` |
| **RTU & TCP framing** | CRC-16/MODBUS RTU and MBAP-header TCP with a streaming parser |
| **Server + client** | PDU server with application callbacks; non-blocking client with injected transport |
| **POSIX ports** | Serial (parity, stop bits, RS-485), TCP (IPv4/IPv6, hostname, connect timeout), clock |
| **Size-conscious** | Independent feature switches, `-ffunction-sections -fdata-sections`, optional LTO |
| **Verified** | Unity tests, sanitizers, libFuzzer, pymodbus interop, ARM cross-compile in CI |

---

## What You Can Build

- **Embedded Modbus server** — run a PDU server on a Cortex-M0+ with RTU framing and register callbacks.
- **POSIX Modbus client/server** — non-blocking TCP/serial client and server with connect timeouts, hostname resolution, IPv6, and event-loop fd access.
- **Protocol bridge or gateway** — decode/encode RTU and TCP ADUs, match transaction/unit IDs, translate function codes to your data model.
- **Test harness / simulator** — serve coils, discrete inputs, holding registers, input registers, and file records to pymodbus or custom clients.
- **Size-constrained firmware** — disable file records, device ID, client, server, RTU, or TCP independently; link with `--gc-sections` and LTO for minimal flash footprint.

---

## Quick Start

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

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

For full build options and usage, see the [public API guide](docs/reference/api.md) and [quick start](docs/getting-started/quickstart.md).

---

## Architecture & Design

```mermaid
flowchart TD
    subgraph app["Your Application"]
        SVC["Your service code"]
        CLT["Your client code"]
    end

    subgraph lib["modlet library (allocation-free)"]
        SERVER["Server\nPDU dispatch"]
        CLIENT["Client\nnon-blocking transactions"]
        CODECS["PDU codecs\nrequest/response/exception"]
        FRAMING["ADU framing\nRTU + TCP"]
    end

    subgraph ports["POSIX host ports (optional)"]
        SERIAL["Serial port"]
        TCP["TCP sockets"]
        CLOCK["Monotonic clock"]
    end

    app --> SERVER
    app --> CLIENT
    SERVER --> CODECS
    CLIENT --> CODECS
    CODECS --> FRAMING
    FRAMING --> ports
```

Layers from the wire inward:

1. Byte helpers and CRC-16/MODBUS
2. Bounds-checked cursor (big-endian read/write)
3. PDU codecs (no transport knowledge)
4. ADU framing: RTU (unit + PDU + CRC) and TCP (MBAP header + PDU)
5. Server (dispatch to callbacks) and client (non-blocking transactions)
6. Ports: POSIX serial, sockets, clock (optional; core never touches them directly)

Client state machine:

```text
IDLE -> SENDING -> WAITING -> COMPLETE
               \-> FAILED
```

A context is caller-owned and must not be shared between threads or re-entered from its callbacks.

---

## Documentation

| Topic | Document |
|:---|:---|
| Documentation index | [docs/README.md](docs/README.md) |
| Quick start | [docs/getting-started/quickstart.md](docs/getting-started/quickstart.md) |
| Architecture & Design | [docs/concepts/architecture.md](docs/concepts/architecture.md) |
| Modbus Wire Protocol | [docs/reference/protocol.md](docs/reference/protocol.md) |
| Public API | [docs/reference/api.md](docs/reference/api.md) |
| Engineering Decisions | [docs/decisions.md](docs/decisions.md) |
| Compatibility & Deprecation | [docs/reference/compatibility.md](docs/reference/compatibility.md) |
| Testing, Fuzzing, Verification | [docs/guides/testing.md](docs/guides/testing.md) |
| Benchmark Results | [docs/benchmarks/README.md](docs/benchmarks/README.md) |
| Troubleshooting & FAQ | [docs/troubleshooting.md](docs/troubleshooting.md) |
| Releases | [docs/releases.md](docs/releases.md) |
| Changelog | [CHANGELOG.md](CHANGELOG.md) |

---

## Repository Structure

```text
include/modlet/   public API (modlet.h, types.h)
src/              PDU codecs, CRC, server, client, RTU, TCP, ports
docs/             concepts, reference, guides, benchmarks, getting-started, design
examples/         TCP/serial server & client, bare-metal RTU server
tests/            Unity suites, feature matrix, size baseline
fuzz/             Clang libFuzzer targets (PDU, RTU, TCP)
interop/          pymodbus interoperability harness
benchmarks/       Codec benchmarks
```

---

## License & Contributing

Licensed under the [MIT License](LICENSE).

Created and maintained by [@0xbarss](https://github.com/0xbarss). Open an issue or pull request
for bugs and changes. Include a test for behavioral changes and keep the core free of allocation
and host I/O. Report issues at
[github.com/0xbarss/modlet/issues](https://github.com/0xbarss/modlet/issues).
