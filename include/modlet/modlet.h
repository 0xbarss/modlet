#ifndef MODLET_MODLET_H
#define MODLET_MODLET_H

#include "modlet/types.h"

#ifndef MODLET_ENABLE_CLIENT
#define MODLET_ENABLE_CLIENT 1
#endif

#ifndef MODLET_ENABLE_SERVER
#define MODLET_ENABLE_SERVER 1
#endif

#ifndef MODLET_ENABLE_RTU
#define MODLET_ENABLE_RTU 1
#endif

#ifndef MODLET_ENABLE_TCP
#define MODLET_ENABLE_TCP 1
#endif

#if MODLET_ENABLE_CLIENT && !MODLET_ENABLE_RTU && !MODLET_ENABLE_TCP
#error "MODLET_ENABLE_CLIENT requires MODLET_ENABLE_RTU or MODLET_ENABLE_TCP"
#endif

#define MODLET_MAX_PDU 253u
#define MODLET_MAX_RTU_ADU 256u
#define MODLET_MAX_TCP_ADU 260u
#define MODLET_MAX_RTU_UNIT 247u

/* Maximum bytes the TCP client reads in a single modlet_client_poll() call.
 * Bounds the poll_tcp read loop so a peer sending continuous non-matching
 * traffic cannot spin indefinitely and starve the caller's event loop. When
 * the bound is reached, poll_tcp returns MODLET_ERR_TIMEOUT. */
#define MODLET_CLIENT_TCP_READ_BOUND (MODLET_MAX_TCP_ADU * 4u)

/* CRC-16 mode selection. Nibble-table mode (32-byte table) is the default;
   it is ~2.3x faster than bitwise on x86_64 -O2 while producing identical
   results. Bitwise mode uses no table (0 B) and is available for size- or
   simplicity-constrained targets. Full-table mode uses a 512-byte (256-entry)
   table and is the fastest host mode (~431 MB/s on x86_64) at the cost of
   flash size; prefer nibble or bitwise on embedded targets. */
#ifndef MODLET_CRC_MODE
#define MODLET_CRC_MODE MODLET_CRC_MODE_NIBBLE
#endif

#define MODLET_CRC_MODE_BITWISE 0
#define MODLET_CRC_MODE_NIBBLE 1
#define MODLET_CRC_MODE_TABLE 2

#define MODLET_MAX_READ_COILS 2000u
#define MODLET_MAX_READ_REGISTERS 125u
#define MODLET_MAX_WRITE_COILS 1968u
#define MODLET_MAX_WRITE_REGISTERS 123u
#define MODLET_MAX_FILE_RECORD_NUMBER 9999u
#define MODLET_MAX_FC14_RECORDS 125u
#define MODLET_MAX_FC15_RECORDS 120u
#define MODLET_MAX_FC14_SUBREQUESTS ((MODLET_MAX_PDU - 2u) / 7u)
#define MODLET_MAX_FC14_SUBRESPONSES ((MODLET_MAX_PDU - 2u) / 4u)
#define MODLET_MAX_FC15_SUBREQUESTS ((MODLET_MAX_PDU - 2u) / 9u)
#define MODLET_MAX_FC17_WRITE_REGISTERS 121u

#define MODLET_FC_READ_COILS 0x01u
#define MODLET_FC_READ_DISCRETE_INPUTS 0x02u
#define MODLET_FC_READ_HOLDING_REGISTERS 0x03u
#define MODLET_FC_READ_INPUT_REGISTERS 0x04u
#define MODLET_FC_WRITE_SINGLE_COIL 0x05u
#define MODLET_FC_WRITE_SINGLE_REGISTER 0x06u
#define MODLET_FC_WRITE_MULTIPLE_COILS 0x0Fu
#define MODLET_FC_WRITE_MULTIPLE_REGISTERS 0x10u
#define MODLET_FC_READ_FILE_RECORD 0x14u
#define MODLET_FC_WRITE_FILE_RECORD 0x15u
#define MODLET_FC_MASK_WRITE_REGISTER 0x16u
#define MODLET_FC_READ_WRITE_MULTIPLE_REGISTERS 0x17u
#define MODLET_FC_READ_DEVICE_IDENTIFICATION 0x2Bu

#define MODLET_MEI_READ_DEVICE_IDENTIFICATION 0x0Eu
#define MODLET_FILE_RECORD_REFERENCE_TYPE 0x06u

#define MODLET_DEVID_BASIC 0x01u
#define MODLET_DEVID_REGULAR 0x02u
#define MODLET_DEVID_EXTENDED 0x03u
#define MODLET_DEVID_SPECIFIC 0x04u

#define MODLET_DEVID_VENDOR_NAME 0x00u
#define MODLET_DEVID_PRODUCT_CODE 0x01u
#define MODLET_DEVID_MAJOR_MINOR_REVISION 0x02u
#define MODLET_DEVID_VENDOR_URL 0x03u
#define MODLET_DEVID_PRODUCT_NAME 0x04u
#define MODLET_DEVID_MODEL_NAME 0x05u
#define MODLET_DEVID_USER_APPLICATION_NAME 0x06u
#define MODLET_DEVID_INDIVIDUAL_ACCESS 0x80u

/* Response header is seven bytes and each object adds a two-byte prefix, so a
   conforming response object value cannot exceed 244 bytes. */
#define MODLET_MAX_DEVICE_ID_OBJECT_LENGTH 244u

#define MODLET_COIL_OFF 0x0000u
#define MODLET_COIL_ON 0xFF00u

#define MODLET_EXCEPTION_FLAG 0x80u

#define MODLET_EXC_ILLEGAL_FUNCTION 0x01u
#define MODLET_EXC_ILLEGAL_DATA_ADDRESS 0x02u
#define MODLET_EXC_ILLEGAL_DATA_VALUE 0x03u
#define MODLET_EXC_SERVER_DEVICE_FAILURE 0x04u
#define MODLET_EXC_GATEWAY_PATH_UNAVAILABLE 0x0Au
#define MODLET_EXC_GATEWAY_TARGET_FAILED_TO_RESPOND 0x0Bu

/* Library status. Zero is success; negative values are errors. */
typedef enum modlet_err {
    MODLET_OK = 0,
    MODLET_ERR_INVALID_ARGUMENT = -1,
    MODLET_ERR_NULL_POINTER = -2,
    MODLET_ERR_BUFFER_TOO_SMALL = -3,
    MODLET_ERR_TRUNCATED = -4,
    MODLET_ERR_MALFORMED = -5,
    MODLET_ERR_CRC = -6,
    MODLET_ERR_UNSUPPORTED_FUNCTION = -7,
    MODLET_ERR_QUANTITY = -8,
    MODLET_ERR_ADDRESS = -9,
    MODLET_ERR_VALUE = -10,
    MODLET_ERR_PROTOCOL_ID = -11,
    MODLET_ERR_TRANSACTION_ID = -12,
    MODLET_ERR_UNIT_ID = -13,
    MODLET_ERR_EXCEPTION = -14,
    MODLET_ERR_TIMEOUT = -15,
    MODLET_ERR_TRANSPORT = -16,
    MODLET_ERR_STATE = -17
} modlet_err_t;

/* Non-owning view of a PDU. The caller retains ownership of the bytes. */
typedef struct modlet_pdu {
    const uint8_t *data;
    size_t len;
} modlet_pdu_t;

/* FC 03 and FC 04 request PDU: function, starting address, quantity. */
typedef struct modlet_read_registers_request {
    uint8_t function;
    uint16_t start;
    uint16_t quantity;
} modlet_read_registers_request_t;

/* FC 03 and FC 04 response PDU: function, quantity, register values. The
   registers pointer is caller-owned and is not retained. */
typedef struct modlet_read_registers_response {
    uint8_t function;
    uint16_t quantity;
    const uint16_t *registers;
} modlet_read_registers_response_t;

modlet_err_t modlet_read_registers_request_encode(const modlet_read_registers_request_t *request,
                                                  uint8_t *buf, size_t cap, size_t *len);
modlet_err_t modlet_read_registers_request_decode(const uint8_t *buf, size_t len,
                                                  modlet_read_registers_request_t *request);
modlet_err_t modlet_read_registers_response_encode(const modlet_read_registers_response_t *response,
                                                   uint8_t *buf, size_t cap, size_t *len);
modlet_err_t modlet_read_registers_response_decode(const uint8_t *buf, size_t len,
                                                   modlet_read_registers_response_t *response,
                                                   uint16_t *registers, size_t cap);

/* FC 01 and FC 02 request PDU: function, starting address, quantity. */
typedef struct modlet_read_bits_request {
    uint8_t function;
    uint16_t start;
    uint16_t quantity;
} modlet_read_bits_request_t;

/* FC 01 and FC 02 response PDU: function, quantity, packed bit values. The
   bits pointer is caller-owned and is not retained. Each byte holds eight
   values with the first value in the least significant bit. Padding bits
   beyond quantity are cleared. */
typedef struct modlet_read_bits_response {
    uint8_t function;
    uint16_t quantity;
    const uint8_t *bits;
} modlet_read_bits_response_t;

modlet_err_t modlet_read_bits_request_encode(const modlet_read_bits_request_t *request,
                                             uint8_t *buf, size_t cap, size_t *len);
modlet_err_t modlet_read_bits_request_decode(const uint8_t *buf, size_t len,
                                             modlet_read_bits_request_t *request);
modlet_err_t modlet_read_bits_response_encode(const modlet_read_bits_response_t *response,
                                              uint8_t *buf, size_t cap, size_t *len);
modlet_err_t modlet_read_bits_response_decode(const uint8_t *buf, size_t len,
                                              modlet_read_bits_response_t *response,
                                              uint16_t quantity, uint8_t *bits, size_t cap);

/* FC 05 and FC 06 request PDU: function, address, value. For FC 05 the value
   must be MODLET_COIL_OFF or MODLET_COIL_ON; for FC 06 any 16-bit value is
   valid. */
typedef struct modlet_write_single_request {
    uint8_t function;
    uint16_t address;
    uint16_t value;
} modlet_write_single_request_t;

/* FC 05 and FC 06 response PDU: the request fields echoed. */
typedef struct modlet_write_single_response {
    uint8_t function;
    uint16_t address;
    uint16_t value;
} modlet_write_single_response_t;

modlet_err_t modlet_write_single_request_encode(const modlet_write_single_request_t *request,
                                                uint8_t *buf, size_t cap, size_t *len);
modlet_err_t modlet_write_single_request_decode(const uint8_t *buf, size_t len,
                                                modlet_write_single_request_t *request);
modlet_err_t modlet_write_single_response_encode(const modlet_write_single_response_t *response,
                                                 uint8_t *buf, size_t cap, size_t *len);
modlet_err_t modlet_write_single_response_decode(const uint8_t *buf, size_t len,
                                                 modlet_write_single_response_t *response);

/* FC 16 request and response PDU: function, register address, AND mask, OR
   mask. The response echoes the request fields. */
typedef struct modlet_mask_write_register_request {
    uint8_t function;
    uint16_t address;
    uint16_t and_mask;
    uint16_t or_mask;
} modlet_mask_write_register_request_t;

typedef struct modlet_mask_write_register_response {
    uint8_t function;
    uint16_t address;
    uint16_t and_mask;
    uint16_t or_mask;
} modlet_mask_write_register_response_t;

modlet_err_t
modlet_mask_write_register_request_encode(const modlet_mask_write_register_request_t *request,
                                          uint8_t *buf, size_t cap, size_t *len);
modlet_err_t
modlet_mask_write_register_request_decode(const uint8_t *buf, size_t len,
                                          modlet_mask_write_register_request_t *request);
modlet_err_t
modlet_mask_write_register_response_encode(const modlet_mask_write_register_response_t *response,
                                           uint8_t *buf, size_t cap, size_t *len);
modlet_err_t
modlet_mask_write_register_response_decode(const uint8_t *buf, size_t len,
                                           modlet_mask_write_register_response_t *response);

/* FC 0F request PDU: function, starting address, quantity, packed coil
   values. The values pointer is caller-owned and is not retained. Each byte
   holds eight coils with the first coil in the least significant bit.
   Padding bits beyond quantity are cleared. */
typedef struct modlet_write_multiple_coils_request {
    uint8_t function;
    uint16_t start;
    uint16_t quantity;
    const uint8_t *values;
} modlet_write_multiple_coils_request_t;

/* FC 10 request PDU: function, starting address, quantity, register values.
   The values pointer is caller-owned and is not retained. */
typedef struct modlet_write_multiple_registers_request {
    uint8_t function;
    uint16_t start;
    uint16_t quantity;
    const uint16_t *values;
} modlet_write_multiple_registers_request_t;

/* FC 0F and FC 10 response PDU: function, starting address, quantity. */
typedef struct modlet_write_multiple_response {
    uint8_t function;
    uint16_t start;
    uint16_t quantity;
} modlet_write_multiple_response_t;

modlet_err_t
modlet_write_multiple_coils_request_encode(const modlet_write_multiple_coils_request_t *request,
                                           uint8_t *buf, size_t cap, size_t *len);
modlet_err_t
modlet_write_multiple_coils_request_decode(const uint8_t *buf, size_t len,
                                           modlet_write_multiple_coils_request_t *request,
                                           uint8_t *values, size_t cap);
modlet_err_t modlet_write_multiple_registers_request_encode(
    const modlet_write_multiple_registers_request_t *request, uint8_t *buf, size_t cap,
    size_t *len);
modlet_err_t
modlet_write_multiple_registers_request_decode(const uint8_t *buf, size_t len,
                                               modlet_write_multiple_registers_request_t *request,
                                               uint16_t *values, size_t cap);
modlet_err_t modlet_write_multiple_response_encode(const modlet_write_multiple_response_t *response,
                                                   uint8_t *buf, size_t cap, size_t *len);
modlet_err_t modlet_write_multiple_response_decode(const uint8_t *buf, size_t len,
                                                   modlet_write_multiple_response_t *response);

/* FC 14 request PDU: function, byte count, then one or more file-record
   descriptors. Each descriptor selects 1 to 125 registers in record numbers
   0 to 9999. */
typedef struct modlet_read_file_record_subrequest {
    uint16_t file_number;
    uint16_t record_number;
    uint16_t record_length;
} modlet_read_file_record_subrequest_t;

typedef struct modlet_read_file_record_request {
    uint8_t function;
    uint8_t count;
    const modlet_read_file_record_subrequest_t *subrequests;
} modlet_read_file_record_request_t;

/* FC 14 response subrecords contain only the returned register values. */
typedef struct modlet_read_file_record_subresponse {
    uint16_t record_length;
    const uint16_t *registers;
} modlet_read_file_record_subresponse_t;

typedef struct modlet_read_file_record_response {
    uint8_t function;
    uint8_t count;
    const modlet_read_file_record_subresponse_t *subresponses;
} modlet_read_file_record_response_t;

modlet_err_t
modlet_read_file_record_request_encode(const modlet_read_file_record_request_t *request,
                                       uint8_t *buf, size_t cap, size_t *len);
modlet_err_t modlet_read_file_record_request_decode(
    const uint8_t *buf, size_t len, modlet_read_file_record_request_t *request,
    modlet_read_file_record_subrequest_t *subrequests, size_t cap);
modlet_err_t
modlet_read_file_record_response_encode(const modlet_read_file_record_response_t *response,
                                        uint8_t *buf, size_t cap, size_t *len);
modlet_err_t modlet_read_file_record_response_decode(
    const uint8_t *buf, size_t len, modlet_read_file_record_response_t *response,
    modlet_read_file_record_subresponse_t *subresponses, size_t subresponse_cap,
    uint16_t *registers, size_t register_cap);

/* FC 15 request subrequests write 1 to 120 registers at record numbers 0 to
   9999. The register arrays are caller-owned and are not retained. */
typedef struct modlet_write_file_record_subrequest {
    uint16_t file_number;
    uint16_t record_number;
    uint16_t record_length;
    const uint16_t *registers;
} modlet_write_file_record_subrequest_t;

typedef struct modlet_write_file_record_request {
    uint8_t function;
    uint8_t count;
    const modlet_write_file_record_subrequest_t *subrequests;
} modlet_write_file_record_request_t;

/* FC 15 normal responses echo every subrequest and its register values. */
typedef struct modlet_write_file_record_response_subrequest {
    uint16_t file_number;
    uint16_t record_number;
    uint16_t record_length;
    const uint16_t *registers;
} modlet_write_file_record_response_subrequest_t;

typedef struct modlet_write_file_record_response {
    uint8_t function;
    uint8_t count;
    const modlet_write_file_record_response_subrequest_t *subresponses;
} modlet_write_file_record_response_t;

modlet_err_t
modlet_write_file_record_request_encode(const modlet_write_file_record_request_t *request,
                                        uint8_t *buf, size_t cap, size_t *len);
modlet_err_t modlet_write_file_record_request_decode(
    const uint8_t *buf, size_t len, modlet_write_file_record_request_t *request,
    modlet_write_file_record_subrequest_t *subrequests, size_t subrequest_cap, uint16_t *registers,
    size_t register_cap);
modlet_err_t modlet_write_file_record_request_validate(const uint8_t *buf, size_t len,
                                                       size_t *count, size_t *total_registers);
modlet_err_t
modlet_write_file_record_response_encode(const modlet_write_file_record_response_t *response,
                                         uint8_t *buf, size_t cap, size_t *len);
modlet_err_t modlet_write_file_record_response_decode(
    const uint8_t *buf, size_t len, modlet_write_file_record_response_t *response,
    modlet_write_file_record_response_subrequest_t *subresponses, size_t subresponse_cap,
    uint16_t *registers, size_t register_cap);

/* FC 17 request PDU: read address and quantity, write address and quantity,
   and the write register values. The values pointer is caller-owned and is
   not retained. The read quantity is 1 to 125 registers; the write quantity
   is 1 to 121 registers so the request stays within the PDU limit. */
typedef struct modlet_read_write_registers_request {
    uint8_t function;
    uint16_t read_start;
    uint16_t read_quantity;
    uint16_t write_start;
    uint16_t write_quantity;
    const uint16_t *values;
} modlet_read_write_registers_request_t;

/* FC 17 response PDU: the read quantity and register values. The registers
   pointer is caller-owned and is not retained. */
typedef struct modlet_read_write_registers_response {
    uint8_t function;
    uint16_t quantity;
    const uint16_t *registers;
} modlet_read_write_registers_response_t;

modlet_err_t
modlet_read_write_registers_request_encode(const modlet_read_write_registers_request_t *request,
                                           uint8_t *buf, size_t cap, size_t *len);
modlet_err_t
modlet_read_write_registers_request_decode(const uint8_t *buf, size_t len,
                                           modlet_read_write_registers_request_t *request,
                                           uint16_t *values, size_t cap);
modlet_err_t
modlet_read_write_registers_response_encode(const modlet_read_write_registers_response_t *response,
                                            uint8_t *buf, size_t cap, size_t *len);
modlet_err_t
modlet_read_write_registers_response_decode(const uint8_t *buf, size_t len,
                                            modlet_read_write_registers_response_t *response,
                                            uint16_t *registers, size_t cap);

/* FC 2B/0E request PDU: function, MEI type, read device ID code, and object
   ID. The read code is 1 (basic), 2 (regular), 3 (extended), or 4 (specific).
   For codes 1 to 3, object_id is the first object to return; for code 4 it is
   the only object to return. */
typedef struct modlet_read_device_id_request {
    uint8_t function;
    uint8_t mei;
    uint8_t read_code;
    uint8_t object_id;
} modlet_read_device_id_request_t;

/* One device identification object. The value pointer is application-owned
   and is not retained. Length is 1 to MODLET_MAX_DEVICE_ID_OBJECT_LENGTH. */
typedef struct modlet_device_id_object {
    uint8_t id;
    uint8_t length;
    const uint8_t *value;
} modlet_device_id_object_t;

/* FC 2B/0E response PDU: header fields and an array of objects. The objects
   pointer is caller-owned and is not retained. more_follows is 0x00 or 0xFF;
   when set, next_object_id must be a permitted ID greater than the last object. */
typedef struct modlet_read_device_id_response {
    uint8_t function;
    uint8_t mei;
    uint8_t read_code;
    uint8_t conformity;
    uint8_t more_follows;
    uint8_t next_object_id;
    uint8_t count;
    const modlet_device_id_object_t *objects;
} modlet_read_device_id_response_t;

modlet_err_t modlet_read_device_id_request_encode(const modlet_read_device_id_request_t *request,
                                                  uint8_t *buf, size_t cap, size_t *len);
modlet_err_t modlet_read_device_id_request_decode(const uint8_t *buf, size_t len,
                                                  modlet_read_device_id_request_t *request);
modlet_err_t modlet_read_device_id_response_encode(const modlet_read_device_id_response_t *response,
                                                   uint8_t *buf, size_t cap, size_t *len);
/* Decoded object values point into buf and remain valid while buf is valid. */
modlet_err_t modlet_read_device_id_response_decode(const uint8_t *buf, size_t len,
                                                   modlet_read_device_id_response_t *response,
                                                   modlet_device_id_object_t *objects, size_t cap);

/* Application-provided device identification table. The objects array must be
   sorted by ascending object ID and must not contain the reserved IDs 0x07 to
   0x7F. conformity is 1 (basic), 2 (regular), or 3 (extended), and each object
   must be supported by that level; the server advertises individual access
   in the response. Values and the array must remain valid for the server's
   lifetime. */
typedef struct modlet_device_id {
    const modlet_device_id_object_t *objects;
    uint8_t count;
    uint8_t conformity;
} modlet_device_id_t;

/* Exception response PDU: the request function code with
   MODLET_EXCEPTION_FLAG, and one exception code. The function field stores
   the original function code without the flag. Encode produces only the four
   device exception codes; decode also accepts the gateway codes. */
typedef struct modlet_exception_response {
    uint8_t function;
    uint8_t code;
} modlet_exception_response_t;

modlet_err_t modlet_exception_response_encode(const modlet_exception_response_t *response,
                                              uint8_t *buf, size_t cap, size_t *len);
modlet_err_t modlet_exception_response_decode(const uint8_t *buf, size_t len,
                                              modlet_exception_response_t *response);

#if MODLET_ENABLE_SERVER
/* Server callbacks. Return MODLET_OK on success. MODLET_ERR_ADDRESS produces
   exception 02, MODLET_ERR_VALUE produces exception 03, and any other error
   produces exception 04. ctx and device_id are borrowed; their storage must
   remain valid while the server uses them. The buffers passed to callbacks
   belong to the server and must not be retained. read_bits fills packed values
   with the first value in the least significant bit; padding bits are ignored.
   device_id may be null when device identification is not supported. */
typedef modlet_err_t (*modlet_server_read_registers_fn)(void *ctx, uint16_t start,
                                                        uint16_t quantity, uint16_t *registers);
typedef modlet_err_t (*modlet_server_read_bits_fn)(void *ctx, uint16_t start, uint16_t quantity,
                                                   uint8_t *bits);
typedef modlet_err_t (*modlet_server_write_single_fn)(void *ctx, uint16_t address, uint16_t value);
typedef modlet_err_t (*modlet_server_write_multiple_coils_fn)(void *ctx, uint16_t start,
                                                              uint16_t quantity,
                                                              const uint8_t *values);
typedef modlet_err_t (*modlet_server_write_multiple_registers_fn)(void *ctx, uint16_t start,
                                                                  uint16_t quantity,
                                                                  const uint16_t *values);
typedef modlet_err_t (*modlet_server_read_file_record_fn)(void *ctx, uint16_t file_number,
                                                          uint16_t record_number,
                                                          uint16_t record_length,
                                                          uint16_t *registers);
typedef modlet_err_t (*modlet_server_write_file_record_fn)(void *ctx, uint16_t file_number,
                                                           uint16_t record_number,
                                                           uint16_t record_length,
                                                           const uint16_t *registers);

/* FC 16 dispatch requires read_holding_registers and write_single_register.
   The server reads one register, applies the masks, then writes the result;
   this sequence is not atomic. FC 17 dispatch requires both
   read_holding_registers and write_multiple_registers. It invokes the write
   callback before the read callback, as the protocol specifies. FC 14 and
   FC 15 invoke their respective file-record callbacks once per subrequest;
   FC 15 writes are not atomic across subrequests. */
typedef struct modlet_server_callbacks {
    void *ctx;
    modlet_server_read_bits_fn read_coils;
    modlet_server_read_bits_fn read_discrete_inputs;
    modlet_server_read_registers_fn read_holding_registers;
    modlet_server_read_registers_fn read_input_registers;
    modlet_server_write_single_fn write_single_coil;
    modlet_server_write_single_fn write_single_register;
    modlet_server_write_multiple_coils_fn write_multiple_coils;
    modlet_server_write_multiple_registers_fn write_multiple_registers;
    modlet_server_read_file_record_fn read_file_record;
    modlet_server_write_file_record_fn write_file_record;
    const modlet_device_id_t *device_id;
} modlet_server_callbacks_t;

/* Internal server scratch. Callers must not access these fields. */
typedef union modlet_server_scratch {
    uint16_t registers[MODLET_MAX_READ_REGISTERS];
    uint16_t write_registers[MODLET_MAX_WRITE_REGISTERS];
    uint8_t bits[(MODLET_MAX_READ_COILS + 7u) / 8u];
} modlet_server_scratch_t;

typedef struct modlet_server {
    modlet_server_callbacks_t callbacks;
    modlet_server_scratch_t scratch;
} modlet_server_t;

/* Initialize with a shallow copy of callbacks. ctx, device_id, and the device
   identification table storage remain caller-owned; see their lifetime
   requirements above. */
modlet_err_t modlet_server_init(modlet_server_t *server,
                                const modlet_server_callbacks_t *callbacks);

/* Process one request PDU into a response PDU. A normal or exception response
   is reported as MODLET_OK. A negative status means no response was written;
   the request could not be identified or the response buffer is too small.
   A server context must not be processed concurrently or re-entered from a
   callback. Separate contexts may be used concurrently if their callback
   state is independently safe. */
modlet_err_t modlet_server_process(modlet_server_t *server, const modlet_pdu_t *request,
                                   uint8_t *buf, size_t cap, size_t *len);
#endif

#if MODLET_ENABLE_RTU
/* RTU ADU. The wire layout is unit address, PDU, CRC low byte, CRC high byte.
   The CRC covers the address and PDU bytes. The decoder consumes exactly one
   complete ADU: it rejects frames shorter than 4 bytes, frames longer than 256
   bytes, and frames with a bad CRC, then exposes the unit address and a
   non-owning view of the PDU inside the frame. It does not filter frames by
   unit address; that belongs to the server. Encode accepts the broadcast
   address 0 and individual addresses 1 to 247, and rejects reserved addresses
   248 to 255. */
typedef struct modlet_rtu_adu {
    uint8_t unit;
    modlet_pdu_t pdu;
} modlet_rtu_adu_t;

modlet_err_t modlet_rtu_adu_encode(uint8_t unit, const modlet_pdu_t *pdu, uint8_t *buf, size_t cap,
                                   size_t *len);
modlet_err_t modlet_rtu_adu_decode(const uint8_t *buf, size_t len, modlet_rtu_adu_t *adu);

#if MODLET_ENABLE_SERVER
/* Process one decoded RTU ADU through the server: filter by unit address,
   handle broadcast (unit 0 → process write, no reply), encode the reply frame.
   Returns MODLET_OK with *frame_len set when a reply frame is ready,
   MODLET_OK with *frame_len == 0 for broadcast (no reply),
   MODLET_ERR_UNIT_ID when the unit address does not match (skip the frame),
   or a negative error code when processing or encoding failed. Allocation-free;
   no I/O; all buffers caller-provided. */
modlet_err_t modlet_server_process_rtu_adu(modlet_server_t *server, uint8_t server_unit,
                                           const modlet_rtu_adu_t *adu, uint8_t *frame, size_t cap,
                                           size_t *frame_len);
#endif
#endif

#if MODLET_ENABLE_TCP
/* TCP ADU. The MBAP header is transaction ID, protocol ID, length, and unit ID,
   all big-endian. The protocol ID is zero. The length field counts the unit ID
   and PDU, so it ranges from 2 to 254 and a complete ADU from 8 to 260 bytes.
   The decoder consumes exactly one complete ADU and exposes a non-owning view of
   the PDU inside the frame. It rejects a non-zero protocol ID, a length that
   leaves no PDU or exceeds the ADU limit, and a buffer that does not match the
   declared length. */
typedef struct modlet_tcp_adu {
    uint16_t transaction_id;
    uint8_t unit;
    modlet_pdu_t pdu;
} modlet_tcp_adu_t;

modlet_err_t modlet_tcp_adu_encode(uint16_t transaction_id, uint8_t unit, const modlet_pdu_t *pdu,
                                   uint8_t *buf, size_t cap, size_t *len);
modlet_err_t modlet_tcp_adu_decode(const uint8_t *buf, size_t len, modlet_tcp_adu_t *adu);

#if MODLET_ENABLE_SERVER
/* Process one decoded TCP ADU through the server: filter by unit address,
   process the PDU, and encode the reply frame.
   Returns MODLET_OK with *frame_len set when a reply frame is ready,
   MODLET_ERR_UNIT_ID when the unit address does not match (skip the frame),
   or a negative error code when processing or encoding failed. Allocation-free;
   no I/O; all buffers caller-provided. */
modlet_err_t modlet_server_process_tcp_adu(modlet_server_t *server, uint8_t server_unit,
                                           const modlet_tcp_adu_t *adu, uint8_t *frame, size_t cap,
                                           size_t *frame_len);
#endif

/* Streaming TCP parser. The caller owns the context, which buffers at most one
   maximum-size ADU. A parser context must not be used concurrently or re-entered.
   feed copies as many bytes as fit and reports the count in *consumed; when fewer
   than len bytes are consumed, drain complete frames with next and feed the
   remaining bytes. next extracts one complete ADU and returns MODLET_ERR_TRUNCATED
   until the buffered bytes form one. The returned PDU view points into the parser
   buffer and remains valid until the next feed, next, or init call. Reinitialize
   after a framing error. */
typedef struct modlet_tcp_parser {
    /* Internal parser storage. Callers must not access these fields. */
    uint8_t buffer[MODLET_MAX_TCP_ADU];
    size_t start;
    size_t end;
} modlet_tcp_parser_t;

void modlet_tcp_parser_init(modlet_tcp_parser_t *parser);
modlet_err_t modlet_tcp_parser_feed(modlet_tcp_parser_t *parser, const uint8_t *data, size_t len,
                                    size_t *consumed);
modlet_err_t modlet_tcp_parser_next(modlet_tcp_parser_t *parser, modlet_tcp_adu_t *adu);
#endif

#if MODLET_ENABLE_CLIENT || (MODLET_ENABLE_SERVER && (MODLET_ENABLE_RTU || MODLET_ENABLE_TCP))
/* Non-blocking transport. ctx is borrowed and must remain valid while its client
   uses the transport. write may write fewer than len bytes; read may return zero
   bytes. For RTU framing, a successful read returns at most one complete ADU.
   For TCP framing, a read may return any stream fragment. */
typedef modlet_err_t (*modlet_transport_write_fn)(void *ctx, const uint8_t *data, size_t len,
                                                  size_t *written);
typedef modlet_err_t (*modlet_transport_read_fn)(void *ctx, uint8_t *data, size_t cap,
                                                 size_t *received);

typedef struct modlet_transport {
    void *ctx;
    modlet_transport_write_fn write;
    modlet_transport_read_fn read;
} modlet_transport_t;
#endif

#if MODLET_ENABLE_CLIENT
/* Monotonic millisecond clock. Wrap-around is handled with unsigned arithmetic. */
typedef uint32_t (*modlet_clock_fn)(void *ctx);

/* Non-blocking client framing. TCP matches responses by transaction ID; RTU
   matches responses by unit address. */
typedef enum modlet_client_framing {
#if MODLET_ENABLE_RTU
    MODLET_CLIENT_RTU = 0,
#endif
#if MODLET_ENABLE_TCP
    MODLET_CLIENT_TCP = 1
#endif
} modlet_client_framing_t;

typedef enum modlet_client_state {
    MODLET_CLIENT_IDLE = 0,
    MODLET_CLIENT_SENDING,
    MODLET_CLIENT_WAITING,
    MODLET_CLIENT_COMPLETE,
    MODLET_CLIENT_FAILED,
    MODLET_CLIENT_CANCELLED
} modlet_client_state_t;

typedef struct modlet_client_config {
    modlet_transport_t transport;
    modlet_clock_fn clock;
    void *clock_ctx;
    modlet_client_framing_t framing;
    uint8_t unit;
    uint32_t timeout_ms;
} modlet_client_config_t;

typedef struct modlet_client {
    /* Internal client storage. Callers must not access these fields. */
    modlet_transport_t transport;
    modlet_clock_fn clock;
    void *clock_ctx;
    modlet_client_framing_t framing;
    uint8_t unit;
    uint8_t request_function;
    uint32_t timeout_ms;
    uint32_t started_ms;
    uint16_t transaction_id;
    modlet_client_state_t state;
    modlet_pdu_t response;
#if MODLET_ENABLE_RTU && !MODLET_ENABLE_TCP
    /* RTU-only: tx and rx share one buffer to reduce RAM usage (~256 bytes saved,
       roughly halving modlet_client_t on Cortex-M0+). The buffer holds the
       outgoing request during SENDING and the incoming response during WAITING.

       Lifetime safety: modlet_client_start resets rx_len to 0 before encoding
       the request, so no received data is overwritten. Once all tx bytes are
       written (tx_off == tx_len), tx data is no longer needed. response.data
       points into this buffer and remains valid until the next start/init,
       which is only called from IDLE or terminal states, never mid-transaction. */
    uint8_t tx_rx[MODLET_MAX_RTU_ADU];
    size_t tx_len;
    size_t tx_off;
    size_t rx_len;
#else
    uint8_t tx[MODLET_MAX_TCP_ADU];
    size_t tx_len;
    size_t tx_off;
    union {
#if MODLET_ENABLE_TCP
        modlet_tcp_parser_t tcp;
#endif
#if MODLET_ENABLE_RTU
        uint8_t rtu[MODLET_MAX_RTU_ADU];
#endif
    } rx;
    size_t rx_len;
#endif
} modlet_client_t;

/* Initialize a client. The config is copied, but transport.ctx and clock_ctx are
   borrowed and must remain valid while the client uses them. The transport read
   and write callbacks, the clock, and a valid framing mode are required. RTU
   unit addresses above 247 are rejected. A zero timeout disables the deadline.
   A client context must not be used concurrently or re-entered from a transport
   or clock callback; separate clients may run concurrently when their external
   state is independently safe. */
modlet_err_t modlet_client_init(modlet_client_t *client, const modlet_client_config_t *config);

/* Encode a request PDU and begin a transaction. start is accepted from IDLE or
   any terminal state. The transaction ID is used only for TCP framing. For RTU
   broadcast (unit 0), only write function codes are accepted; a read function
   code returns MODLET_ERR_INVALID_ARGUMENT because a broadcast cannot produce
   a response. */
modlet_err_t modlet_client_start(modlet_client_t *client, uint16_t transaction_id,
                                 const modlet_pdu_t *request);

/* Stop an active transaction without further transport I/O. Cancellation is
   local only; bytes already sent cannot be recalled. Returns MODLET_ERR_STATE
   unless the client is SENDING or WAITING. */
modlet_err_t modlet_client_cancel(modlet_client_t *client);

/* Advance the transaction without blocking. Returns MODLET_OK while pending or
   after a normal response, MODLET_ERR_EXCEPTION after an exception response,
   and another negative status after a transport, framing, or deadline failure.
   The state is COMPLETE after a normal or exception response and FAILED after
   an error. Cancellation transitions to CANCELLED. This call returns
   MODLET_ERR_STATE when no transaction is active. After a TCP framing error
   (MODLET_ERR_PROTOCOL_ID or MODLET_ERR_MALFORMED) the parser is reset and the
   connection must be reconnected before starting another transaction. */
modlet_err_t modlet_client_poll(modlet_client_t *client);

modlet_client_state_t modlet_client_state(const modlet_client_t *client);

/* Copy the completed response view. The bytes remain owned by the client and
   are valid until the next start or init. An exception response is returned as
   a PDU with MODLET_EXCEPTION_FLAG set in its function byte. Returns
   MODLET_ERR_STATE unless the client is COMPLETE. */
modlet_err_t modlet_client_response(const modlet_client_t *client, modlet_pdu_t *response);

/* Return the milliseconds remaining until the client's transaction deadline
   expires, computed as started_ms + timeout_ms - now. Returns 0 when the
   deadline has already passed or when no timeout is configured
   (timeout_ms == 0). Callers can use this with poll()/epoll() to wait only
   until the next deadline instead of spinning. */
uint32_t modlet_client_deadline_ms(const modlet_client_t *client, uint32_t now);

/* --- Typed client request helpers -------------------------------------- */

/* Build an FC 03 (read holding registers) request PDU. The function code is
   set automatically; the caller supplies start address and quantity. */
modlet_err_t modlet_client_read_holding_registers_build(uint16_t start, uint16_t quantity,
                                                        uint8_t *buf, size_t cap, size_t *len);

/* Validate and decode an FC 03 response PDU. Checks that the response function
   code matches, quantity matches, and decodes the register values. Returns
   MODLET_ERR_EXCEPTION for exception responses. The starting address is not
   echoed in FC 03 responses and cannot be validated here. */
modlet_err_t modlet_client_read_holding_registers_validate(const modlet_pdu_t *response,
                                                           uint16_t expected_quantity,
                                                           uint16_t *registers, size_t cap);

/* Build an FC 04 (read input registers) request PDU. */
modlet_err_t modlet_client_read_input_registers_build(uint16_t start, uint16_t quantity,
                                                      uint8_t *buf, size_t cap, size_t *len);

/* Validate and decode an FC 04 response PDU. The starting address is not
   echoed in FC 04 responses and cannot be validated here. */
modlet_err_t modlet_client_read_input_registers_validate(const modlet_pdu_t *response,
                                                         uint16_t expected_quantity,
                                                         uint16_t *registers, size_t cap);

/* Build an FC 01 (read coils) request PDU. */
modlet_err_t modlet_client_read_coils_build(uint16_t start, uint16_t quantity, uint8_t *buf,
                                            size_t cap, size_t *len);

/* Validate and decode an FC 01 response PDU. The bits buffer holds packed
   coil values (one bit per coil, LSB first). The starting address is not
   echoed in FC 01 responses and cannot be validated here. */
modlet_err_t modlet_client_read_coils_validate(const modlet_pdu_t *response,
                                               uint16_t expected_quantity, uint8_t *bits,
                                               size_t cap);

/* Build an FC 02 (read discrete inputs) request PDU. */
modlet_err_t modlet_client_read_discrete_inputs_build(uint16_t start, uint16_t quantity,
                                                      uint8_t *buf, size_t cap, size_t *len);

/* Validate and decode an FC 02 response PDU. The bits buffer holds packed
   discrete input values (one bit per input, LSB first). The starting address is
   not echoed in FC 02 responses and cannot be validated here. */
modlet_err_t modlet_client_read_discrete_inputs_validate(const modlet_pdu_t *response,
                                                         uint16_t expected_quantity, uint8_t *bits,
                                                         size_t cap);

/* Build an FC 05 (write single coil) request PDU. value must be MODLET_COIL_OFF
   or MODLET_COIL_ON. */
modlet_err_t modlet_client_write_single_coil_build(uint16_t address, uint16_t value, uint8_t *buf,
                                                   size_t cap, size_t *len);

/* Validate and decode an FC 05 response PDU. Checks that address and value are
   echoed back correctly. */
modlet_err_t modlet_client_write_single_coil_validate(const modlet_pdu_t *response,
                                                      uint16_t expected_address,
                                                      uint16_t expected_value);

/* Build an FC 06 (write single register) request PDU. */
modlet_err_t modlet_client_write_single_register_build(uint16_t address, uint16_t value,
                                                       uint8_t *buf, size_t cap, size_t *len);

/* Validate and decode an FC 06 response PDU. Checks that address and value are
   echoed back correctly. */
modlet_err_t modlet_client_write_single_register_validate(const modlet_pdu_t *response,
                                                          uint16_t expected_address,
                                                          uint16_t expected_value);

/* Build an FC 0F (write multiple coils) request PDU. values holds packed coil
   values (one bit per coil, LSB first). */
modlet_err_t modlet_client_write_multiple_coils_build(uint16_t start, uint16_t quantity,
                                                      const uint8_t *values, uint8_t *buf,
                                                      size_t cap, size_t *len);

/* Validate and decode an FC 0F response PDU. Checks that start and quantity are
   echoed back correctly. */
modlet_err_t modlet_client_write_multiple_coils_validate(const modlet_pdu_t *response,
                                                         uint16_t expected_start,
                                                         uint16_t expected_quantity);

/* Build an FC 10 (write multiple registers) request PDU. */
modlet_err_t modlet_client_write_multiple_registers_build(uint16_t start, uint16_t quantity,
                                                          const uint16_t *values, uint8_t *buf,
                                                          size_t cap, size_t *len);

/* Validate and decode an FC 10 response PDU. Checks that start and quantity are
   echoed back correctly. */
modlet_err_t modlet_client_write_multiple_registers_validate(const modlet_pdu_t *response,
                                                             uint16_t expected_start,
                                                             uint16_t expected_quantity);

/* Build an FC 16 (mask write register) request PDU. */
modlet_err_t modlet_client_mask_write_register_build(uint16_t address, uint16_t and_mask,
                                                     uint16_t or_mask, uint8_t *buf, size_t cap,
                                                     size_t *len);

/* Validate and decode an FC 16 response PDU. Checks that address, AND mask, and
   OR mask are echoed back correctly. */
modlet_err_t modlet_client_mask_write_register_validate(const modlet_pdu_t *response,
                                                        uint16_t expected_address,
                                                        uint16_t expected_and_mask,
                                                        uint16_t expected_or_mask);

/* Build an FC 17 (read/write multiple registers) request PDU. */
modlet_err_t modlet_client_read_write_registers_build(uint16_t read_start, uint16_t read_quantity,
                                                      uint16_t write_start, uint16_t write_quantity,
                                                      const uint16_t *values, uint8_t *buf,
                                                      size_t cap, size_t *len);

/* Validate and decode an FC 17 response PDU. Checks that read quantity matches
   and decodes the read register values. */
modlet_err_t modlet_client_read_write_registers_validate(const modlet_pdu_t *response,
                                                         uint16_t expected_read_quantity,
                                                         uint16_t *registers, size_t cap);
#endif

#if MODLET_ENABLE_RTU
/* CRC-16/MODBUS over data. The CRC is sent low byte first on the wire. */
uint16_t modlet_crc16(const uint8_t *data, size_t len);

/* CRC-16/MODBUS using the bitwise (no-table) implementation. Always
   available regardless of MODLET_CRC_MODE. */
uint16_t modlet_crc16_bitwise(const uint8_t *data, size_t len);

/* CRC-16/MODBUS using the nibble-table (32-byte table) implementation.
   Always available regardless of MODLET_CRC_MODE. */
uint16_t modlet_crc16_nibble(const uint8_t *data, size_t len);

/* CRC-16/MODBUS using the full-table (512-byte table) implementation.
   Always available regardless of MODLET_CRC_MODE. */
uint16_t modlet_crc16_table(const uint8_t *data, size_t len);
#endif

/* POSIX host ports. These declarations are optional; the core library builds
   and runs without linking them. Port contexts are caller-owned and must be
   zero-initialized before first use. */

#if defined(__unix__) &&                                                                           \
    (MODLET_ENABLE_CLIENT || (MODLET_ENABLE_SERVER && (MODLET_ENABLE_RTU || MODLET_ENABLE_TCP)))
/* Monotonic millisecond clock backed by CLOCK_MONOTONIC. The context is unused. */
uint32_t modlet_posix_clock(void *ctx);
#endif

#if MODLET_ENABLE_RTU && (MODLET_ENABLE_CLIENT || MODLET_ENABLE_SERVER)
/* Serial parity options for the POSIX serial port. */
typedef enum {
    MODLET_SERIAL_PARITY_NONE = 0,
    MODLET_SERIAL_PARITY_EVEN = 1,
    MODLET_SERIAL_PARITY_ODD = 2,
} modlet_serial_parity_t;

/* Serial stop-bit options for the POSIX serial port. */
typedef enum {
    MODLET_SERIAL_STOP_BITS_1 = 1,
    MODLET_SERIAL_STOP_BITS_2 = 2,
} modlet_serial_stop_bits_t;

/* RS-485 direction control mode for the POSIX serial port. NONE (default)
   disables direction control. AUTO uses the Linux TIOCSRS485 ioctl when
   available. MANUAL uses the set_rts callback for GPIO-driven direction
   toggling around transmits. */
typedef enum {
    MODLET_SERIAL_RS485_NONE = 0,
    MODLET_SERIAL_RS485_AUTO = 1,
    MODLET_SERIAL_RS485_MANUAL = 2,
} modlet_serial_rs485_t;

/* Optional callback for manual RS-485 direction control. enable=1 asserts
   the driver-enable pin (transmit mode); enable=0 returns to receive mode. */
typedef void (*modlet_serial_set_rts_fn)(void *ctx, int enable);

/* POSIX serial port configuration. Zero-initialized defaults give 8N1 at the
   requested baud. Modbus serial default is 8E1 (even parity, one stop bit). */
typedef struct modlet_posix_serial_config {
    uint32_t baud;
    modlet_serial_parity_t parity;
    modlet_serial_stop_bits_t stop_bits;
    modlet_serial_rs485_t rs485;
    modlet_serial_set_rts_fn set_rts;
    void *set_rts_ctx;
} modlet_posix_serial_config_t;

/* POSIX serial port. open configures raw mode and non-blocking I/O. baud sets
   the line speed and the RTU 3.5-character frame gap. A read returns at most
   one complete RTU frame once the line has been idle for that gap. config may
   be NULL to use defaults (8N1 at the requested baud). */
typedef struct modlet_posix_serial {
    /* Internal port storage. Callers must not access these fields. */
    int fd;
    int open;
    int overflow;
    uint32_t gap_ms;
    uint32_t last_ms;
    size_t len;
    uint8_t buffer[MODLET_MAX_RTU_ADU];
    modlet_serial_rs485_t rs485;
    modlet_serial_set_rts_fn set_rts;
    void *set_rts_ctx;
} modlet_posix_serial_t;

#if defined(__unix__)
modlet_err_t modlet_posix_serial_open(modlet_posix_serial_t *port, const char *path,
                                      const modlet_posix_serial_config_t *config);
void modlet_posix_serial_close(modlet_posix_serial_t *port);
modlet_transport_t modlet_posix_serial_transport(modlet_posix_serial_t *port);

/* Return the underlying POSIX file descriptor for a serial port, or -1 if the
   port is NULL or not open. Callers can use this with poll()/epoll() instead
   of spinning. */
int modlet_posix_serial_fd(modlet_posix_serial_t *port);
#endif
#endif

#if MODLET_ENABLE_TCP && (MODLET_ENABLE_CLIENT || MODLET_ENABLE_SERVER)
/* POSIX TCP socket. The same type represents a listener and a connection.
   Supports IPv4 and IPv6. Set address_family before listen/connect to select
   AF_INET (IPv4 only), AF_INET6 (IPv6 only), or AF_UNSPEC (dual-stack; try
   IPv6 then IPv4, default). Host strings may be numeric addresses or
   hostnames resolved via getaddrinfo. listen binds to host, or to all
   interfaces when host is null, and accepts port 0 to choose an ephemeral
   port. It reports the bound port through bound_port when that pointer is not
   null. accept and connect block during setup; the resulting transport is
   non-blocking. */
typedef struct modlet_posix_socket {
    /* Address family: AF_INET (IPv4), AF_INET6 (IPv6), or AF_UNSPEC (default,
       dual-stack where supported). Set before calling listen or connect. */
    int address_family;
    /* Connect timeout in milliseconds. Zero (default) means blocking connect
       with no application-level timeout. Set before calling
       modlet_posix_tcp_connect. */
    uint32_t connect_timeout_ms;
    /* Internal socket storage. Callers must not access these fields. */
    int fd;
    int open;
} modlet_posix_socket_t;

#if defined(__unix__)
modlet_err_t modlet_posix_tcp_listen(modlet_posix_socket_t *listener, const char *host,
                                     uint16_t port, uint16_t *bound_port);
modlet_err_t modlet_posix_tcp_accept(modlet_posix_socket_t *listener,
                                     modlet_posix_socket_t *connection);
modlet_err_t modlet_posix_tcp_connect(modlet_posix_socket_t *socket, const char *host,
                                      uint16_t port);
void modlet_posix_socket_close(modlet_posix_socket_t *socket);
modlet_transport_t modlet_posix_socket_transport(modlet_posix_socket_t *socket);

/* Return the underlying POSIX file descriptor for a TCP socket, or -1 if the
   socket is NULL or not open. Callers can use this with poll()/epoll()
   instead of spinning. */
int modlet_posix_socket_fd(modlet_posix_socket_t *socket);
#endif
#endif

#endif /* MODLET_MODLET_H */
