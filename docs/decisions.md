# Engineering & Architectural Decisions

This document records the key architectural and protocol decisions in `modlet`, the alternatives considered, and the trade-offs accepted for `v0.2`.

---

## 1. Zero Dynamic Allocation & Caller-Owned Contexts

- **Decision**: No `malloc`/`free` anywhere in `libmodlet.a` or `libmodlet_posix.a`. All contexts (`modlet_server_t`, `modlet_client_t`, `modlet_tcp_parser_t`, `modlet_posix_serial_t`) and I/O buffers are caller-allocated.
- **Rationale**: Enables deterministic memory footprints and deployment on bare-metal microcontrollers (such as Cortex-M0+ via `arm-none-eabi-gcc`) without a heap or allocator hooks.
- **Trade-off**: `modlet_server_t` embeds a `modlet_server_scratch_t` union (~250 bytes) for callback staging, and `modlet_client_t` embeds fixed `tx` (`260` bytes) and `rx` (`260` bytes) buffers.

## 2. Byte-Wise Serialization Instead of Packed Structs

- **Decision**: All wire encoding/decoding goes through `modlet_be16_get`/`modlet_be16_put` (`src/bytes.h`) and the bounds-checked `modlet_reader_t`/`modlet_writer_t` cursor (`src/cursor.c`). Raw buffer pointers are never cast to structs or multi-byte integer pointers.
- **Rationale**: Eliminates strict-aliasing violations, unaligned-access faults on strict architectures (e.g., ARM Cortex-M0+), and host-endianness bugs, while keeping C99 compliance without compiler-specific `#pragma pack` or `__attribute__((packed))`.
- **Trade-off**: Slightly more verbose codec code, offset by uniform bounds safety verified by UBSan and libFuzzer.

## 3. Non-Owning `modlet_pdu_t` Views

- **Decision**: `modlet_pdu_t` is a `{ const uint8_t *data; size_t len; }` slice pointing into existing buffers rather than copying PDU payloads.
- **Rationale**: Avoids redundant 253-byte copies across PDU, ADU, and client/server layers.
- **Trade-off**: Callers must respect documented view lifetimes (e.g., a parsed TCP PDU view is invalidated by the next `modlet_tcp_parser_feed`, `next`, or `init` call).

## 4. Injected Non-Blocking Transport & Clock Interfaces

- **Decision**: The core client depends only on function pointers (`modlet_transport_t` for `read`/`write` and `modlet_clock_fn` for monotonic milliseconds). POSIX serial and socket drivers live in a separate optional library (`modlet_posix`).
- **Rationale**: Keeps the core testable with deterministic in-memory fakes (`tests/test_client.c`) and portable to RTOSes or bare-metal HALs without `#ifdef` platform clutter in `src/`.
- **Trade-off**: Callers must drive `modlet_client_poll` in a loop or event dispatcher; the core provides no blocking convenience wrappers.

## 5. Pre-Callback Write Buffer Validation in Server

- **Decision**: `src/server.c` checks `cap >= 5u` after verifying request decoding and callback presence, and **before** invoking `write_single_coil`, `write_single_register`, `write_multiple_coils`, or `write_multiple_registers`.
- **Rationale**: If a caller supplies a response buffer smaller than 5 bytes, invoking the write callback first would mutate application coils/registers and then return `MODLET_ERR_BUFFER_TOO_SMALL`, misleading callers into treating a committed write as failed.
- **Trade-off**: Missing-callback (`ILLEGAL_FUNCTION`) and malformed-request exceptions (2 bytes) can still be encoded when `2 <= cap < 5`, while valid writes require `cap >= 5`.

## 6. Strict Client Response Correlation (Unit ID + Function Code)

- **Decision**: Both TCP and RTU clients store `request_function` on `modlet_client_start` and validate incoming responses against both unit ID (TCP `adu.unit` and RTU `adu.unit`) and function code (`actual == expected || actual == (expected | MODLET_EXCEPTION_FLAG)`).
- **Rationale**: Matching only TCP `transaction_id` or only RTU `unit` allows stale, misrouted, or mismatched responses to complete the wrong transaction. Non-matching frames are discarded while the transaction continues waiting until timeout.

## 7. RTU Broadcast Semantics (Unit `0`)

- **Decision**:
  - `modlet_client_poll` completes RTU broadcast transactions (`framing == MODLET_CLIENT_RTU && unit == 0`) immediately upon completing transmission (`MODLET_CLIENT_COMPLETE` with `{NULL, 0}`), rather than waiting for a response and timing out.
  - `examples/server.c` accepts unit `0` for write function codes (`05`, `06`, `0F`, `10`), executes `modlet_server_process`, and suppresses response transmission.
- **Rationale**: Matches the Modbus over Serial Line specification, where slaves process broadcast writes silently and never reply.

## 8. RTU Serial Overflow Recovery via Idle-Gap Drain

- **Decision**: In `src/port_posix.c`, when a serial frame exceeds `MODLET_MAX_RTU_ADU` (256 bytes), `modlet_posix_serial_t` enters an `overflow` state, drains incoming bytes, and waits for the `gap_ms` 3.5-character idle interval before resetting for the next frame.
- **Rationale**: Returning a full 256-byte buffer immediately splits an oversized/malformed burst into multiple chunks (e.g., 256 bytes + remainder), which upper layers could misinterpret as independent RTU frames.
- **Trade-off**: Valid maximum-size 256-byte frames wait for the `gap_ms` idle check (just like shorter frames) to confirm no 257th byte follows.

## 9. FC 17 Callback Reuse and Response Pre-Validation

- **Decision**: FC `17` dispatch requires the existing `read_holding_registers` and `write_multiple_registers` callbacks, invokes the write callback before the read callback, and checks `cap >= 2 + 2 * read_quantity` before invoking either callback.
- **Rationale**: Reusing the existing callbacks keeps the public callback table unchanged, and an application that already serves FC `03` and FC `10` automatically supports FC `17`. The protocol defines the write-then-read ordering; pre-validating the response size avoids applying a write and then failing to answer with `MODLET_ERR_BUFFER_TOO_SMALL`.
- **Trade-off**: The two callbacks are not a single atomic operation. If the read callback fails after the write succeeds, the write remains applied and the server returns an exception. Applications that need atomicity can implement both callbacks over the same application state.

## 10. FC 2B/0E Device Identification as an Application Table

- **Decision**: FC `2B`/`0E` is served from an application-provided `modlet_device_id_t` table of `{id, length, const uint8_t *value}` objects, sorted by object ID, referenced from `modlet_server_callbacks_t.device_id`. The protocol core does not allocate, copy, or own object values, and does not use `server->scratch`.
- **Rationale**: Device identification data is product-specific and often lives in flash or static application storage. A table keeps the core allocation-free, makes the supported object set explicit, and lets the server enforce object ordering, conformity-level and reserved-ID rules, and the `MODLET_MAX_PDU` limit without a per-object callback.
- **Trade-off**: The table and every value must remain valid for the server's lifetime. Applications that generate identification data dynamically must maintain that storage themselves. A missing or malformed table returns exception `01` or `04` rather than synthesizing data.

## 11. FC 16 Mask Write Callback Reuse

- **Decision**: FC `16` requires the existing `read_holding_registers` and `write_single_register`
  callbacks. The server reads one register, computes `(current & and_mask) | (or_mask & ~and_mask)`,
  then writes the result. It checks for a seven-byte response buffer before either callback.
- **Rationale**: Reusing the existing callbacks avoids adding an application callback specifically
  for one register operation and allows applications with FC `03` and FC `06` support to serve FC
  `16`.
- **Trade-off**: The read and write are separate callbacks and are not atomic. A concurrent update
  between them may be overwritten by the masked value.

## 12. Changelog and Versioning

- **Decision**: Use Keep a Changelog with an `Unreleased` section and Semantic Versioning for
  releases. User-facing features are recorded under `Added`; a feature release increments the
  minor version.
- **Rationale**: The project has a `v0.1` tag and is adding post-baseline features. Recording
  unreleased changes as they are made keeps release notes grounded in shipped work.
- **Trade-off**: Version numbers are assigned at release time; the changelog does not claim that
  unreleased changes are already part of a published release.

## 13. Client Timeout, Cancellation, and Retry Semantics

- **Decision**:
  - The configured timeout is a total deadline starting at `modlet_client_start`; it includes sending and response waiting. A zero timeout disables the deadline.
  - Cancellation is local only: `modlet_client_cancel` transitions an active transaction to `MODLET_CLIENT_CANCELLED` without more transport I/O. It cannot retract transmitted bytes or stop server-side processing.
  - No automatic retry is performed. Callers may restart from terminal states but own the ambiguity and duplicate-effect policy.
  - TCP late responses are correlated by transaction ID, unit, and function; callers should not reuse an ID while an old response can arrive. RTU cannot distinguish a late matching response from the current transaction, so the caller owns stale-input draining/quarantine.
- **Rationale**: A timeout or local cancellation cannot determine whether a peer already executed a request, especially a write. RTU has no transaction identifier, and adding retries or transport flushing in the core would make unsafe assumptions about application semantics and port behavior.

## 14. Server Unit Routing and Malformed Frames

- **Decision**: The protocol core decodes RTU/TCP framing and processes PDUs, but does not choose
  which unit address a server accepts. The example TCP server ignores units other than its
  configured unit. The serial example ignores units other than its configured unit and unit-0
  supported write broadcasts. Invalid RTU ADUs are discarded; malformed TCP framing is fatal to
  the example server. Invalid request fields for a recognized function map to Modbus exception
  PDUs, while other server processing errors produce no response.
- **Rationale**: Unit identity is application-specific, and RTU frame boundaries belong to the
  transport. Keeping address routing in the wrapper avoids imposing a server identity or
  resynchronization policy on every library user.
- **Trade-off**: The examples use different recovery policies after malformed framing: serial
  input resumes after discarding the current frame, while TCP framing errors end the connection
  loop because the parser needs reinitialization.

## 15. Role and Transport Feature Selection

- **Decision**: Add independent `MODLET_ENABLE_CLIENT`, `MODLET_ENABLE_SERVER`,
  `MODLET_ENABLE_RTU`, and `MODLET_ENABLE_TCP` switches, all enabled by default to preserve current
  builds. CMake options and public compile definitions use the same names; direct-source
  integrations can set the definitions explicitly and receive the same defaults when omitted.
  Disabled roles and transports are excluded from the library rather than replaced with runtime
  stubs. A client build must enable at least one transport; a server-only PDU build may disable
  both transports.
- **Source boundaries**: The client and server implementations are separate translation units,
  so role selection omits `src/client.c` or `src/server.c` as appropriate. RTU framing is isolated
  in `src/rtu.c` and depends on `src/crc16.c`; TCP framing and its stream parser are isolated in
  `src/tcp.c`. `src/client.c` guards each framing path with its corresponding feature option.
  PDU codecs remain shared because they are independently public and the server dispatcher in
  `src/server.c` calls them.
- **Port boundary**: `src/port_posix.c` combines serial and socket adapters, with adapter-specific
  includes and implementations guarded by the selected transport options. CMake includes the
  POSIX library only when a supported role/transport combination is enabled. The configuration
  matrix verifies the reduced builds.
- **Rationale**: The four defaults preserve source and build behavior for existing consumers while
  allowing applications to remove unused roles and framing protocols independently. Compile-time
  source exclusion avoids retaining inactive implementations and unresolved references.
- **Trade-off**: Public declarations and implementation must share one configuration. CMake must
  propagate its selected values to consumers, and direct-source users must compile the library and
  its callers with matching definitions. The public header defaults omitted definitions to enabled,
  and CMake configuration-matrix tests verify role-only, transport-only, and PDU-only builds.

## 16. Optional Function-Code Selection

- **Decision**: Keep FC `07` (Read Exception Status), `08` (Diagnostics), `0B` (Get Comm Event
  Counter), `0C` (Get Comm Event Log), `11` (Report Server ID), and `18` (Read FIFO Queue)
  unsupported; no implementation is planned in the current scope.
- **Rationale**: The repository specifies no target device or application use case for these
  functions. The current pymodbus suite verifies supported function codes, so it does not establish
  a requirement for these optional functions. Each has distinct protocol semantics; generic
  implementation would expand the API and test surface without a demonstrated consumer need.
- **Trade-off**: Applications requiring these functions need another library or application-specific
  implementation. Reconsideration requires a new, explicit scope decision.
