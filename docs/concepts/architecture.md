# Architecture & Design

`modlet` is a portable, allocation-free Modbus RTU/TCP library written in strict C99 (`-std=c99 -Wall -Wextra -Wpedantic -Werror`). The core library has no dynamic memory allocation (`malloc`), no process-global mutable state, and no direct I/O; protocol framing, transport adapters, and POSIX host ports sit at the edges.

---

## 1. Layered Architecture

Dependencies point strictly inward. Lower layers have no knowledge of higher layers or host I/O.

```text
+-----------------------------------------------------------------------+
|                       Application / Examples                          |
|            (examples/server.c, examples/client.c, user code)          |
+-------------------+-----------------------------------+---------------+
                    |                                   |
        Callbacks   |                                   | Requests / Poll
                    v                                   v
+-----------------------------------+   +-------------------------------+
|          modlet_server_t          |   |        modlet_client_t        |
|           (src/server.c)          |   |         (src/client.c)        |
+-------------------+---------------+   +---------------+---------------+
                    |                                   |
                    +-----------------+-----------------+
                                      |
                                      v
+-----------------------------------------------------------------------+
|                              PDU Codecs                               |
|  pdu_read_bits.c | pdu_read_registers.c | pdu_write_single.c          |
|  pdu_write_multiple.c | pdu_mask_write_register.c | pdu_read_write_registers.c |
|  pdu_read_file_record.c | pdu_write_file_record.c | pdu_device_id.c           |
|  pdu_exception.c | validate.c                                        |
+-------------------------------------+---------------------------------+
                                      |
                                      v
+-----------------------------------------------------------------------+
|                       ADU Framing & Stream Parser                     |
|         src/rtu.c (CRC-16)          |     src/tcp.c (MBAP + parser)   |
+-------------------------------------+---------------------------------+
                                      |
                                      v
+-----------------------------------------------------------------------+
|                       Byte Codecs & Safe Cursor                       |
|            src/bytes.h | src/cursor.c | src/crc16.c                   |
+-----------------------------------------------------------------------+

Optional Edge Layer (libmodlet_posix.a):
+-----------------------------------------------------------------------+
|               POSIX Host Ports (src/port_posix.c)                     |
|    modlet_posix_serial_t | modlet_posix_socket_t | modlet_posix_clock |
+-----------------------------------------------------------------------+
```

### Layer Responsibilities

1. **Byte Codecs & CRC (`src/bytes.h`, `src/crc16.c`)**
   - Big-endian 16-bit loads/stores (`modlet_be16_get`, `modlet_be16_put`) operate byte-by-byte with no unaligned pointer casts or host-endian assumptions.
   - `modlet_crc16` computes CRC-16/MODBUS (`0xA001` reflected polynomial, `0xFFFF` initial value, no final XOR).
2. **Safe Cursor (`src/cursor.h`, `src/cursor.c`)**
   - `modlet_reader_t` and `modlet_writer_t` carry position, capacity, and a sticky `modlet_err_t` status (`MODLET_ERR_TRUNCATED` on read underrun, `MODLET_ERR_BUFFER_TOO_SMALL` on write overflow).
   - Once an error occurs, subsequent cursor reads/writes become no-ops and preserve the first error.
3. **PDU Codecs (`src/pdu_*.c`, `src/validate.c`)**
   - Pure encode/decode functions for FC `01`, `02`, `03`, `04`, `05`, `06`, `0F`, `10`, `14`, `15`, `16`, `17`, `2B`/`0E`, and exception PDUs.
   - Enforces function-specific quantity limits and address ranges, including file-record numbers `0..9999` and aggregate PDU-size limits.
   - Validates FC `2B`/`0E` MEI type, read code, object-ID ranges (`modlet_device_id_object_allowed`), object lengths, count, and the `MODLET_MAX_PDU` response limit.
4. **ADU Framing (`src/rtu.c`, `src/tcp.c`)**
   - Wraps/unwraps PDUs with RTU (1-byte unit + 2-byte little-endian CRC) or TCP (6-byte MBAP header + 1-byte unit).
   - `modlet_tcp_parser_t` provides incremental, zero-allocation stream parsing for fragmented or coalesced TCP reads.
5. **Server & Client (`src/server.c`, `src/client.c`)**
   - `modlet_server_t`: Stateless request dispatcher with a fixed-size `modlet_server_scratch_t` union for callback register/bit staging.
   - `modlet_client_t`: Non-blocking transaction state machine driven by injected `modlet_transport_t` and `modlet_clock_fn`.
6. **POSIX Ports (`src/port_posix.c`, built as `modlet_posix`)**
   - Optional host implementations for non-blocking termios serial (`modlet_posix_serial_t`), IPv4 TCP sockets (`modlet_posix_socket_t`), and `CLOCK_MONOTONIC` (`modlet_posix_clock`).

---

## 2. Memory, Ownership, and Concurrency Model

### Caller-Owned Contexts & Zero Allocation
- All state lives in caller-allocated structs (`modlet_server_t`, `modlet_client_t`, `modlet_tcp_parser_t`, `modlet_posix_serial_t`, `modlet_posix_socket_t`).
- The core library (`libmodlet.a`) never calls `malloc`, `free`, or `stdio`/`unistd` functions, enabling bare-metal embedded targets (verified via `arm-none-eabi-gcc` Cortex-M0+ CI builds).

### Non-Owning PDU Views (`modlet_pdu_t`)
- `modlet_pdu_t` holds `{ const uint8_t *data; size_t len; }` and never owns the underlying bytes.
- Decoded RTU/TCP ADU views point directly into the caller's frame buffer or `modlet_tcp_parser_t.buffer` and remain valid only until that buffer is mutated, compacted, or reinitialized.
- `modlet_client_response` exposes a view into the client's internal `rx` storage, valid until the next `modlet_client_start` or `modlet_client_init`.
- FC `2B`/`0E` device identification values remain application-owned: the server callbacks table stores only a `const modlet_device_id_t *`, and responses copy bytes directly into the caller's output buffer without allocation or retention.

### Threading & Reentrancy
- There are no internal mutexes and no global mutable state.
- Separate `modlet_server_t`, `modlet_client_t`, `modlet_tcp_parser_t`, or POSIX port contexts can be used concurrently without library-level contention.
- A context and its operations (including state queries) must be confined to one thread at a time. Server callbacks must not re-enter their server; client transport and clock callbacks must not re-enter their client; parser operations must not re-enter the same parser.
- The library does not synchronize application state. Concurrent instances must not access shared mutable callback, transport, clock, or data-table state unless the application synchronizes it.
- Initialization copies configuration structs, not the storage referenced by their pointers. Server callback contexts and device-identification tables, and client transport/clock contexts, remain caller-owned and must outlive their use by the context.

---

## 3. Client Transaction State Machine

`modlet_client_t` drives one transaction at a time using non-blocking `modlet_client_poll` calls:

```text
IDLE --start()--> SENDING --transmit complete--> WAITING --response--> COMPLETE
                     |                              |
                     +--timeout/error--> FAILED     +--timeout/error--> FAILED
                     +--cancel()-------> CANCELLED  +--cancel()-------> CANCELLED
                     +--RTU broadcast--> COMPLETE

COMPLETE, FAILED, CANCELLED --start()--> SENDING
```

### Key State Machine Invariants

- **Deadline tracking**: `started_ms` is captured in `modlet_client_start`, so the deadline covers both sending and waiting. If `timeout_ms != 0`, `modlet_client_poll` checks `(uint32_t)(now - started_ms) >= timeout_ms` using unsigned wraparound-safe arithmetic; zero disables the deadline.
- **Cancellation**: `modlet_client_cancel` is accepted only in `SENDING` or `WAITING`, performs no transport I/O, and transitions to `CANCELLED`. It does not retract a partial or complete request or cancel server-side work.
- **Restart and retry**: `start` is accepted from `IDLE`, `COMPLETE`, `FAILED`, or `CANCELLED`. The client never retries automatically. A timeout or cancellation after transmission begins leaves the outcome of a write unknown; retry policy belongs to the caller.
- **Late responses**: TCP transaction IDs distinguish old responses only when the caller uses a different ID; avoid reusing an ID while a response from its earlier request may still arrive. RTU has no transaction ID, so a late response with the same unit and function code can complete a later transaction. The caller must drain or quarantine stale input before restarting an RTU transaction when that ambiguity matters.
- **RTU broadcast (`framing == MODLET_CLIENT_RTU && unit == 0`)**: After all bytes of `tx` are written, the client transitions directly from `MODLET_CLIENT_SENDING` to `MODLET_CLIENT_COMPLETE` with an empty response (`{NULL, 0}`) instead of entering `MODLET_CLIENT_WAITING`.
- **Response correlation**:
  - **TCP**: Discards frames whose `transaction_id`, `unit`, or function code (normal or `expected | 0x80`) do not match the outstanding request.
  - **RTU**: Discards frames whose `unit` or function code (normal or `expected | 0x80`) do not match the outstanding request.

---

## 4. Server Request Processing & Safety Invariants

`modlet_server_process` executes a deterministic pipeline:

1. **Pre-dispatch checks**: Rejects null pointers, empty PDUs (`MODLET_ERR_TRUNCATED`), oversized PDUs (`> MODLET_MAX_PDU`, `MODLET_ERR_MALFORMED`), or requests with `MODLET_EXCEPTION_FLAG` already set.
2. **PDU decoding**: Validates length, function code, quantity bounds, and 16-bit address range. Mapping errors produce Modbus exception PDUs (`01`, `02`, or `03`) via `respond_request_error`.
3. **Callback lookup**: If the corresponding callback pointer in `modlet_server_callbacks_t` is `NULL`, responds with `MODLET_EXC_ILLEGAL_FUNCTION` (`01`).
4. **Response buffer pre-validation**: Checks the complete response size before invoking callbacks: FC `01`/`02` and `03`/`04` use the requested quantity, write callbacks (`05`, `06`, `0F`, `10`) require `cap >= 5u`, FC `14` uses `2 + sum(2 + 2 * record_length)`, FC `15` echoes the request length, FC `16` requires `cap >= 7u`, and FC `17` requires `cap >= 2 + 2 * read_quantity`. An FC `14` aggregate larger than `MODLET_MAX_PDU` is rejected with exception `03`. A short buffer therefore cannot trigger a callback before response encoding fails with `MODLET_ERR_BUFFER_TOO_SMALL`.
5. **Callback execution & response encoding**: Invokes callbacks using `server->scratch` (for reads/multiple writes), maps callback errors (`MODLET_ERR_ADDRESS` -> `02`, `MODLET_ERR_VALUE` -> `03`, other -> `04`), or encodes the normal response PDU. FC `14` and `15` callbacks run once per file-record subrequest. FC `15` writes are not atomic across subrequests; a later callback failure can follow earlier successful writes. FC `16` reads one holding register, applies its masks, then writes the result through `write_single_register`; the pair is not atomic. FC `17` requires both `read_holding_registers` and `write_multiple_registers` and calls the write callback before the read callback. FC `2B`/`0E` reads directly from the application-owned `modlet_device_id_t` table (no scratch storage), emits objects from the requested ID onward, and sets `more_follows` / `next_object_id` when the response reaches `MODLET_MAX_PDU` or the caller's capacity.

Unit-address routing and ADU framing remain wrapper responsibilities. The example TCP server
processes only its configured unit; the serial example processes its configured unit and supported
unit-0 write broadcasts. Both ignore other unit addresses. The serial example discards malformed
RTU frames and continues, while malformed TCP framing is fatal to the example server because the
stream parser requires reinitialization after a framing error. PDU validation failures that map to
Modbus exceptions produce exception PDUs; other `modlet_server_process` errors produce no response
in the examples.
