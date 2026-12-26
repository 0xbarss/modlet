# Modbus Wire Protocol Specification

This document specifies the exact wire layouts, PDU formats, framing rules, validation limits, and error/exception mappings implemented by `modlet` (`v0.2`).

---

## 1. Protocol Limits & Constants

| Constant | Value | Meaning |
| :--- | :---: | :--- |
| `MODLET_MAX_PDU` | `253` | Maximum PDU size in bytes (1-byte function + up to 252-byte data). |
| `MODLET_MAX_RTU_ADU` | `256` | Maximum RTU ADU size (`1` unit + `253` PDU + `2` CRC). |
| `MODLET_MAX_TCP_ADU` | `260` | Maximum TCP ADU size (`6` MBAP + `1` unit + `253` PDU). |
| `MODLET_MAX_RTU_UNIT` | `247` | Maximum individual RTU unit address (`1..247`; `0` = broadcast; `248..255` reserved). |
| `MODLET_MAX_READ_COILS` | `2000` | Maximum coils/discrete inputs per FC `01` / `02` request. |
| `MODLET_MAX_READ_REGISTERS` | `125` | Maximum registers per FC `03` / `04` request. |
| `MODLET_MAX_WRITE_COILS` | `1968` | Maximum coils per FC `0F` request. |
| `MODLET_MAX_WRITE_REGISTERS` | `123` | Maximum registers per FC `10` request. |
| `MODLET_MAX_FILE_RECORD_NUMBER` | `9999` | Highest file-record number. |
| `MODLET_MAX_FC14_RECORDS` | `125` | Maximum registers in one FC `14` subrequest. |
| `MODLET_MAX_FC15_RECORDS` | `120` | Maximum registers in one FC `15` subrequest. |
| `MODLET_FC_MASK_WRITE_REGISTER` | `0x16` | Mask Write Register function code. |
| `MODLET_MAX_FC17_WRITE_REGISTERS` | `121` | Maximum registers per FC `17` write quantity. |
| `MODLET_MAX_DEVICE_ID_OBJECT_LENGTH` | `244` | Maximum value length for one FC `2B`/`0E` device identification object. |
| `MODLET_COIL_OFF` / `MODLET_COIL_ON` | `0x0000` / `0xFF00` | Valid coil values for FC `05`. |
| `MODLET_EXCEPTION_FLAG` | `0x80` | Bitmask ORed onto the function code in exception responses. |

The supported function codes are `01`, `02`, `03`, `04`, `05`, `06`, `0F`, `10`, `14`, `15`,
`16`, `17`, and `2B`/`0E`.

All multi-byte integers in PDUs and MBAP headers are **big-endian** (network byte order). The RTU CRC-16 is **little-endian** (low byte first on the wire).

---

## 2. ADU Framing

### 2.1 Modbus RTU (`src/rtu.c`)

```text
 0                   1..N                 N+1       N+2
+-------------------+--------------------+---------+---------+
|   Unit Address    |        PDU         | CRC Low | CRC High|
|     (1 byte)      |   (1..253 bytes)   | (1 byte)| (1 byte)|
+-------------------+--------------------+---------+---------+
|<---------------------- CRC-16/MODBUS --------------------->|
```

- **Valid frame length**: `4` to `256` bytes (`< 4` -> `MODLET_ERR_TRUNCATED`, `> 256` -> `MODLET_ERR_MALFORMED`).
- **CRC-16/MODBUS**: Polynomial `0xA001` (reflected), seed `0xFFFF`, no final XOR, computed over `[Unit Address | PDU]`. Mismatch returns `MODLET_ERR_CRC`.
- **Unit address rules**:
  - `modlet_rtu_adu_encode` accepts `0..247` (`> 247` returns `MODLET_ERR_INVALID_ARGUMENT`).
  - `modlet_rtu_adu_decode` does not filter by unit address; unit filtering (`0` broadcast vs `DEMO_UNIT` / server identity) belongs to the transport/server wrapper.
- **Serial line frame boundaries (`src/port_posix.c`)**:
  - Inter-frame silence gap `gap_ms = ceil(38500 / baud)`, clamped to a minimum of `2 ms`.
  - Frames exceeding `256` bytes trigger overflow mode: incoming bytes are drained and discarded until `gap_ms` of line idle time elapses, preventing oversized traffic from being split into spurious RTU frames.

### 2.2 Modbus TCP / MBAP (`src/tcp.c`)

```text
 0       1 2       3 4       5 6       7..N
+---------+---------+---------+-------+--------------------+
| Trans ID| Proto ID| Length  | Unit  |        PDU         |
| (2 B BE)| (2 B BE)| (2 B BE)| (1 B) |   (1..253 bytes)   |
+---------+---------+---------+-------+--------------------+
|<------- 6-byte MBAP Header ------->|<- Length (2..254) ->|
```

- **Protocol ID**: Must be `0x0000` (non-zero returns `MODLET_ERR_PROTOCOL_ID`).
- **Length**: Counts `Unit (1) + PDU (1..253)`, so valid values are `2..254` (outside range returns `MODLET_ERR_MALFORMED`).
- **Total ADU length**: `6 + Length`, ranging from `8` to `260` bytes.
- **Stream Parser (`modlet_tcp_parser_t`)**: Buffers up to `MODLET_MAX_TCP_ADU` (`260`) bytes, compacts on demand during `modlet_tcp_parser_feed`, and extracts complete frames one at a time via `modlet_tcp_parser_next` (returning `MODLET_ERR_TRUNCATED` until `6 + Length` bytes are buffered).

### 2.3 Server Unit Routing and Malformed Input

- **Unit filtering belongs to the server wrapper**, not `modlet_rtu_adu_decode`,
  `modlet_tcp_adu_decode`, or `modlet_server_process`, which processes PDUs only.
- **Example TCP server** processes only `DEMO_UNIT`; frames for other unit identifiers are ignored
  without a response.
- **Example serial server** processes `DEMO_UNIT`, and processes unit `0` only for supported
  broadcast writes (`05`, `06`, `0F`, `10`, `16`). Other unit addresses, including reserved RTU
  addresses `248..255`, and non-write broadcasts are ignored without a response.
- A malformed RTU ADU (invalid length or CRC) is discarded and the example continues reading.
  Malformed TCP MBAP framing causes the example server to stop rather than resynchronize the
  stream; the TCP parser must be reinitialized after a framing error.
- A valid ADU with a recognized function but invalid request fields receives the mapped Modbus
  exception response (usually `03`; see the table below). `modlet_server_process` errors that do
  not produce an exception PDU are ignored by both examples, so no response is sent.

## 3. Supported PDU Formats

### FC `01` (Read Coils) & FC `02` (Read Discrete Inputs)

- **Request (5 bytes)**: `[fc (1)] [start (2)] [quantity (2)]` (`quantity` in `1..2000`).
- **Response (`2 + byte_count` bytes)**: `[fc (1)] [byte_count (1)] [packed_bits (byte_count)]`
  - `byte_count = (quantity + 7) / 8`.
  - LSB-first packing: coil `start + i` maps to bit `(i % 8)` of byte `i / 8`. Unused trailing bits in the final byte are cleared to `0` on encode and masked on decode.
  - The server checks capacity for the full response before invoking the read callback.

### FC `03` (Read Holding Registers) & FC `04` (Read Input Registers)

- **Request (5 bytes)**: `[fc (1)] [start (2)] [quantity (2)]` (`quantity` in `1..125`).
- **Response (`2 + 2 * quantity` bytes)**: `[fc (1)] [byte_count (1)] [reg_0 (2)] ... [reg_{q-1} (2)]`
  - `byte_count = 2 * quantity`.
  - The server checks capacity for the full response before invoking the read callback.

### FC `05` (Write Single Coil) & FC `06` (Write Single Register)

- **Request (5 bytes)**: `[fc (1)] [address (2)] [value (2)]`
  - For FC `05`, `value` must be `0x0000` or `0xFF00` (otherwise `MODLET_ERR_VALUE`).
  - For FC `06`, any `uint16_t` value is valid.
- **Response (5 bytes)**: Exact echo of the 5-byte request.

### FC `0F` (Write Multiple Coils)

- **Request (`6 + byte_count` bytes)**: `[0x0F (1)] [start (2)] [quantity (2)] [byte_count (1)] [packed_bits (byte_count)]`
  - `quantity` in `1..1968`, `byte_count == (quantity + 7) / 8`.
- **Response (5 bytes)**: `[0x0F (1)] [start (2)] [quantity (2)]`.

### FC `10` (Write Multiple Registers)

- **Request (`6 + 2 * quantity` bytes)**: `[0x10 (1)] [start (2)] [quantity (2)] [byte_count (1)] [reg_0 (2)] ...`
  - `quantity` in `1..123`, `byte_count == 2 * quantity`.
- **Response (5 bytes)**: `[0x10 (1)] [start (2)] [quantity (2)]`.

### FC `14` (Read File Record)

- **Request (`2 + 7 * subrequest_count` bytes)**:
  `[0x14 (1)] [byte_count (1)] [subrequest ...]`
  - Each subrequest is `[reference_type = 0x06 (1)] [file_number (2)] [record_number (2)] [record_length (2)]`.
  - `byte_count` is a non-zero multiple of `7`, at most `245`; a request may contain `1..35` subrequests.
  - `record_number` is `0..9999`; `record_length` is `1..125` registers. File numbers use the full `uint16_t` range.
- **Response (`2 + byte_count` bytes)**:
  `[0x14 (1)] [byte_count (1)] [subresponse ...]`
  - Each subresponse is `[length (1)] [reference_type = 0x06 (1)] [registers (2 * quantity)]`.
  - `length` counts the reference-type byte and register data, so it is `1 + 2 * quantity`.
  - The response contains one subresponse per request subrequest. The combined response must fit
    in `MODLET_MAX_PDU` (`253` bytes); the server rejects an oversized aggregate with exception `03`
    before invoking callbacks.
- **Server callback**: `read_file_record` is called once per subrequest with its file number,
  starting record, and length. It fills the provided register buffer. The server validates the
  complete response size and output capacity before the first callback.

### FC `15` (Write File Record)

- **Request (`2 + byte_count` bytes)**:
  `[0x15 (1)] [byte_count (1)] [subrequest ...]`
  - Each subrequest is `[reference_type = 0x06 (1)] [file_number (2)] [record_number (2)] [record_length (2)] [registers (2 * quantity)]`.
  - `byte_count` is the sum of all subrequest headers and register data and must not exceed `251`.
  - A request may contain `1..27` subrequests. `record_number` is `0..9999`; `record_length` is
    `1..120` registers.
- **Response**: Echoes the complete request, including the byte count, subrequest fields, and
  register data.
- **Server callback**: `write_file_record` is called once per subrequest. The complete request is
  validated and the response capacity is checked before writes begin. The callbacks are not an
  atomic batch: if a later callback fails, earlier subrequests may already have been applied.

### FC `16` (Mask Write Register)

- **Request and response (7 bytes)**: `[0x16 (1)] [address (2)] [and_mask (2)] [or_mask (2)]`.
  The response echoes the request fields.
- **Operation**: `new_value = (current_value & and_mask) | (or_mask & ~and_mask)`.
- **Server callbacks**: The server requires `read_holding_registers` and
  `write_single_register`. It reads one register, applies the mask, then writes the result. The
  response capacity is checked before either callback; the two callbacks are not atomic.

### FC `17` (Read/Write Multiple Registers)

- **Request (`10 + 2 * write_quantity` bytes)**:
  `[0x17 (1)] [read_start (2)] [read_quantity (2)] [write_start (2)] [write_quantity (2)] [byte_count (1)] [write_reg_0 (2)] ...`
  - `read_quantity` in `1..125`; `write_quantity` in `1..121`; `byte_count == 2 * write_quantity`.
  - Both address ranges must stay inside the 16-bit space.
- **Response (`2 + 2 * read_quantity` bytes)**:
  `[0x17 (1)] [byte_count (1)] [read_reg_0 (2)] ...`
  - `byte_count == 2 * read_quantity`.
- **Server ordering**: The write callback runs before the read callback. The response size is checked before either callback runs, so a short response buffer cannot apply a write and then fail to answer.

### FC `2B`/`0E` (Read Device Identification)

- **Request (4 bytes)**: `[0x2B (1)] [MEI = 0x0E (1)] [read_code (1)] [object_id (1)]`
  - `read_code`: `0x01` basic, `0x02` regular, `0x03` extended, or `0x04` specific.
  - For codes `0x01` to `0x03`, `object_id` is the first object to return. For code `0x04`, it is the only object to return.
  - Basic covers object IDs `0x00..0x02`, regular covers `0x00..0x06`, and extended or specific access covers `0x00..0x06` plus the private range `0x80..0xFF`. IDs `0x07..0x7F` are reserved and produce exception `02`.
- **Response (`7 + sum(2 + length)` bytes)**:
  `[0x2B (1)] [MEI = 0x0E (1)] [read_code (1)] [conformity (1)] [more_follows (1)] [next_object_id (1)] [count (1)] [id_0 (1)] [length_0 (1)] [value_0 (length_0)] ...`
  - `conformity` is the application's base level (`0x01..0x03`) with `0x80` set to advertise individual access.
  - `more_follows` is `0x00` (nothing) or `0xFF` (keep reading); when set, `next_object_id` identifies the first omitted object and must be a permitted ID greater than the last returned object. It is `0x00` otherwise. Specific reads cannot continue.
  - `count` is at least `1`; specific access returns exactly one object.
  - One object value is at most `MODLET_MAX_DEVICE_ID_OBJECT_LENGTH` (`244`) bytes. Stream responses fill at most `MODLET_MAX_PDU` (`253`) bytes and set continuation fields when more matching objects remain.
- **Server data source**: The application supplies a `modlet_device_id_t` table sorted by ascending object ID. The core never allocates or copies object values; the table and values must remain valid for the server's lifetime. A missing table produces exception `01`. A missing first object or an out-of-range object ID produces exception `02`. An invalid table entry (zero or oversized length, null value, unsorted or duplicate IDs, reserved IDs, or objects beyond the declared conformity level) produces exception `04`.

For stream access (`read_code` `0x01` to `0x03`), if the requested `object_id` is not present in the table, enumeration restarts from object `0x00` per Modbus App Protocol Spec v1.1b3 §6.21. If object `0x00` is also absent, exception `02` is returned.

### Exception Response (`src/pdu_exception.c`)

- **PDU (2 bytes)**: `[fc | 0x80 (1)] [exception_code (1)]`

| Exception Code | Constant | Server Trigger |
| :---: | :--- | :--- |
| `0x01` | `MODLET_EXC_ILLEGAL_FUNCTION` | Unsupported FC or `NULL` callback |
| `0x02` | `MODLET_EXC_ILLEGAL_DATA_ADDRESS` | Address range wraps `0xFFFF`, callback returns `MODLET_ERR_ADDRESS`, or an FC `2B`/`0E` object ID is unavailable or reserved |
| `0x03` | `MODLET_EXC_ILLEGAL_DATA_VALUE` | Invalid quantity, byte count, file-record reference type, file-record length, FC `14` aggregate response size, coil value, FC `17` write count, or FC `2B`/`0E` read code, or callback returns `MODLET_ERR_VALUE` |
| `0x04` | `MODLET_EXC_SERVER_DEVICE_FAILURE` | Callback returns any other error, or the FC `2B`/`0E` device identification table is invalid |
| `0x0A` | `MODLET_EXC_GATEWAY_PATH_UNAVAILABLE` | Accepted by decoder; not generated by core server |
| `0x0B` | `MODLET_EXC_GATEWAY_TARGET_FAILED_TO_RESPOND` | Accepted by decoder; not generated by core server |

Malformed field layouts for a recognized function are rejected during PDU decoding and mapped to
exception `03`. Empty, oversized, or already-exception PDUs are rejected by
`modlet_server_process` with a library error; they do not produce a response PDU.

---

## 4. Client Response Validation & Broadcast Rules

- **TCP matching**: Requires `adu.transaction_id == client->transaction_id`, `adu.unit == client->unit`, and `adu.pdu.data[0]` equal to `request_function` or `request_function | 0x80`. Non-matching frames are discarded while waiting.
- **RTU matching**: Requires `adu.unit == client->unit` and `adu.pdu.data[0]` equal to `request_function` or `request_function | 0x80`. Non-matching frames are discarded while waiting.
- **Timeout**: The configured timeout is one total deadline measured from `modlet_client_start`; it includes partial transmission and response waiting. `timeout_ms == 0` disables it. On expiry, polling returns `MODLET_ERR_TIMEOUT` and state becomes `FAILED`. A timeout after transmission begins does not establish whether the server performed the request.
- **Cancellation and retries**: `modlet_client_cancel` stops local polling in `SENDING` or `WAITING`, performs no transport I/O, and moves to `CANCELLED`; it cannot recall bytes or cancel server work. `modlet_client_start` can restart from any terminal state. Retries are never automatic, and callers must account for potentially repeated write effects after timeout or cancellation.
- **Late responses**: TCP responses with a different transaction ID are ignored, so callers should not reuse an ID while a prior response may still arrive. RTU has no transaction ID; a late frame matching the next transaction's unit and function can be accepted as its response. Before restarting on RTU, callers are responsible for draining or quarantining stale input when needed.
- **RTU broadcast (`unit == 0`)**:
  - Client completes immediately after transmitting the ADU (`MODLET_CLIENT_COMPLETE`, empty response `{NULL, 0}`).
  - Server example (`examples/server.c`) processes supported broadcast write functions (`05`, `06`, `0F`, `10`, `16`) without transmitting a response, and ignores non-write broadcast frames. FC `17` is not treated as a broadcast write.
