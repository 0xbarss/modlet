# Changelog

## [Unreleased]

## [0.3.0] - 2026-12-26

### Added

- Serial parity (none/even/odd) and stop-bit (1/2) configuration for the POSIX serial port, with `PARENB`/`PARODD`/`CSTOPB` termios mapping and opt-in `MODLET_ARM_COMPILE_CHECK` for bare-metal cross-compilation
- Bare-metal RTU server port example (`examples/bare_metal_server.c`) using only the core modlet API, with a UART driver abstraction, RX ring buffer, idle-line frame detection, and server demo callbacks
- IPv6 support for the POSIX TCP port (`address_family`: IPv4/IPv6/dual-stack), dual-stack listen with `IPV6_V6ONLY=0`, and address-family-agnostic accept
- Hostname resolution for POSIX TCP connect via `getaddrinfo`, iterating `addrinfo` results until one connects
- Application-level connect timeout for POSIX TCP connect (`connect_timeout_ms`), with non-blocking `connect()` + `poll(POLLOUT)` and `MODLET_ERR_TIMEOUT` on expiry
- Event-loop support: `modlet_posix_serial_fd()` and `modlet_posix_socket_fd()` to expose file descriptors for `poll()`/`epoll()`, plus `modlet_client_deadline_ms()` for transaction deadline tracking
- RS-485 direction control (NONE/AUTO/MANUAL) with a `set_rts` callback, `tcdrain`-based MANUAL toggling, and Linux `TIOCSRS485` AUTO mode
- Typed client request builders and validators with response validation for FC 01/02 (read bits), FC 03/04 (read registers), FC 05/06 (write single), FC 0F/10 (write multiple), FC 16 (mask write register), and FC 17 (read/write multiple registers)
- Server-side ADU helpers `modlet_server_process_rtu_adu()` and `modlet_server_process_tcp_adu()` for unit-address filtering, broadcast handling, PDU processing, and reply frame encoding
- `MODLET_CRC_MODE` build option with nibble-table (default, 32-byte) and full-table (512-byte) CRC-16 modes; `modlet_crc16_bitwise`, `modlet_crc16_nibble`, and `modlet_crc16_table` always exposed for testing
- `TCP_NODELAY` on POSIX TCP listen, accepted, and connected sockets
- Build options: `MODLET_WERROR`, `MODLET_LTO`, `MODLET_ENABLE_FILE_RECORDS`, `MODLET_ENABLE_DEVICE_ID`, `MODLET_BUILD_EXAMPLES`, `MODLET_ARM_COMPILE_CHECK`
- `-ffunction-sections -fdata-sections` on the library build target (consumer uses `-Wl,--gc-sections`)
- Linked-size regression CI job and Release+WERROR CI test job (gcc and clang)
- `modlet_add_test()` CMake helper to simplify test registration

### Changed

- Replaced unprefixed `u8`/`u16`/`u32`/`usize` typedefs with `<stdint.h>`/`<stddef.h>` types (`uint8_t`/`uint16_t`/`uint32_t`/`size_t`) across the public API, sources, tests, examples, fuzz, interop, and benchmarks
- Namespaced `types.h` under `include/modlet/types.h` (installed at `include/modlet/types.h`)
- Guarded test/example targets by source directory; parent `add_subdirectory` projects get only `modlet` and `modlet_posix` targets
- Removed unused `request_function` field from `modlet_client_config_t`
- Replaced byte-by-byte copy loops with `memcpy`/`memmove` in `tcp.c` and `cursor.c` (2–100x faster in Debug, 1.4–32x in Release for sizes ≥ 6 bytes)
- Example CLI port parsing now validates `errno`, `endptr`, and range `1..65535` via a shared `parse_port()` helper (`examples/example_utils.c`)

### Fixed

- TCP client now reads directly into the receive buffer instead of a temporary stack buffer, eliminating byte loss on coalesced frames
- Preserve TCP parser state (coalesced next-frame bytes) across transactions on the same connection; parser is (re)initialized only by `modlet_client_init`
- Reset the TCP parser after framing errors (`MODLET_ERR_PROTOCOL_ID`/`MODLET_ERR_MALFORMED`) and document the reconnect requirement in `modlet_client_poll` and `docs/reference/api.md`
- Reject non-write function codes on RTU broadcast (unit 0); only write FCs (`05`, `06`, `0F`, `10`, `15`, `16`, `17`) are accepted
- Restart FC 2B/0E Read Device Identification stream enumeration from object `0x00` on a missing `object_id`; return exception `02` if object `0x00` is also absent
- Cap `write_coils_cb` copy at `sizeof(app->seen_bits)` to silence `-Werror=stringop-overflow` in Release builds
- Reduce FC 15 stack usage by decoding write-file-record subrequests incrementally instead of a large stack array (~400 to 104 bytes on Cortex-M0+)
- Share tx/rx buffer in the RTU-only client to reduce `modlet_client_t` size (~45% on Cortex-M0+)
- Bound the `poll_tcp` read loop (`MODLET_CLIENT_TCP_READ_BOUND`, 1040 bytes) so continuous non-matching TCP traffic cannot spin indefinitely and starve the event loop
- Guard POSIX-only headers (`termios.h`, `sys/socket.h`, `netinet/*.h`, etc.) and `modlet_posix_clock()` with `__unix__` for ARM bare-metal cross-compilation
- Reject reopening an already-open POSIX serial port / TCP listener / TCP connection, returning `MODLET_ERR_STATE` instead of leaking the prior file descriptor
- Zero the server scratch buffer before read_bits callbacks to prevent stale data exposure to read_coils/read_discrete_inputs callbacks

## [0.2.0] - 2026-12-16

### Added

- FC `0x17` Read/Write Multiple Registers codecs and server dispatch, with client example,
  fuzzing, and interoperability coverage.
- FC `0x2B`/`0x0E` Read Device Identification using an application-provided object table.
- FC `0x16` Mask Write Register codecs and server support using existing register callbacks.
- FC `0x14` Read File Record and FC `0x15` Write File Record codecs and server callbacks.
- Default-on CMake and public compile-time switches for independent client, server, RTU, and TCP
  selection, with reduced-feature configuration tests.
- Client transaction cancellation and documented timeout, retry, and late-response semantics.
- CMake package exports and release archives with checksums.
- Reproducible codec benchmarks and expanded protocol conformance, fuzzing, and interoperability
  coverage.

### Changed

- Build examples for single-transport configurations.
- Update the example server's reported device revision to `0.2.0`.
- Validate response capacity before invoking server callbacks that may modify application state.
- Define server unit routing, RTU broadcast behavior, malformed-frame recovery, context ownership,
  concurrency, callback reentrancy, and compatibility policy.
- Install the tracked documentation set under `share/doc/modlet/docs` and refresh versioned
  protocol and verification information.

### Fixed

- Process supported FC `0x16` writes addressed to RTU broadcast unit `0` without replying.

## [0.1.0] - 2026-12-14

### Added

- Minimal public header and byte codec with CRC-16
- Bounds-checked cursor
- Read register, read bits, single write, and multiple write PDU codecs
- Exception PDU codec and shared validation
- Server dispatch core
- RTU ADU framing and TCP ADU/stream parser
- Non-blocking client
- POSIX host ports (serial, TCP, clock)
- TCP and serial server and client examples
- pymodbus interoperability runs and fuzzing for framing and PDU codecs
- CMake and Make build skeleton
- Build, fuzz, coverage, and ARM CI jobs
- README, MIT license, portfolio showcase manifest and diagrams, and engineering guides

### Fixed

- Validate server buffers, client responses, and RTU broadcast/overflow handling
