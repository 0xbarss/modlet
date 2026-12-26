#include "modlet/types.h"

#include "modlet/modlet.h"

#if MODLET_ENABLE_RTU && !MODLET_ENABLE_TCP
/* RTU-only: tx and rx share a single buffer (tx_rx). The buffer holds the
   outgoing request during SENDING and the incoming response during WAITING.
   Sharing is safe because modlet_client_start resets rx_len to 0 before
   encoding the request, and tx data is no longer needed once fully sent
   (tx_off == tx_len). response.data points into this buffer and is valid
   until the next start/init, which is never called mid-transaction. */
#define CLIENT_TX_PTR(c) ((c)->tx_rx)
#define CLIENT_TX_SIZE(c) (sizeof((c)->tx_rx))
#define CLIENT_RTU_RX_PTR(c) ((c)->tx_rx)
#define CLIENT_RTU_RX_SIZE(c) (sizeof((c)->tx_rx))
#else
#define CLIENT_TX_PTR(c) ((c)->tx)
#define CLIENT_TX_SIZE(c) (sizeof((c)->tx))
#if MODLET_ENABLE_RTU
#define CLIENT_RTU_RX_PTR(c) ((c)->rx.rtu)
#define CLIENT_RTU_RX_SIZE(c) (sizeof((c)->rx.rtu))
#endif
#endif

static modlet_err_t fail(modlet_client_t *client, modlet_err_t status) {
    client->state = MODLET_CLIENT_FAILED;
    client->response.data = NULL;
    client->response.len = 0;
    return status;
}

static modlet_err_t complete(modlet_client_t *client, const modlet_pdu_t *pdu) {
    client->response = *pdu;
    client->state = MODLET_CLIENT_COMPLETE;
    if (pdu->len != 0u && (pdu->data[0] & MODLET_EXCEPTION_FLAG) != 0u) {
        return MODLET_ERR_EXCEPTION;
    }
    return MODLET_OK;
}

static int response_matches_function(uint8_t expected, const modlet_pdu_t *pdu) {
    uint8_t actual;

    if (pdu->len == 0u) {
        return 0;
    }
    actual = pdu->data[0];
    return actual == expected || actual == (uint8_t)(expected | MODLET_EXCEPTION_FLAG);
}

#if MODLET_ENABLE_TCP
static modlet_err_t poll_tcp(modlet_client_t *client) {
    size_t received;
    size_t free;
    size_t i;
    size_t bytes_read; /* total bytes read in this poll_tcp invocation */
    modlet_tcp_adu_t adu;
    modlet_err_t status;

    bytes_read = 0u;

    for (;;) {
        /* Compact unconsumed bytes to the front of the parser buffer so the
           next read can use the full contiguous space at the end. */
        if (client->rx.tcp.start > 0u) {
            size_t remaining = client->rx.tcp.end - client->rx.tcp.start;

            for (i = 0; i < remaining; i++) {
                client->rx.tcp.buffer[i] = client->rx.tcp.buffer[client->rx.tcp.start + i];
            }
            client->rx.tcp.start = 0;
            client->rx.tcp.end = remaining;
        }

        /* Bound the total bytes read per poll_tcp call so that continuous
           non-matching traffic cannot spin the loop indefinitely and starve
           the caller's event loop. Cap the read to the remaining allowance. */
        if (bytes_read >= MODLET_CLIENT_TCP_READ_BOUND) {
            return fail(client, MODLET_ERR_TIMEOUT);
        }
        free = sizeof(client->rx.tcp.buffer) - client->rx.tcp.end;
        if (free == 0u) {
            return fail(client, MODLET_ERR_MALFORMED);
        }
        if (free > MODLET_CLIENT_TCP_READ_BOUND - bytes_read) {
            free = MODLET_CLIENT_TCP_READ_BOUND - bytes_read;
        }

        /* Read directly into the parser buffer instead of a temporary stack
           buffer, so no bytes are lost between reads. */
        received = 0;
        status = client->transport.read(
            client->transport.ctx, client->rx.tcp.buffer + client->rx.tcp.end, free, &received);
        if (status != MODLET_OK) {
            return fail(client, status);
        }
        if (received == 0u) {
            return MODLET_OK;
        }
        bytes_read += received;
        client->rx.tcp.end += received;

        for (;;) {
            status = modlet_tcp_parser_next(&client->rx.tcp, &adu);
            if (status == MODLET_ERR_TRUNCATED) {
                break;
            }
            if (status != MODLET_OK) {
                /*
                 * A framing error (bad protocol ID or malformed length) leaves
                 * the stream desynchronized. Reset the parser so that the next
                 * transaction (started via modlet_client_start after this
                 * failure) begins with a clean parser; a reconnect is required.
                 */
                if (status == MODLET_ERR_PROTOCOL_ID || status == MODLET_ERR_MALFORMED) {
                    modlet_tcp_parser_init(&client->rx.tcp);
                }
                return fail(client, status);
            }
            if (adu.transaction_id == client->transaction_id && adu.unit == client->unit &&
                response_matches_function(client->request_function, &adu.pdu)) {
                return complete(client, &adu.pdu);
            }
        }
    }
}
#endif

#if MODLET_ENABLE_RTU
static int rtu_function_is_broadcast_write(uint8_t function) {
    switch (function) {
    case MODLET_FC_WRITE_SINGLE_COIL:             /* 0x05 */
    case MODLET_FC_WRITE_SINGLE_REGISTER:         /* 0x06 */
    case MODLET_FC_WRITE_MULTIPLE_COILS:          /* 0x0F */
    case MODLET_FC_WRITE_MULTIPLE_REGISTERS:      /* 0x10 */
    case MODLET_FC_WRITE_FILE_RECORD:             /* 0x15 */
    case MODLET_FC_MASK_WRITE_REGISTER:           /* 0x16 */
    case MODLET_FC_READ_WRITE_MULTIPLE_REGISTERS: /* 0x17 */
        return 1;
    default:
        return 0;
    }
}

static modlet_err_t poll_rtu(modlet_client_t *client) {
    modlet_rtu_adu_t adu;
    size_t available = CLIENT_RTU_RX_SIZE(client) - client->rx_len;
    size_t received = 0;
    modlet_err_t status;

    if (available == 0u) {
        return fail(client, MODLET_ERR_MALFORMED);
    }

    status = client->transport.read(
        client->transport.ctx, CLIENT_RTU_RX_PTR(client) + client->rx_len, available, &received);
    if (status != MODLET_OK) {
        return fail(client, status);
    }
    if (received > available) {
        return fail(client, MODLET_ERR_TRANSPORT);
    }
    client->rx_len += received;
    if (client->rx_len == 0u) {
        return MODLET_OK;
    }

    status = modlet_rtu_adu_decode(CLIENT_RTU_RX_PTR(client), client->rx_len, &adu);
    if (status == MODLET_ERR_TRUNCATED) {
        return MODLET_OK;
    }
    if (status != MODLET_OK) {
        return fail(client, status);
    }
    if (adu.unit != client->unit ||
        !response_matches_function(client->request_function, &adu.pdu)) {
        client->rx_len = 0;
        return MODLET_OK;
    }
    return complete(client, &adu.pdu);
}
#endif

modlet_err_t modlet_client_init(modlet_client_t *client, const modlet_client_config_t *config) {
    if (client == NULL || config == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    if (config->transport.write == NULL || config->transport.read == NULL ||
        config->clock == NULL) {
        return MODLET_ERR_INVALID_ARGUMENT;
    }
#if MODLET_ENABLE_RTU && MODLET_ENABLE_TCP
    if (config->framing != MODLET_CLIENT_RTU && config->framing != MODLET_CLIENT_TCP) {
        return MODLET_ERR_INVALID_ARGUMENT;
    }
#elif MODLET_ENABLE_RTU
    if (config->framing != MODLET_CLIENT_RTU) {
        return MODLET_ERR_INVALID_ARGUMENT;
    }
#else
    if (config->framing != MODLET_CLIENT_TCP) {
        return MODLET_ERR_INVALID_ARGUMENT;
    }
#endif
#if MODLET_ENABLE_RTU
    if (config->framing == MODLET_CLIENT_RTU && config->unit > MODLET_MAX_RTU_UNIT) {
        return MODLET_ERR_INVALID_ARGUMENT;
    }
#endif

    client->transport = config->transport;
    client->clock = config->clock;
    client->clock_ctx = config->clock_ctx;
    client->framing = config->framing;
    client->unit = config->unit;
    client->timeout_ms = config->timeout_ms;
    client->started_ms = 0;
    client->transaction_id = 0;
    client->request_function = 0;
    client->state = MODLET_CLIENT_IDLE;
    client->response.data = NULL;
    client->response.len = 0;
    client->tx_len = 0;
    client->tx_off = 0;
    client->rx_len = 0;
#if MODLET_ENABLE_TCP
    modlet_tcp_parser_init(&client->rx.tcp);
#endif
    return MODLET_OK;
}

modlet_err_t modlet_client_start(modlet_client_t *client, uint16_t transaction_id,
                                 const modlet_pdu_t *request) {
    modlet_err_t status;

    if (client == NULL || request == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    if (client->state == MODLET_CLIENT_SENDING || client->state == MODLET_CLIENT_WAITING) {
        return MODLET_ERR_STATE;
    }
    if (request->data == NULL && request->len != 0u) {
        return MODLET_ERR_NULL_POINTER;
    }
    if (request->len == 0u) {
        return MODLET_ERR_TRUNCATED;
    }
    if (request->len > MODLET_MAX_PDU) {
        return MODLET_ERR_MALFORMED;
    }

#if MODLET_ENABLE_RTU
    /*
     * RTU broadcast (unit 0) supports only write function codes. Read function
     * codes cannot produce a response, so reject them up front instead of
     * completing with a misleading empty response.
     */
    if (client->framing == MODLET_CLIENT_RTU && client->unit == 0u &&
        !rtu_function_is_broadcast_write(request->data[0])) {
        return MODLET_ERR_INVALID_ARGUMENT;
    }
#endif

#if MODLET_ENABLE_RTU && MODLET_ENABLE_TCP
    if (client->framing == MODLET_CLIENT_TCP) {
        status = modlet_tcp_adu_encode(transaction_id, client->unit, request, CLIENT_TX_PTR(client),
                                       CLIENT_TX_SIZE(client), &client->tx_len);
    } else {
        status = modlet_rtu_adu_encode(client->unit, request, CLIENT_TX_PTR(client),
                                       CLIENT_TX_SIZE(client), &client->tx_len);
    }
#elif MODLET_ENABLE_TCP
    status = modlet_tcp_adu_encode(transaction_id, client->unit, request, CLIENT_TX_PTR(client),
                                   CLIENT_TX_SIZE(client), &client->tx_len);
#else
    status = modlet_rtu_adu_encode(client->unit, request, CLIENT_TX_PTR(client),
                                   CLIENT_TX_SIZE(client), &client->tx_len);
#endif
    if (status != MODLET_OK) {
        return status;
    }

    client->transaction_id = transaction_id;
    client->request_function = request->data[0];
    client->tx_off = 0;
    client->rx_len = 0;
    client->response.data = NULL;
    client->response.len = 0;
    /*
     * For TCP framing, the parser state (client->rx.tcp) is preserved across
     * transactions so that any coalesced next-frame bytes remain available to
     * the following poll. The parser is (re)initialized by modlet_client_init
     * when a new connection is started and reset after a framing error; it must
     * not be reset here, or buffered bytes from a previous transaction would
     * be discarded.
     */
    client->started_ms = client->clock(client->clock_ctx);
    client->state = MODLET_CLIENT_SENDING;
    return MODLET_OK;
}

modlet_err_t modlet_client_cancel(modlet_client_t *client) {
    if (client == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    if (client->state != MODLET_CLIENT_SENDING && client->state != MODLET_CLIENT_WAITING) {
        return MODLET_ERR_STATE;
    }

    client->response.data = NULL;
    client->response.len = 0;
    client->state = MODLET_CLIENT_CANCELLED;
    return MODLET_OK;
}

modlet_err_t modlet_client_poll(modlet_client_t *client) {
    size_t written;
    size_t remaining;
    modlet_err_t status;

    if (client == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    if (client->state != MODLET_CLIENT_SENDING && client->state != MODLET_CLIENT_WAITING) {
        return MODLET_ERR_STATE;
    }

    if (client->timeout_ms != 0u) {
        uint32_t now = client->clock(client->clock_ctx);
        if ((uint32_t)(now - client->started_ms) >= client->timeout_ms) {
            return fail(client, MODLET_ERR_TIMEOUT);
        }
    }

    if (client->state == MODLET_CLIENT_SENDING) {
        remaining = client->tx_len - client->tx_off;
        written = 0;
        status = client->transport.write(
            client->transport.ctx, CLIENT_TX_PTR(client) + client->tx_off, remaining, &written);
        if (status != MODLET_OK) {
            return fail(client, status);
        }
        if (written > remaining) {
            return fail(client, MODLET_ERR_TRANSPORT);
        }
        client->tx_off += written;
        if (client->tx_off < client->tx_len) {
            return MODLET_OK;
        }
#if MODLET_ENABLE_RTU
        if (client->framing == MODLET_CLIENT_RTU && client->unit == 0u) {
            static const modlet_pdu_t empty_response = {NULL, 0u};

            return complete(client, &empty_response);
        }
#endif
        client->state = MODLET_CLIENT_WAITING;
    }

#if MODLET_ENABLE_RTU && MODLET_ENABLE_TCP
    if (client->framing == MODLET_CLIENT_TCP) {
        return poll_tcp(client);
    }
    return poll_rtu(client);
#elif MODLET_ENABLE_TCP
    return poll_tcp(client);
#else
    return poll_rtu(client);
#endif
}

modlet_client_state_t modlet_client_state(const modlet_client_t *client) {
    if (client == NULL) {
        return MODLET_CLIENT_IDLE;
    }
    return client->state;
}

modlet_err_t modlet_client_response(const modlet_client_t *client, modlet_pdu_t *response) {
    if (client == NULL || response == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    if (client->state != MODLET_CLIENT_COMPLETE) {
        return MODLET_ERR_STATE;
    }

    *response = client->response;
    return MODLET_OK;
}

uint32_t modlet_client_deadline_ms(const modlet_client_t *client, uint32_t now) {
    if (client == NULL || client->timeout_ms == 0u || client->state == MODLET_CLIENT_IDLE) {
        return 0u;
    }
    if ((uint32_t)(now - client->started_ms) >= client->timeout_ms) {
        return 0u;
    }
    return client->timeout_ms - (uint32_t)(now - client->started_ms);
}

#if MODLET_ENABLE_CLIENT
/* --- Typed client request helpers -------------------------------------- */

/* FC 03: Read Holding Registers */
modlet_err_t modlet_client_read_holding_registers_build(uint16_t start, uint16_t quantity,
                                                        uint8_t *buf, size_t cap, size_t *len) {
    modlet_read_registers_request_t request = {MODLET_FC_READ_HOLDING_REGISTERS, start, quantity};

    if (buf == NULL || len == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    return modlet_read_registers_request_encode(&request, buf, cap, len);
}

modlet_err_t modlet_client_read_holding_registers_validate(const modlet_pdu_t *response,
                                                           uint16_t expected_quantity,
                                                           uint16_t *registers, size_t cap) {
    modlet_read_registers_response_t decoded;

    if (response == NULL || registers == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    if (response->len == 0u) {
        return MODLET_ERR_TRUNCATED;
    }
    if ((response->data[0] & MODLET_EXCEPTION_FLAG) != 0u) {
        return MODLET_ERR_EXCEPTION;
    }
    if (modlet_read_registers_response_decode(response->data, response->len, &decoded, registers,
                                              cap) != MODLET_OK) {
        return MODLET_ERR_MALFORMED;
    }
    if (decoded.function != MODLET_FC_READ_HOLDING_REGISTERS) {
        return MODLET_ERR_INVALID_ARGUMENT;
    }
    if (decoded.quantity != expected_quantity) {
        return MODLET_ERR_INVALID_ARGUMENT;
    }
    return MODLET_OK;
}

/* FC 04: Read Input Registers */
modlet_err_t modlet_client_read_input_registers_build(uint16_t start, uint16_t quantity,
                                                      uint8_t *buf, size_t cap, size_t *len) {
    modlet_read_registers_request_t request = {MODLET_FC_READ_INPUT_REGISTERS, start, quantity};

    if (buf == NULL || len == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    return modlet_read_registers_request_encode(&request, buf, cap, len);
}

modlet_err_t modlet_client_read_input_registers_validate(const modlet_pdu_t *response,
                                                         uint16_t expected_quantity,
                                                         uint16_t *registers, size_t cap) {
    modlet_read_registers_response_t decoded;

    if (response == NULL || registers == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    if (response->len == 0u) {
        return MODLET_ERR_TRUNCATED;
    }
    if ((response->data[0] & MODLET_EXCEPTION_FLAG) != 0u) {
        return MODLET_ERR_EXCEPTION;
    }
    if (modlet_read_registers_response_decode(response->data, response->len, &decoded, registers,
                                              cap) != MODLET_OK) {
        return MODLET_ERR_MALFORMED;
    }
    if (decoded.function != MODLET_FC_READ_INPUT_REGISTERS) {
        return MODLET_ERR_INVALID_ARGUMENT;
    }
    if (decoded.quantity != expected_quantity) {
        return MODLET_ERR_INVALID_ARGUMENT;
    }
    return MODLET_OK;
}

/* FC 01: Read Coils */
modlet_err_t modlet_client_read_coils_build(uint16_t start, uint16_t quantity, uint8_t *buf,
                                            size_t cap, size_t *len) {
    modlet_read_bits_request_t request = {MODLET_FC_READ_COILS, start, quantity};

    if (buf == NULL || len == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    return modlet_read_bits_request_encode(&request, buf, cap, len);
}

modlet_err_t modlet_client_read_coils_validate(const modlet_pdu_t *response,
                                               uint16_t expected_quantity, uint8_t *bits,
                                               size_t cap) {
    modlet_read_bits_response_t decoded;

    if (response == NULL || bits == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    if (response->len == 0u) {
        return MODLET_ERR_TRUNCATED;
    }
    if ((response->data[0] & MODLET_EXCEPTION_FLAG) != 0u) {
        return MODLET_ERR_EXCEPTION;
    }
    if (modlet_read_bits_response_decode(response->data, response->len, &decoded, expected_quantity,
                                         bits, cap) != MODLET_OK) {
        return MODLET_ERR_MALFORMED;
    }
    if (decoded.function != MODLET_FC_READ_COILS) {
        return MODLET_ERR_INVALID_ARGUMENT;
    }
    if (decoded.quantity != expected_quantity) {
        return MODLET_ERR_INVALID_ARGUMENT;
    }
    return MODLET_OK;
}

/* FC 02: Read Discrete Inputs */
modlet_err_t modlet_client_read_discrete_inputs_build(uint16_t start, uint16_t quantity,
                                                      uint8_t *buf, size_t cap, size_t *len) {
    modlet_read_bits_request_t request = {MODLET_FC_READ_DISCRETE_INPUTS, start, quantity};

    if (buf == NULL || len == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    return modlet_read_bits_request_encode(&request, buf, cap, len);
}

modlet_err_t modlet_client_read_discrete_inputs_validate(const modlet_pdu_t *response,
                                                         uint16_t expected_quantity, uint8_t *bits,
                                                         size_t cap) {
    modlet_read_bits_response_t decoded;

    if (response == NULL || bits == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    if (response->len == 0u) {
        return MODLET_ERR_TRUNCATED;
    }
    if ((response->data[0] & MODLET_EXCEPTION_FLAG) != 0u) {
        return MODLET_ERR_EXCEPTION;
    }
    if (modlet_read_bits_response_decode(response->data, response->len, &decoded, expected_quantity,
                                         bits, cap) != MODLET_OK) {
        return MODLET_ERR_MALFORMED;
    }
    if (decoded.function != MODLET_FC_READ_DISCRETE_INPUTS) {
        return MODLET_ERR_INVALID_ARGUMENT;
    }
    if (decoded.quantity != expected_quantity) {
        return MODLET_ERR_INVALID_ARGUMENT;
    }
    return MODLET_OK;
}

/* FC 05: Write Single Coil */
modlet_err_t modlet_client_write_single_coil_build(uint16_t address, uint16_t value, uint8_t *buf,
                                                   size_t cap, size_t *len) {
    modlet_write_single_request_t request = {MODLET_FC_WRITE_SINGLE_COIL, address, value};

    if (buf == NULL || len == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    return modlet_write_single_request_encode(&request, buf, cap, len);
}

modlet_err_t modlet_client_write_single_coil_validate(const modlet_pdu_t *response,
                                                      uint16_t expected_address,
                                                      uint16_t expected_value) {
    modlet_write_single_response_t decoded;

    if (response == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    if (response->len == 0u) {
        return MODLET_ERR_TRUNCATED;
    }
    if ((response->data[0] & MODLET_EXCEPTION_FLAG) != 0u) {
        return MODLET_ERR_EXCEPTION;
    }
    if (modlet_write_single_response_decode(response->data, response->len, &decoded) != MODLET_OK) {
        return MODLET_ERR_MALFORMED;
    }
    if (decoded.function != MODLET_FC_WRITE_SINGLE_COIL) {
        return MODLET_ERR_INVALID_ARGUMENT;
    }
    if (decoded.address != expected_address || decoded.value != expected_value) {
        return MODLET_ERR_INVALID_ARGUMENT;
    }
    return MODLET_OK;
}

/* FC 06: Write Single Register */
modlet_err_t modlet_client_write_single_register_build(uint16_t address, uint16_t value,
                                                       uint8_t *buf, size_t cap, size_t *len) {
    modlet_write_single_request_t request = {MODLET_FC_WRITE_SINGLE_REGISTER, address, value};

    if (buf == NULL || len == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    return modlet_write_single_request_encode(&request, buf, cap, len);
}

modlet_err_t modlet_client_write_single_register_validate(const modlet_pdu_t *response,
                                                          uint16_t expected_address,
                                                          uint16_t expected_value) {
    modlet_write_single_response_t decoded;

    if (response == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    if (response->len == 0u) {
        return MODLET_ERR_TRUNCATED;
    }
    if ((response->data[0] & MODLET_EXCEPTION_FLAG) != 0u) {
        return MODLET_ERR_EXCEPTION;
    }
    if (modlet_write_single_response_decode(response->data, response->len, &decoded) != MODLET_OK) {
        return MODLET_ERR_MALFORMED;
    }
    if (decoded.function != MODLET_FC_WRITE_SINGLE_REGISTER) {
        return MODLET_ERR_INVALID_ARGUMENT;
    }
    if (decoded.address != expected_address || decoded.value != expected_value) {
        return MODLET_ERR_INVALID_ARGUMENT;
    }
    return MODLET_OK;
}

/* FC 0F: Write Multiple Coils */
modlet_err_t modlet_client_write_multiple_coils_build(uint16_t start, uint16_t quantity,
                                                      const uint8_t *values, uint8_t *buf,
                                                      size_t cap, size_t *len) {
    modlet_write_multiple_coils_request_t request = {MODLET_FC_WRITE_MULTIPLE_COILS, start,
                                                     quantity, values};

    if (buf == NULL || len == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    return modlet_write_multiple_coils_request_encode(&request, buf, cap, len);
}

modlet_err_t modlet_client_write_multiple_coils_validate(const modlet_pdu_t *response,
                                                         uint16_t expected_start,
                                                         uint16_t expected_quantity) {
    modlet_write_multiple_response_t decoded;

    if (response == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    if (response->len == 0u) {
        return MODLET_ERR_TRUNCATED;
    }
    if ((response->data[0] & MODLET_EXCEPTION_FLAG) != 0u) {
        return MODLET_ERR_EXCEPTION;
    }
    if (modlet_write_multiple_response_decode(response->data, response->len, &decoded) !=
        MODLET_OK) {
        return MODLET_ERR_MALFORMED;
    }
    if (decoded.function != MODLET_FC_WRITE_MULTIPLE_COILS) {
        return MODLET_ERR_INVALID_ARGUMENT;
    }
    if (decoded.start != expected_start || decoded.quantity != expected_quantity) {
        return MODLET_ERR_INVALID_ARGUMENT;
    }
    return MODLET_OK;
}

/* FC 10: Write Multiple Registers */
modlet_err_t modlet_client_write_multiple_registers_build(uint16_t start, uint16_t quantity,
                                                          const uint16_t *values, uint8_t *buf,
                                                          size_t cap, size_t *len) {
    modlet_write_multiple_registers_request_t request = {MODLET_FC_WRITE_MULTIPLE_REGISTERS, start,
                                                         quantity, values};

    if (buf == NULL || len == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    return modlet_write_multiple_registers_request_encode(&request, buf, cap, len);
}

modlet_err_t modlet_client_write_multiple_registers_validate(const modlet_pdu_t *response,
                                                             uint16_t expected_start,
                                                             uint16_t expected_quantity) {
    modlet_write_multiple_response_t decoded;

    if (response == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    if (response->len == 0u) {
        return MODLET_ERR_TRUNCATED;
    }
    if ((response->data[0] & MODLET_EXCEPTION_FLAG) != 0u) {
        return MODLET_ERR_EXCEPTION;
    }
    if (modlet_write_multiple_response_decode(response->data, response->len, &decoded) !=
        MODLET_OK) {
        return MODLET_ERR_MALFORMED;
    }
    if (decoded.function != MODLET_FC_WRITE_MULTIPLE_REGISTERS) {
        return MODLET_ERR_INVALID_ARGUMENT;
    }
    if (decoded.start != expected_start || decoded.quantity != expected_quantity) {
        return MODLET_ERR_INVALID_ARGUMENT;
    }
    return MODLET_OK;
}

/* FC 16: Mask Write Register */
modlet_err_t modlet_client_mask_write_register_build(uint16_t address, uint16_t and_mask,
                                                     uint16_t or_mask, uint8_t *buf, size_t cap,
                                                     size_t *len) {
    modlet_mask_write_register_request_t request = {MODLET_FC_MASK_WRITE_REGISTER, address,
                                                    and_mask, or_mask};

    if (buf == NULL || len == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    return modlet_mask_write_register_request_encode(&request, buf, cap, len);
}

modlet_err_t modlet_client_mask_write_register_validate(const modlet_pdu_t *response,
                                                        uint16_t expected_address,
                                                        uint16_t expected_and_mask,
                                                        uint16_t expected_or_mask) {
    modlet_mask_write_register_response_t decoded;

    if (response == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    if (response->len == 0u) {
        return MODLET_ERR_TRUNCATED;
    }
    if ((response->data[0] & MODLET_EXCEPTION_FLAG) != 0u) {
        return MODLET_ERR_EXCEPTION;
    }
    if (modlet_mask_write_register_response_decode(response->data, response->len, &decoded) !=
        MODLET_OK) {
        return MODLET_ERR_MALFORMED;
    }
    if (decoded.function != MODLET_FC_MASK_WRITE_REGISTER) {
        return MODLET_ERR_INVALID_ARGUMENT;
    }
    if (decoded.address != expected_address || decoded.and_mask != expected_and_mask ||
        decoded.or_mask != expected_or_mask) {
        return MODLET_ERR_INVALID_ARGUMENT;
    }
    return MODLET_OK;
}

/* FC 17: Read/Write Multiple Registers */
modlet_err_t modlet_client_read_write_registers_build(uint16_t read_start, uint16_t read_quantity,
                                                      uint16_t write_start, uint16_t write_quantity,
                                                      const uint16_t *values, uint8_t *buf,
                                                      size_t cap, size_t *len) {
    modlet_read_write_registers_request_t request = {MODLET_FC_READ_WRITE_MULTIPLE_REGISTERS,
                                                     read_start,
                                                     read_quantity,
                                                     write_start,
                                                     write_quantity,
                                                     values};

    if (buf == NULL || len == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    return modlet_read_write_registers_request_encode(&request, buf, cap, len);
}

modlet_err_t modlet_client_read_write_registers_validate(const modlet_pdu_t *response,
                                                         uint16_t expected_read_quantity,
                                                         uint16_t *registers, size_t cap) {
    modlet_read_write_registers_response_t decoded;

    if (response == NULL || registers == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    if (response->len == 0u) {
        return MODLET_ERR_TRUNCATED;
    }
    if ((response->data[0] & MODLET_EXCEPTION_FLAG) != 0u) {
        return MODLET_ERR_EXCEPTION;
    }
    if (modlet_read_write_registers_response_decode(response->data, response->len, &decoded,
                                                    registers, cap) != MODLET_OK) {
        return MODLET_ERR_MALFORMED;
    }
    if (decoded.function != MODLET_FC_READ_WRITE_MULTIPLE_REGISTERS) {
        return MODLET_ERR_INVALID_ARGUMENT;
    }
    if (decoded.quantity != expected_read_quantity) {
        return MODLET_ERR_INVALID_ARGUMENT;
    }
    return MODLET_OK;
}
#endif
