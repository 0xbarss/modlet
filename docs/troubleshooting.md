# Troubleshooting & FAQ

## 1. "CMake cannot fetch Unity"

- **Cause**: The default test build fetches Unity 2.7.0 over the network.
- **Fix**: Use `-DBUILD_TESTING=OFF` for an offline library build, or ensure network access is available for the first test build.

## 2. The serial demo times out

- **Cause**: Both `socat` paths are not used by different processes, both are not raw, or both ends do not use the same baud rate. Only one process should open each pty.
- **Fix**: Run `socat -d -d pty,raw,echo=0 pty,raw,echo=0`, then start the server on one printed path and the client on the other. Verify both PTYs use `115200` baud.

## 3. The TCP demo cannot connect

- **Cause**: The server is not running first, or port 15020 is not free. The example listens only on the host passed on the command line.
- **Fix**: Start `./build/modlet_example_server tcp 127.0.0.1 15020` first, then run `./build/modlet_example_client tcp 127.0.0.1 15020`. Confirm no other process is using port 15020.

## 4. The server ignores a request

- **Cause**: The examples use unit 1. Frames addressed to another unit are ignored before dispatch, and malformed RTU frames are dropped.
- **Fix**: Address frames to unit 1 when testing with the examples. Verify the RTU frame is well-formed (valid unit address, correct CRC).

## 5. Link errors on Cortex-M

- **Cause**: Unused code is not removed because the application is not linked with `--gc-sections`.
- **Fix**: Link your application with `-Wl,--gc-sections` to take advantage of `-ffunction-sections -fdata-sections`. Alternatively, disable unused features (file records, device ID, client, server, RTU, TCP) to shrink the footprint.

## 6. Example port argument rejected

- **Cause**: Example CLI port arguments are validated via `parse_port()`: values `0`, negative, `> 65535`, non-numeric, and trailing-garbage input are rejected with a clear error.
- **Fix**: Pass a valid TCP port in the range `1..65535` (e.g. `15020`).

## 7. "modlet_client_poll returns MODLET_ERR_STATE"

- **Cause**: `modlet_client_poll` was called when no transaction is active (not in `SENDING` or `WAITING` state).
- **Fix**: Call `modlet_client_start` before `modlet_client_poll`, and check `modlet_client_state` between calls.

## 8. TCP framing error requires reconnection

- **Cause**: After a TCP framing error (`MODLET_ERR_PROTOCOL_ID` or `MODLET_ERR_MALFORMED`), the parser is reset and the connection must be reconnected before starting another transaction.
- **Fix**: Close and reopen the TCP socket, then re-initialize the client and start a new transaction.

## FAQ

### Where is the public API reference?

See [Public API](reference/api.md) for CMake package use, feature selection, ownership, errors, client flow, and server callbacks.

### What function codes does modlet support?

FC `01`, `02`, `03`, `04`, `05`, `06`, `0F`, `10`, `14`, `15`, `16`, `17`, and `2B`/`0E`. See [Modbus Wire Protocol](reference/protocol.md) for the full specification.

### Is modlet safe for multi-threaded use?

A context must not be used by two threads at the same time or re-entered from one of its callbacks. Separate contexts can run concurrently, but the library does not synchronize application-owned callback, transport, clock, or data-table state shared between them.

### Can I build modlet without the POSIX port library?

Yes. The core `libmodlet.a` has no direct I/O and no POSIX dependencies. Disable the transports you don't need (`MODLET_ENABLE_RTU=OFF`, `MODLET_ENABLE_TCP=OFF`) to build a PDU-only core. See [Public API](reference/api.md) for feature selection.

---

## Related Documents

- [Quick Start](getting-started/quickstart.md) — build and run modlet in 3 steps
- [Architecture & Design](concepts/architecture.md) — layered core/edge architecture and state machines
- [Public API](reference/api.md) — full API reference and feature selection
- [Modbus Wire Protocol](reference/protocol.md) — framing, PDU formats, exception and broadcast rules
