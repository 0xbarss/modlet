# Public API

The public C99 API is declared in
[`include/modlet/modlet.h`](https://github.com/0xbarss/modlet/blob/main/include/modlet/modlet.h),
which includes [`include/modlet/types.h`](https://github.com/0xbarss/modlet/blob/main/include/modlet/types.h).
This guide explains how to select features, use the API groups, and manage caller-owned memory.
The header is authoritative for function signatures, constants, and conditional declarations.

## Linking

With CMake, install modlet and link the exported target:

```cmake
find_package(modlet CONFIG REQUIRED)
target_link_libraries(my_app PRIVATE modlet::modlet)
```

`modlet::modlet` provides the public include directory and compile definitions for the selected
features. The optional `modlet::modlet_posix` target is installed when at least one role and one
transport are enabled. It links to `modlet::modlet` and supplies POSIX serial, IPv4 TCP, and
monotonic-clock adapters. Consumers that use only the portable core do not need the POSIX target.

The package installs `modlet/modlet.h`, `modlet/types.h`, the CMake package files, and the documentation
under the configured install prefix. See [releasing](../releases.md) for release archive contents.

## Feature selection

The CMake options `MODLET_ENABLE_CLIENT`, `MODLET_ENABLE_SERVER`, `MODLET_ENABLE_RTU`, and
`MODLET_ENABLE_TCP` default to `ON`. The selected values are exported as public compile
definitions, so declarations in `modlet/modlet.h` match the installed libraries. A client
requires RTU or TCP; a server-only PDU build may disable both transports.

For direct-source builds, define the same `MODLET_ENABLE_*` macros consistently when compiling
the library and its callers. If omitted, the public header enables each feature by default.

## API groups

| Group | Declarations | Purpose |
|---|---|---|
| PDU codecs | `modlet_*_encode`, `modlet_*_decode` | Encode and decode supported request, normal-response, and exception PDUs. |
| Server | `modlet_server_init`, `modlet_server_process` | Dispatch one request PDU to application callbacks and encode its response. |
| RTU | `modlet_rtu_adu_encode`, `modlet_rtu_adu_decode`, `modlet_crc16` | Add or validate the unit address and CRC-16/MODBUS. |
| TCP | `modlet_tcp_adu_*`, `modlet_tcp_parser_*` | Add or validate an MBAP header and incrementally parse TCP stream bytes. |
| Client | `modlet_client_init`, `modlet_client_start`, `modlet_client_poll`, `modlet_client_response`, `modlet_client_cancel` | Drive one non-blocking request transaction over an injected transport. |
| POSIX ports | `modlet_posix_*` | Optional host clock, non-blocking serial, and TCP socket adapters. |

PDU codecs support function codes `01`, `02`, `03`, `04`, `05`, `06`, `0F`, `10`, `14`, `15`,
`16`, `17`, and `2B/0E`. Quantity limits, wire formats, and exception behavior are listed in the
[protocol guide](protocol.md).

## Buffers and ownership

- The caller allocates all contexts, input/output buffers, decoded arrays, callback state, and
  device-identification data. The core library does not allocate or retain caller buffers except
  where a context explicitly stores a borrowed callback or transport configuration.
- `modlet_pdu_t`, decoded ADUs, and decoded TCP parser results contain non-owning views. Keep
  their backing bytes valid for the documented view lifetime in the public header.
- Encode functions write to the provided buffer and capacity, and report the encoded length
  through `len`. Decode functions that accept an output array also accept its capacity.
- `modlet_server_init` shallow-copies callbacks. The callback context, device-identification
  table, objects, and object values must outlive the server's use of them.
- `modlet_client_init` copies its configuration. Transport and clock contexts remain borrowed
  and must outlive the client.
- Contexts are not internally synchronized. Do not concurrently use or re-enter the same server,
  client, TCP parser, or POSIX port context.

## Error handling

`modlet_err_t` uses `MODLET_OK` (`0`) for success and negative values for library errors.
`modlet_client_poll` additionally returns `MODLET_ERR_EXCEPTION` when the peer sends a Modbus
exception response; retrieve that response with `modlet_client_response` while the client is in
the `COMPLETE` state. Client transport, framing, state, and timeout errors are returned directly.

`modlet_server_process` returns `MODLET_OK` when it has encoded either a normal response or a
Modbus exception response. A negative result means no response was produced; check the status,
especially `MODLET_ERR_BUFFER_TOO_SMALL`, before interpreting the output buffer.

## Non-blocking client flow

1. Initialize a `modlet_client_t` with a transport, monotonic millisecond clock, framing mode,
   unit, and timeout.
2. Encode a request PDU into caller-owned storage and pass its view to
   `modlet_client_start`.
3. Call `modlet_client_poll` from the application's event loop. It performs available transport
   work without blocking; call again while the client remains `SENDING` or `WAITING`.
4. On `MODLET_CLIENT_COMPLETE`, call `modlet_client_response`. The returned bytes remain valid
   until the next `start` or `init`. A received exception is also a completed response.
5. On `MODLET_CLIENT_FAILED`, handle the returned error. `modlet_client_cancel` ends an active
   transaction locally; it cannot undo bytes already transmitted or peer-side work. After a TCP
   framing error (`MODLET_ERR_PROTOCOL_ID` or `MODLET_ERR_MALFORMED`) the client parser is reset
   automatically, but the stream is desynchronized and the connection must be reconnected before
   starting another transaction.

A timeout covers both sending and response waiting. A zero timeout disables it. The library does
not retry requests automatically; after a timeout or cancellation, a write may already have been
applied. RTU has no transaction identifier, so applications must also manage stale responses
before starting a later transaction.

## Server callbacks

Initialize a `modlet_server_t` with a `modlet_server_callbacks_t` table. Supply only callbacks for
operations the application supports. A missing callback produces Modbus exception `01`.
Callbacks return `MODLET_OK` on success; `MODLET_ERR_ADDRESS` maps to exception `02`,
`MODLET_ERR_VALUE` maps to exception `03`, and other callback errors map to exception `04`.

The server validates response-buffer capacity before invoking callbacks that may modify
application state. FC `16` uses holding-register read and single-register write callbacks; the
read-mask-write sequence is not atomic. FC `17` uses multiple-register write and holding-register
read callbacks, in protocol-defined write-then-read order; that pair is not atomic either.
FC `14` invokes `read_file_record` once per subrequest after validating the combined response size
and output capacity. FC `15` invokes `write_file_record` once per subrequest and echoes the full
request, including data, in its response. The callbacks are not an atomic batch: if a later
subrequest fails, earlier writes may already have succeeded.

The core processes PDUs and does not route unit addresses. Applications using RTU or TCP framing
must decode ADUs, apply their own unit-address policy, call `modlet_server_process` with the PDU,
and frame the response. RTU broadcast response suppression is also the wrapper's responsibility.

## RTU Broadcast

Modbus RTU broadcast (unit address `0`) supports write function codes only: FC `05`, `06`, `0F`,
`10`, `15`, `16`, and `17`. A broadcast request cannot produce a response, so read function codes
(FC `01`, `02`, `03`, `04`, `14`, `2B/0E`) are rejected by `modlet_client_start` with
`MODLET_ERR_INVALID_ARGUMENT`. Write function codes are accepted and complete locally after the
request is sent, with an empty response (`{NULL, 0}`).

## POSIX adapters

The optional `modlet_posix` library is host-only. Port contexts are caller-owned and must be
zero-initialized before first use. TCP listen/accept/connect perform blocking setup; the resulting
socket transport is non-blocking. The serial adapter configures raw 8N1 mode and uses the
configured baud rate to determine the RTU idle gap. See the
[examples](https://github.com/0xbarss/modlet/tree/main/examples) for complete client and server
integrations.
