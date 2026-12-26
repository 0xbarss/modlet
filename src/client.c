#include "types.h"

#include "modlet/modlet.h"

#if MODLET_ENABLE_RTU && !MODLET_ENABLE_TCP
/* RTU-only: tx and rx share a single buffer (tx_rx). The buffer holds the
   outgoing request during SENDING and the incoming response during WAITING.
   Sharing is safe because modlet_client_start resets rx_len to 0 before
   encoding the request, and tx data is no longer needed once fully sent
   (tx_off == tx_len). response.data points into this buffer and is valid
   until the next start/init, which is never called mid-transaction. */
# define CLIENT_TX_PTR(c) ((c)->tx_rx)
# define CLIENT_TX_SIZE(c) (sizeof((c)->tx_rx))
# define CLIENT_RTU_RX_PTR(c) ((c)->tx_rx)
# define CLIENT_RTU_RX_SIZE(c) (sizeof((c)->tx_rx))
#else
# define CLIENT_TX_PTR(c) ((c)->tx)
# define CLIENT_TX_SIZE(c) (sizeof((c)->tx))
# if MODLET_ENABLE_RTU
#  define CLIENT_RTU_RX_PTR(c) ((c)->rx.rtu)
#  define CLIENT_RTU_RX_SIZE(c) (sizeof((c)->rx.rtu))
# endif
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

static int response_matches_function(u8 expected, const modlet_pdu_t *pdu) {
    u8 actual;

    if (pdu->len == 0u) {
        return 0;
    }
    actual = pdu->data[0];
    return actual == expected || actual == (u8)(expected | MODLET_EXCEPTION_FLAG);
}

#if MODLET_ENABLE_TCP
static modlet_err_t poll_tcp(modlet_client_t *client) {
    usize received;
    usize free;
    usize i;
    modlet_tcp_adu_t adu;
    modlet_err_t status;

    for (;;) {
        /* Compact unconsumed bytes to the front of the parser buffer so the
           next read can use the full contiguous space at the end. */
        if (client->rx.tcp.start > 0u) {
            usize remaining = client->rx.tcp.end - client->rx.tcp.start;

            for (i = 0; i < remaining; i++) {
                client->rx.tcp.buffer[i] = client->rx.tcp.buffer[client->rx.tcp.start + i];
            }
            client->rx.tcp.start = 0;
            client->rx.tcp.end = remaining;
        }

        free = sizeof(client->rx.tcp.buffer) - client->rx.tcp.end;
        if (free == 0u) {
            return fail(client, MODLET_ERR_MALFORMED);
        }

        /* Read directly into the parser buffer instead of a temporary stack
           buffer, so no bytes are lost between reads. */
        received = 0;
        status = client->transport.read(client->transport.ctx,
                                        client->rx.tcp.buffer + client->rx.tcp.end, free,
                                        &received);
        if (status != MODLET_OK) {
            return fail(client, status);
        }
        if (received == 0u) {
            return MODLET_OK;
        }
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
static int rtu_function_is_broadcast_write(u8 function) {
    switch (function) {
        case MODLET_FC_WRITE_SINGLE_COIL:          /* 0x05 */
        case MODLET_FC_WRITE_SINGLE_REGISTER:      /* 0x06 */
        case MODLET_FC_WRITE_MULTIPLE_COILS:       /* 0x0F */
        case MODLET_FC_WRITE_MULTIPLE_REGISTERS:   /* 0x10 */
        case MODLET_FC_WRITE_FILE_RECORD:          /* 0x15 */
        case MODLET_FC_MASK_WRITE_REGISTER:        /* 0x16 */
        case MODLET_FC_READ_WRITE_MULTIPLE_REGISTERS: /* 0x17 */
            return 1;
        default:
            return 0;
    }
}

static modlet_err_t poll_rtu(modlet_client_t *client) {
    modlet_rtu_adu_t adu;
    usize available = CLIENT_RTU_RX_SIZE(client) - client->rx_len;
    usize received = 0;
    modlet_err_t status;

    if (available == 0u) {
        return fail(client, MODLET_ERR_MALFORMED);
    }

    status = client->transport.read(client->transport.ctx,
                                    CLIENT_RTU_RX_PTR(client) + client->rx_len,
                                    available, &received);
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

modlet_err_t modlet_client_start(modlet_client_t *client, u16 transaction_id,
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
        status = modlet_tcp_adu_encode(transaction_id, client->unit, request,
                                       CLIENT_TX_PTR(client), CLIENT_TX_SIZE(client),
                                       &client->tx_len);
    } else {
        status = modlet_rtu_adu_encode(client->unit, request, CLIENT_TX_PTR(client),
                                       CLIENT_TX_SIZE(client), &client->tx_len);
    }
#elif MODLET_ENABLE_TCP
    status = modlet_tcp_adu_encode(transaction_id, client->unit, request,
                                   CLIENT_TX_PTR(client), CLIENT_TX_SIZE(client),
                                   &client->tx_len);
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
    usize written;
    usize remaining;
    modlet_err_t status;

    if (client == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    if (client->state != MODLET_CLIENT_SENDING && client->state != MODLET_CLIENT_WAITING) {
        return MODLET_ERR_STATE;
    }

    if (client->timeout_ms != 0u) {
        u32 now = client->clock(client->clock_ctx);
        if ((u32)(now - client->started_ms) >= client->timeout_ms) {
            return fail(client, MODLET_ERR_TIMEOUT);
        }
    }

    if (client->state == MODLET_CLIENT_SENDING) {
        remaining = client->tx_len - client->tx_off;
        written = 0;
        status = client->transport.write(client->transport.ctx,
                                         CLIENT_TX_PTR(client) + client->tx_off,
                                         remaining, &written);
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
