# Modbus Wire Protocol Specification

This document specifies the exact wire layouts, PDU formats, framing rules, validation limits, and error/exception mappings implemented by `modlet` (`v0.1`).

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
| `MODLET_MAX_FC17_WRITE_REGISTERS` | `121` | Maximum registers per FC `17` write quantity. |
| `MODLET_COIL_OFF` / `MODLET_COIL_ON` | `0x0000` / `0xFF00` | Valid coil values for FC `05`. |
| `MODLET_EXCEPTION_FLAG` | `0x80` | Bitmask ORed onto the function code in exception responses. |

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
|<------------------- CRC-16/MODBUS ------------------->|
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

---

## 3. Supported PDU Formats

### FC `01` (Read Coils) & FC `02` (Read Discrete Inputs)

- **Request (5 bytes)**: `[fc (1)] [start (2)] [quantity (2)]` (`quantity` in `1..2000`).
- **Response (`2 + byte_count` bytes)**: `[fc (1)] [byte_count (1)] [packed_bits (byte_count)]`
  - `byte_count = (quantity + 7) / 8`.
  - LSB-first packing: coil `start + i` maps to bit `(i % 8)` of byte `i / 8`. Unused trailing bits in the final byte are cleared to `0` on encode and masked on decode.

### FC `03` (Read Holding Registers) & FC `04` (Read Input Registers)

- **Request (5 bytes)**: `[fc (1)] [start (2)] [quantity (2)]` (`quantity` in `1..125`).
- **Response (`2 + 2 * quantity` bytes)**: `[fc (1)] [byte_count (1)] [reg_0 (2)] ... [reg_{q-1} (2)]`
  - `byte_count = 2 * quantity`.

### FC `05` (Write Single Coil) & FC `06` (Write Single Register)

- **Request (5 bytes)**: `[fc (1)] [address (2)] [value (2)]`
  - For FC `05`, `value` must be `0x0000` or `0xFF00` (otherwise `MODLET_ERR_VALUE`).
  - For FC `06`, any `u16` value is valid.
- **Response (5 bytes)**: Exact echo of the 5-byte request.

### FC `0F` (Write Multiple Coils)

- **Request (`6 + byte_count` bytes)**: `[0x0F (1)] [start (2)] [quantity (2)] [byte_count (1)] [packed_bits (byte_count)]`
  - `quantity` in `1..1968`, `byte_count == (quantity + 7) / 8`.
- **Response (5 bytes)**: `[0x0F (1)] [start (2)] [quantity (2)]`.

### FC `10` (Write Multiple Registers)

- **Request (`6 + 2 * quantity` bytes)**: `[0x10 (1)] [start (2)] [quantity (2)] [byte_count (1)] [reg_0 (2)] ...`
  - `quantity` in `1..123`, `byte_count == 2 * quantity`.
- **Response (5 bytes)**: `[0x10 (1)] [start (2)] [quantity (2)]`.

### FC `17` (Read/Write Multiple Registers)

- **Request (`10 + 2 * write_quantity` bytes)**:
  `[0x17 (1)] [read_start (2)] [read_quantity (2)] [write_start (2)] [write_quantity (2)] [byte_count (1)] [write_reg_0 (2)] ...`
  - `read_quantity` in `1..125`; `write_quantity` in `1..121`; `byte_count == 2 * write_quantity`.
  - Both address ranges must stay inside the 16-bit space.
- **Response (`2 + 2 * read_quantity` bytes)**:
  `[0x17 (1)] [byte_count (1)] [read_reg_0 (2)] ...`
  - `byte_count == 2 * read_quantity`.
- **Server ordering**: The write callback runs before the read callback. The response size is checked before either callback runs, so a short response buffer cannot apply a write and then fail to answer.

### Exception Response (`src/pdu_exception.c`)

- **PDU (2 bytes)**: `[fc | 0x80 (1)] [exception_code (1)]`

| Exception Code | Constant | Server Trigger |
| :---: | :--- | :--- |
| `0x01` | `MODLET_EXC_ILLEGAL_FUNCTION` | Unsupported FC or `NULL` callback |
| `0x02` | `MODLET_EXC_ILLEGAL_DATA_ADDRESS` | Address range wraps `0xFFFF` or callback returns `MODLET_ERR_ADDRESS` |
| `0x03` | `MODLET_EXC_ILLEGAL_DATA_VALUE` | Invalid quantity, byte count, coil value, or FC `17` write count, or callback returns `MODLET_ERR_VALUE` |
| `0x04` | `MODLET_EXC_SERVER_DEVICE_FAILURE` | Callback returns any other error |
| `0x0A` | `MODLET_EXC_GATEWAY_PATH_UNAVAILABLE` | Accepted by decoder; not generated by core server |
| `0x0B` | `MODLET_EXC_GATEWAY_TARGET_FAILED_TO_RESPOND` | Accepted by decoder; not generated by core server |

---

## 4. Client Response Validation & Broadcast Rules

- **TCP matching**: Requires `adu.transaction_id == client->transaction_id`, `adu.unit == client->unit`, and `adu.pdu.data[0]` equal to `request_function` or `request_function | 0x80`. Non-matching frames are discarded while waiting.
- **RTU matching**: Requires `adu.unit == client->unit` and `adu.pdu.data[0]` equal to `request_function` or `request_function | 0x80`. Non-matching frames are discarded while waiting.
- **RTU broadcast (`unit == 0`)**:
  - Client completes immediately after transmitting the ADU (`MODLET_CLIENT_COMPLETE`, empty response `{NULL, 0}`).
  - Server example (`examples/server.c`) processes supported broadcast write functions (`05`, `06`, `0F`, `10`) without transmitting a response, and ignores non-write broadcast frames.
