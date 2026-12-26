#include "modlet/modlet.h"
#include "unity.h"

void setUp(void) {}
void tearDown(void) {}

#define FAKE_CAP 2048u

typedef struct fake {
    uint8_t rx[FAKE_CAP];
    size_t rx_len;
    size_t rx_pos;
    size_t read_limit;
    modlet_err_t read_status;
    uint8_t tx[FAKE_CAP];
    size_t tx_len;
    size_t write_limit;
    modlet_err_t write_status;
    uint32_t now;
} fake_t;

static modlet_err_t fake_write(void *ctx, const uint8_t *data, size_t len, size_t *written) {
    fake_t *fake = (fake_t *)ctx;
    size_t count = len;
    size_t i;

    *written = 0;
    if (fake->write_status != MODLET_OK) {
        return fake->write_status;
    }
    if (fake->write_limit != 0u && count > fake->write_limit) {
        count = fake->write_limit;
    }
    if (fake->tx_len + count > sizeof(fake->tx)) {
        return MODLET_ERR_BUFFER_TOO_SMALL;
    }
    for (i = 0; i < count; i++) {
        fake->tx[fake->tx_len + i] = data[i];
    }
    fake->tx_len += count;
    *written = count;
    return MODLET_OK;
}

static modlet_err_t fake_read(void *ctx, uint8_t *data, size_t cap, size_t *received) {
    fake_t *fake = (fake_t *)ctx;
    size_t count = fake->rx_len - fake->rx_pos;
    size_t i;

    *received = 0;
    if (fake->read_status != MODLET_OK) {
        return fake->read_status;
    }
    if (count > cap) {
        count = cap;
    }
    if (fake->read_limit != 0u && count > fake->read_limit) {
        count = fake->read_limit;
    }
    for (i = 0; i < count; i++) {
        data[i] = fake->rx[fake->rx_pos + i];
    }
    fake->rx_pos += count;
    *received = count;
    return MODLET_OK;
}

static uint32_t fake_clock(void *ctx) {
    return ((fake_t *)ctx)->now;
}

static void fake_append(fake_t *fake, const uint8_t *data, size_t len) {
    size_t i;

    TEST_ASSERT_TRUE(fake->rx_len + len <= sizeof(fake->rx));
    for (i = 0; i < len; i++) {
        fake->rx[fake->rx_len + i] = data[i];
    }
    fake->rx_len += len;
}

static void init_client(modlet_client_t *client, fake_t *fake, modlet_client_framing_t framing,
                        uint8_t unit, uint32_t timeout_ms) {
    modlet_client_config_t config;

    config.transport.ctx = fake;
    config.transport.write = fake_write;
    config.transport.read = fake_read;
    config.clock = fake_clock;
    config.clock_ctx = fake;
    config.framing = framing;
    config.unit = unit;
    config.timeout_ms = timeout_ms;
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_init(client, &config));
}

#if MODLET_ENABLE_TCP
static size_t make_tcp_frame(uint16_t transaction_id, uint8_t unit, const uint8_t *pdu, size_t pdu_len, uint8_t *buf,
                            size_t cap) {
    const modlet_pdu_t view = {pdu, pdu_len};
    size_t len = 0;

    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_tcp_adu_encode(transaction_id, unit, &view, buf, cap, &len));
    return len;
}
#endif

static size_t make_rtu_frame(uint8_t unit, const uint8_t *pdu, size_t pdu_len, uint8_t *buf, size_t cap) {
    const modlet_pdu_t view = {pdu, pdu_len};
    size_t len = 0;

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_rtu_adu_encode(unit, &view, buf, cap, &len));
    return len;
}

#if MODLET_ENABLE_TCP
static void test_tcp_success(void) {
    const uint8_t request_pdu[] = {0x03, 0x00, 0x10, 0x00, 0x01};
    const uint8_t response_pdu[] = {0x03, 0x02, 0x12, 0x34};
    const modlet_pdu_t request = {request_pdu, sizeof(request_pdu)};
    modlet_client_t client;
    modlet_pdu_t response;
    modlet_tcp_adu_t decoded;
    fake_t fake = {0};
    uint8_t frame[MODLET_MAX_TCP_ADU];
    size_t frame_len;

    frame_len =
        make_tcp_frame(0x1234, 0x11, response_pdu, sizeof(response_pdu), frame, sizeof(frame));
    fake_append(&fake, frame, frame_len);
    init_client(&client, &fake, MODLET_CLIENT_TCP, 0x11, 100u);
    fake.write_limit = 5u;

    TEST_ASSERT_EQUAL_INT(MODLET_CLIENT_IDLE, modlet_client_state(&client));
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_start(&client, 0x1234, &request));
    TEST_ASSERT_EQUAL_INT(MODLET_CLIENT_SENDING, modlet_client_state(&client));

    while (modlet_client_state(&client) == MODLET_CLIENT_SENDING) {
        TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_poll(&client));
    }
    TEST_ASSERT_EQUAL_INT(MODLET_CLIENT_COMPLETE, modlet_client_state(&client));

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_response(&client, &response));
    TEST_ASSERT_EQUAL_INT((int)sizeof(response_pdu), (int)response.len);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(response_pdu, response.data, sizeof(response_pdu));

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_tcp_adu_decode(fake.tx, fake.tx_len, &decoded));
    TEST_ASSERT_EQUAL_HEX16(0x1234, decoded.transaction_id);
    TEST_ASSERT_EQUAL_HEX8(0x11, decoded.unit);
    TEST_ASSERT_EQUAL_INT((int)sizeof(request_pdu), (int)decoded.pdu.len);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(request_pdu, decoded.pdu.data, sizeof(request_pdu));

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_STATE, modlet_client_poll(&client));
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_start(&client, 0x1235, &request));
    TEST_ASSERT_EQUAL_INT(MODLET_CLIENT_SENDING, modlet_client_state(&client));
}
#endif

#if MODLET_ENABLE_TCP
static void test_client_instance_isolation(void) {
    const uint8_t request_pdu[] = {0x03, 0x00, 0x00, 0x00, 0x01};
    const uint8_t first_response_pdu[] = {0x03, 0x02, 0x11, 0x11};
    const uint8_t second_response_pdu[] = {0x03, 0x02, 0x22, 0x22};
    const modlet_pdu_t request = {request_pdu, sizeof(request_pdu)};
    modlet_client_t first_client;
    modlet_client_t second_client;
    modlet_pdu_t first_response;
    modlet_pdu_t second_response;
    fake_t first_fake = {0};
    fake_t second_fake = {0};
    uint8_t frame[MODLET_MAX_TCP_ADU];
    size_t frame_len;

    frame_len = make_tcp_frame(0x1111, 0x01, first_response_pdu, sizeof(first_response_pdu), frame,
                               sizeof(frame));
    fake_append(&first_fake, frame, frame_len);
    frame_len = make_tcp_frame(0x2222, 0x01, second_response_pdu, sizeof(second_response_pdu),
                               frame, sizeof(frame));
    fake_append(&second_fake, frame, frame_len);
    first_fake.write_limit = 2u;
    init_client(&first_client, &first_fake, MODLET_CLIENT_TCP, 0x01, 100u);
    init_client(&second_client, &second_fake, MODLET_CLIENT_TCP, 0x01, 100u);

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_start(&first_client, 0x1111, &request));
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_start(&second_client, 0x2222, &request));
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_poll(&first_client));
    TEST_ASSERT_EQUAL_INT(MODLET_CLIENT_SENDING, modlet_client_state(&first_client));
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_poll(&second_client));
    TEST_ASSERT_EQUAL_INT(MODLET_CLIENT_COMPLETE, modlet_client_state(&second_client));

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_response(&second_client, &second_response));
    TEST_ASSERT_EQUAL_HEX8_ARRAY(second_response_pdu, second_response.data,
                                 sizeof(second_response_pdu));
    while (modlet_client_state(&first_client) == MODLET_CLIENT_SENDING) {
        TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_poll(&first_client));
    }
    TEST_ASSERT_EQUAL_INT(MODLET_CLIENT_COMPLETE, modlet_client_state(&first_client));
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_response(&first_client, &first_response));
    TEST_ASSERT_EQUAL_HEX8_ARRAY(first_response_pdu, first_response.data,
                                 sizeof(first_response_pdu));
    TEST_ASSERT_EQUAL_HEX8_ARRAY(second_response_pdu, second_response.data,
                                 sizeof(second_response_pdu));
}
#endif

#if MODLET_ENABLE_TCP
static void test_tcp_wrong_transaction_id_is_discarded(void) {
    const uint8_t request_pdu[] = {0x03, 0x00, 0x00, 0x00, 0x01};
    const uint8_t wrong_pdu[] = {0x03, 0x02, 0xAA, 0xBB};
    const uint8_t response_pdu[] = {0x03, 0x02, 0x11, 0x22};
    const modlet_pdu_t request = {request_pdu, sizeof(request_pdu)};
    modlet_client_t client;
    modlet_pdu_t response;
    fake_t fake = {0};
    uint8_t frame[MODLET_MAX_TCP_ADU];
    size_t frame_len;

    frame_len = make_tcp_frame(0x2222, 0x11, wrong_pdu, sizeof(wrong_pdu), frame, sizeof(frame));
    fake_append(&fake, frame, frame_len);
    frame_len =
        make_tcp_frame(0x1111, 0x11, response_pdu, sizeof(response_pdu), frame, sizeof(frame));
    fake_append(&fake, frame, frame_len);
    fake.read_limit = 1u;
    init_client(&client, &fake, MODLET_CLIENT_TCP, 0x11, 100u);

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_start(&client, 0x1111, &request));
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_poll(&client));
    TEST_ASSERT_EQUAL_INT(MODLET_CLIENT_COMPLETE, modlet_client_state(&client));

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_response(&client, &response));
    TEST_ASSERT_EQUAL_INT((int)sizeof(response_pdu), (int)response.len);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(response_pdu, response.data, sizeof(response_pdu));
}
#endif

#if MODLET_ENABLE_TCP
static void test_tcp_framing_error_resets_parser_for_next_transaction(void) {
    const uint8_t request_pdu[] = {0x03, 0x00, 0x00, 0x00, 0x01};
    const uint8_t bad_pdu[] = {0x03, 0x02, 0xAA, 0xBB};
    const uint8_t response_pdu[] = {0x03, 0x02, 0x11, 0x22};
    const modlet_pdu_t request = {request_pdu, sizeof(request_pdu)};
    modlet_client_t client;
    modlet_pdu_t response;
    fake_t fake = {0};
    uint8_t frame[MODLET_MAX_TCP_ADU];
    size_t frame_len;

    /* Append a bad frame with a non-zero protocol ID. */
    frame_len = make_tcp_frame(0x0001, 0x01, bad_pdu, sizeof(bad_pdu), frame, sizeof(frame));
    frame[3] = 0x01; /* corrupt protocol ID */
    fake_append(&fake, frame, frame_len);
    init_client(&client, &fake, MODLET_CLIENT_TCP, 0x01, 100u);

    /* Limit the first read to just the bad frame so it is consumed alone. */
    fake.read_limit = frame_len;

    /* First transaction hits the bad frame: framing error, parser is reset. */
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_start(&client, 0x0001, &request));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_PROTOCOL_ID, modlet_client_poll(&client));
    TEST_ASSERT_EQUAL_INT(MODLET_CLIENT_FAILED, modlet_client_state(&client));

    /* Append a valid response frame for the next transaction. */
    frame_len = make_tcp_frame(0x0002, 0x01, response_pdu, sizeof(response_pdu), frame,
                               sizeof(frame));
    fake_append(&fake, frame, frame_len);

    /* Parser was reset by the framing-error path; start a new transaction. */
    fake.read_limit = 0u;
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_start(&client, 0x0002, &request));
    TEST_ASSERT_EQUAL_INT(MODLET_CLIENT_SENDING, modlet_client_state(&client));

    /* Poll completes using the valid second frame. */
    while (modlet_client_state(&client) == MODLET_CLIENT_SENDING ||
           modlet_client_state(&client) == MODLET_CLIENT_WAITING) {
        TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_poll(&client));
    }
    TEST_ASSERT_EQUAL_INT(MODLET_CLIENT_COMPLETE, modlet_client_state(&client));
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_response(&client, &response));
    TEST_ASSERT_EQUAL_INT((int)sizeof(response_pdu), (int)response.len);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(response_pdu, response.data, sizeof(response_pdu));
}
#endif

#if MODLET_ENABLE_TCP
static void test_tcp_exception_response(void) {
    const uint8_t request_pdu[] = {0x03, 0x00, 0x00, 0x00, 0x01};
    const uint8_t exception_pdu[] = {0x83, MODLET_EXC_ILLEGAL_DATA_ADDRESS};
    const modlet_pdu_t request = {request_pdu, sizeof(request_pdu)};
    modlet_client_t client;
    modlet_pdu_t response;
    fake_t fake = {0};
    uint8_t frame[MODLET_MAX_TCP_ADU];
    size_t frame_len;

    frame_len =
        make_tcp_frame(0x0007, 0x01, exception_pdu, sizeof(exception_pdu), frame, sizeof(frame));
    fake_append(&fake, frame, frame_len);
    init_client(&client, &fake, MODLET_CLIENT_TCP, 0x01, 100u);

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_start(&client, 0x0007, &request));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_EXCEPTION, modlet_client_poll(&client));
    TEST_ASSERT_EQUAL_INT(MODLET_CLIENT_COMPLETE, modlet_client_state(&client));
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_response(&client, &response));
    TEST_ASSERT_EQUAL_INT((int)sizeof(exception_pdu), (int)response.len);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(exception_pdu, response.data, sizeof(exception_pdu));
}
#endif

#if MODLET_ENABLE_TCP
static void test_tcp_timeout_and_restart(void) {
    const uint8_t request_pdu[] = {0x03, 0x00, 0x00, 0x00, 0x01};
    const modlet_pdu_t request = {request_pdu, sizeof(request_pdu)};
    modlet_client_t client;
    modlet_pdu_t response;
    fake_t fake = {0};

    init_client(&client, &fake, MODLET_CLIENT_TCP, 0x01, 100u);
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_start(&client, 0x0001, &request));

    fake.now = 99u;
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_poll(&client));
    TEST_ASSERT_EQUAL_INT(MODLET_CLIENT_WAITING, modlet_client_state(&client));

    fake.now = 100u;
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_TIMEOUT, modlet_client_poll(&client));
    TEST_ASSERT_EQUAL_INT(MODLET_CLIENT_FAILED, modlet_client_state(&client));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_STATE, modlet_client_response(&client, &response));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_STATE, modlet_client_poll(&client));

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_start(&client, 0x0002, &request));
    TEST_ASSERT_EQUAL_INT(MODLET_CLIENT_SENDING, modlet_client_state(&client));
}
#endif

#if MODLET_ENABLE_TCP
static void test_timeout_covers_sending_and_wraparound(void) {
    const uint8_t request_pdu[] = {0x03, 0x00, 0x00, 0x00, 0x01};
    const modlet_pdu_t request = {request_pdu, sizeof(request_pdu)};
    modlet_client_t client;
    fake_t fake = {0};

    fake.now = 0xFFFFFFF0u;
    init_client(&client, &fake, MODLET_CLIENT_TCP, 0x01, 20u);
    fake.write_limit = 1u;

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_start(&client, 0x0001, &request));
    fake.now = 0x00000003u;
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_poll(&client));
    TEST_ASSERT_EQUAL_INT(MODLET_CLIENT_SENDING, modlet_client_state(&client));
    TEST_ASSERT_EQUAL_INT(1, (int)fake.tx_len);

    fake.now = 0x00000004u;
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_TIMEOUT, modlet_client_poll(&client));
    TEST_ASSERT_EQUAL_INT(MODLET_CLIENT_FAILED, modlet_client_state(&client));
    TEST_ASSERT_EQUAL_INT(1, (int)fake.tx_len);
}

static void test_zero_timeout_disables_deadline(void) {
    const uint8_t request_pdu[] = {0x03, 0x00, 0x00, 0x00, 0x01};
    const uint8_t response_pdu[] = {0x03, 0x02, 0x12, 0x34};
    const modlet_pdu_t request = {request_pdu, sizeof(request_pdu)};
    modlet_client_t client;
    fake_t fake = {0};
    uint8_t frame[MODLET_MAX_TCP_ADU];
    size_t frame_len;

    init_client(&client, &fake, MODLET_CLIENT_TCP, 0x01, 0u);
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_start(&client, 0x0001, &request));

    fake.now = 0xFFFFFFFFu;
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_poll(&client));
    TEST_ASSERT_EQUAL_INT(MODLET_CLIENT_WAITING, modlet_client_state(&client));

    frame_len =
        make_tcp_frame(0x0001, 0x01, response_pdu, sizeof(response_pdu), frame, sizeof(frame));
    fake_append(&fake, frame, frame_len);
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_poll(&client));
    TEST_ASSERT_EQUAL_INT(MODLET_CLIENT_COMPLETE, modlet_client_state(&client));
}

static void test_cancel_sending_and_waiting_transactions(void) {
    const uint8_t request_pdu[] = {0x03, 0x00, 0x00, 0x00, 0x01};
    const modlet_pdu_t request = {request_pdu, sizeof(request_pdu)};
    modlet_client_t client;
    modlet_pdu_t response;
    fake_t fake = {0};
    size_t sent;

    init_client(&client, &fake, MODLET_CLIENT_TCP, 0x01, 100u);
    fake.write_limit = 1u;
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_start(&client, 0x0001, &request));
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_poll(&client));
    sent = fake.tx_len;

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_cancel(&client));
    TEST_ASSERT_EQUAL_INT(MODLET_CLIENT_CANCELLED, modlet_client_state(&client));
    TEST_ASSERT_EQUAL_INT((int)sent, (int)fake.tx_len);
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_STATE, modlet_client_poll(&client));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_STATE, modlet_client_response(&client, &response));

    fake.write_limit = 0u;
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_start(&client, 0x0002, &request));
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_poll(&client));
    TEST_ASSERT_EQUAL_INT(MODLET_CLIENT_WAITING, modlet_client_state(&client));
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_cancel(&client));
    TEST_ASSERT_EQUAL_INT(MODLET_CLIENT_CANCELLED, modlet_client_state(&client));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_STATE, modlet_client_cancel(&client));
}
#endif

#if MODLET_ENABLE_TCP
static void test_tcp_late_response_is_discarded_after_restart(void) {
    const uint8_t request_pdu[] = {0x03, 0x00, 0x00, 0x00, 0x01};
    const uint8_t late_pdu[] = {0x03, 0x02, 0xAA, 0xBB};
    const uint8_t response_pdu[] = {0x03, 0x02, 0x11, 0x22};
    const modlet_pdu_t request = {request_pdu, sizeof(request_pdu)};
    modlet_client_t client;
    modlet_pdu_t response;
    fake_t fake = {0};
    uint8_t frame[MODLET_MAX_TCP_ADU];
    size_t frame_len;

    init_client(&client, &fake, MODLET_CLIENT_TCP, 0x01, 10u);
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_start(&client, 0x0001, &request));
    fake.now = 10u;
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_TIMEOUT, modlet_client_poll(&client));

    frame_len = make_tcp_frame(0x0001, 0x01, late_pdu, sizeof(late_pdu), frame, sizeof(frame));
    fake_append(&fake, frame, frame_len);
    frame_len =
        make_tcp_frame(0x0002, 0x01, response_pdu, sizeof(response_pdu), frame, sizeof(frame));
    fake_append(&fake, frame, frame_len);

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_start(&client, 0x0002, &request));
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_poll(&client));
    TEST_ASSERT_EQUAL_INT(MODLET_CLIENT_COMPLETE, modlet_client_state(&client));
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_response(&client, &response));
    TEST_ASSERT_EQUAL_HEX8_ARRAY(response_pdu, response.data, sizeof(response_pdu));
}
#endif

static void test_rtu_late_matching_response_can_complete_restart(void) {
    const uint8_t request_pdu[] = {0x03, 0x00, 0x00, 0x00, 0x01};
    const uint8_t late_pdu[] = {0x03, 0x02, 0xAA, 0xBB};
    const modlet_pdu_t request = {request_pdu, sizeof(request_pdu)};
    modlet_client_t client;
    modlet_pdu_t response;
    fake_t fake = {0};
    uint8_t frame[MODLET_MAX_RTU_ADU];
    size_t frame_len;

    init_client(&client, &fake, MODLET_CLIENT_RTU, 0x11, 10u);
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_start(&client, 0x0001, &request));
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_poll(&client));
    fake.now = 10u;
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_TIMEOUT, modlet_client_poll(&client));

    frame_len = make_rtu_frame(0x11, late_pdu, sizeof(late_pdu), frame, sizeof(frame));
    fake_append(&fake, frame, frame_len);
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_start(&client, 0x0002, &request));
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_poll(&client));
    TEST_ASSERT_EQUAL_INT(MODLET_CLIENT_COMPLETE, modlet_client_state(&client));
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_response(&client, &response));
    TEST_ASSERT_EQUAL_HEX8_ARRAY(late_pdu, response.data, sizeof(late_pdu));
}

#if MODLET_ENABLE_TCP
static void test_tcp_bad_protocol_id_fails(void) {
    const uint8_t request_pdu[] = {0x03, 0x00, 0x00, 0x00, 0x01};
    const uint8_t response_pdu[] = {0x03, 0x02, 0x12, 0x34};
    const modlet_pdu_t request = {request_pdu, sizeof(request_pdu)};
    modlet_client_t client;
    fake_t fake = {0};
    uint8_t frame[MODLET_MAX_TCP_ADU];
    size_t frame_len;

    frame_len =
        make_tcp_frame(0x0001, 0x01, response_pdu, sizeof(response_pdu), frame, sizeof(frame));
    frame[3] = 0x01;
    fake_append(&fake, frame, frame_len);
    init_client(&client, &fake, MODLET_CLIENT_TCP, 0x01, 100u);

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_start(&client, 0x0001, &request));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_PROTOCOL_ID, modlet_client_poll(&client));
    TEST_ASSERT_EQUAL_INT(MODLET_CLIENT_FAILED, modlet_client_state(&client));

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_start(&client, 0x0002, &request));
    TEST_ASSERT_EQUAL_INT(MODLET_CLIENT_SENDING, modlet_client_state(&client));
}
#endif

static void test_rtu_success(void) {
    const uint8_t request_pdu[] = {0x03, 0x00, 0x00, 0x00, 0x01};
    const uint8_t response_pdu[] = {0x03, 0x02, 0xAB, 0xCD};
    const modlet_pdu_t request = {request_pdu, sizeof(request_pdu)};
    modlet_client_t client;
    modlet_pdu_t response;
    modlet_rtu_adu_t decoded;
    fake_t fake = {0};
    uint8_t frame[MODLET_MAX_RTU_ADU];
    size_t frame_len;

    frame_len = make_rtu_frame(0x11, response_pdu, sizeof(response_pdu), frame, sizeof(frame));
    fake_append(&fake, frame, frame_len);
    init_client(&client, &fake, MODLET_CLIENT_RTU, 0x11, 100u);

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_start(&client, 0u, &request));
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_poll(&client));
    TEST_ASSERT_EQUAL_INT(MODLET_CLIENT_COMPLETE, modlet_client_state(&client));

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_response(&client, &response));
    TEST_ASSERT_EQUAL_INT((int)sizeof(response_pdu), (int)response.len);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(response_pdu, response.data, sizeof(response_pdu));

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_rtu_adu_decode(fake.tx, fake.tx_len, &decoded));
    TEST_ASSERT_EQUAL_HEX8(0x11, decoded.unit);
    TEST_ASSERT_EQUAL_INT((int)sizeof(request_pdu), (int)decoded.pdu.len);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(request_pdu, decoded.pdu.data, sizeof(request_pdu));
}

static void test_rtu_wrong_unit_is_ignored(void) {
    const uint8_t request_pdu[] = {0x03, 0x00, 0x00, 0x00, 0x01};
    const uint8_t response_pdu[] = {0x03, 0x02, 0x55, 0x66};
    const modlet_pdu_t request = {request_pdu, sizeof(request_pdu)};
    modlet_client_t client;
    modlet_pdu_t response;
    fake_t fake = {0};
    uint8_t wrong[MODLET_MAX_RTU_ADU];
    uint8_t right[MODLET_MAX_RTU_ADU];
    size_t wrong_len;
    size_t right_len;

    wrong_len = make_rtu_frame(0x22, response_pdu, sizeof(response_pdu), wrong, sizeof(wrong));
    right_len = make_rtu_frame(0x11, response_pdu, sizeof(response_pdu), right, sizeof(right));
    fake_append(&fake, wrong, wrong_len);
    fake_append(&fake, right, right_len);
    fake.read_limit = wrong_len;
    init_client(&client, &fake, MODLET_CLIENT_RTU, 0x11, 100u);

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_start(&client, 0u, &request));
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_poll(&client));
    TEST_ASSERT_EQUAL_INT(MODLET_CLIENT_WAITING, modlet_client_state(&client));

    fake.read_limit = right_len;
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_poll(&client));
    TEST_ASSERT_EQUAL_INT(MODLET_CLIENT_COMPLETE, modlet_client_state(&client));
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_response(&client, &response));
    TEST_ASSERT_EQUAL_HEX8_ARRAY(response_pdu, response.data, sizeof(response_pdu));
}

static void test_rtu_bad_crc_fails(void) {
    const uint8_t request_pdu[] = {0x03, 0x00, 0x00, 0x00, 0x01};
    const uint8_t response_pdu[] = {0x03, 0x02, 0xAB, 0xCD};
    const modlet_pdu_t request = {request_pdu, sizeof(request_pdu)};
    modlet_client_t client;
    fake_t fake = {0};
    uint8_t frame[MODLET_MAX_RTU_ADU];
    size_t frame_len;

    frame_len = make_rtu_frame(0x11, response_pdu, sizeof(response_pdu), frame, sizeof(frame));
    frame[frame_len - 1u] ^= 0xFFu;
    fake_append(&fake, frame, frame_len);
    init_client(&client, &fake, MODLET_CLIENT_RTU, 0x11, 100u);

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_start(&client, 0u, &request));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_CRC, modlet_client_poll(&client));
    TEST_ASSERT_EQUAL_INT(MODLET_CLIENT_FAILED, modlet_client_state(&client));
}

#if MODLET_ENABLE_TCP
static void test_tcp_wrong_unit_and_function_are_discarded(void) {
    const uint8_t request_pdu[] = {0x03, 0x00, 0x00, 0x00, 0x01};
    const uint8_t wrong_unit_pdu[] = {0x03, 0x02, 0xAA, 0xBB};
    const uint8_t wrong_func_pdu[] = {0x04, 0x02, 0xCC, 0xDD};
    const uint8_t wrong_exc_pdu[] = {0x84, MODLET_EXC_ILLEGAL_DATA_ADDRESS};
    const uint8_t response_pdu[] = {0x03, 0x02, 0x11, 0x22};
    const modlet_pdu_t request = {request_pdu, sizeof(request_pdu)};
    modlet_client_t client;
    modlet_pdu_t response;
    fake_t fake = {0};
    uint8_t frame[MODLET_MAX_TCP_ADU];
    size_t frame_len;

    frame_len =
        make_tcp_frame(0x1111, 0x22, wrong_unit_pdu, sizeof(wrong_unit_pdu), frame, sizeof(frame));
    fake_append(&fake, frame, frame_len);
    frame_len =
        make_tcp_frame(0x1111, 0x11, wrong_func_pdu, sizeof(wrong_func_pdu), frame, sizeof(frame));
    fake_append(&fake, frame, frame_len);
    frame_len =
        make_tcp_frame(0x1111, 0x11, wrong_exc_pdu, sizeof(wrong_exc_pdu), frame, sizeof(frame));
    fake_append(&fake, frame, frame_len);
    frame_len =
        make_tcp_frame(0x1111, 0x11, response_pdu, sizeof(response_pdu), frame, sizeof(frame));
    fake_append(&fake, frame, frame_len);
    init_client(&client, &fake, MODLET_CLIENT_TCP, 0x11, 100u);

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_start(&client, 0x1111, &request));
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_poll(&client));
    TEST_ASSERT_EQUAL_INT(MODLET_CLIENT_COMPLETE, modlet_client_state(&client));
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_response(&client, &response));
    TEST_ASSERT_EQUAL_INT((int)sizeof(response_pdu), (int)response.len);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(response_pdu, response.data, sizeof(response_pdu));
}
#endif

#if MODLET_ENABLE_TCP
static void test_tcp_continuous_non_matching_traffic_hits_read_bound(void) {
    const uint8_t request_pdu[] = {0x03, 0x00, 0x00, 0x00, 0x01};
    const uint8_t response_pdu[] = {0x03, 0x02, 0x11, 0x22};
    const modlet_pdu_t request = {request_pdu, sizeof(request_pdu)};
    modlet_client_t client;
    modlet_pdu_t response;
    fake_t fake = {0};
    uint8_t frame[MODLET_MAX_TCP_ADU];
    size_t frame_len;
    size_t i;

    /* Build a valid frame whose transaction ID never matches the client's, so
       every parsed ADU is discarded and poll_tcp keeps reading until the read
       bound is reached. */
    frame_len =
        make_tcp_frame(0x9999, 0x11, response_pdu, sizeof(response_pdu), frame, sizeof(frame));

    /* 100 frames of 11 bytes = 1100 bytes > MODLET_CLIENT_TCP_READ_BOUND (1040). */
    for (i = 0; i < 100u; i++) {
        TEST_ASSERT_TRUE(fake.rx_len + frame_len <= sizeof(fake.rx));
        fake_append(&fake, frame, frame_len);
    }
    init_client(&client, &fake, MODLET_CLIENT_TCP, 0x11, 0u);

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_start(&client, 0x1111, &request));
    /* Continuous non-matching traffic is bounded: poll_tcp stops reading and
       reports the limit as a timeout instead of spinning indefinitely. */
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_TIMEOUT, modlet_client_poll(&client));
    TEST_ASSERT_EQUAL_INT(MODLET_CLIENT_FAILED, modlet_client_state(&client));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_STATE, modlet_client_response(&client, &response));
}
#endif

static void test_rtu_wrong_function_is_ignored(void) {
    const uint8_t request_pdu[] = {0x03, 0x00, 0x00, 0x00, 0x01};
    const uint8_t wrong_pdu[] = {0x04, 0x02, 0xAA, 0xBB};
    const uint8_t response_pdu[] = {0x03, 0x02, 0x55, 0x66};
    const modlet_pdu_t request = {request_pdu, sizeof(request_pdu)};
    modlet_client_t client;
    modlet_pdu_t response;
    fake_t fake = {0};
    uint8_t wrong[MODLET_MAX_RTU_ADU];
    uint8_t right[MODLET_MAX_RTU_ADU];
    size_t wrong_len;
    size_t right_len;

    wrong_len = make_rtu_frame(0x11, wrong_pdu, sizeof(wrong_pdu), wrong, sizeof(wrong));
    right_len = make_rtu_frame(0x11, response_pdu, sizeof(response_pdu), right, sizeof(right));
    fake_append(&fake, wrong, wrong_len);
    fake_append(&fake, right, right_len);
    fake.read_limit = wrong_len;
    init_client(&client, &fake, MODLET_CLIENT_RTU, 0x11, 100u);

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_start(&client, 0u, &request));
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_poll(&client));
    TEST_ASSERT_EQUAL_INT(MODLET_CLIENT_WAITING, modlet_client_state(&client));

    fake.read_limit = right_len;
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_poll(&client));
    TEST_ASSERT_EQUAL_INT(MODLET_CLIENT_COMPLETE, modlet_client_state(&client));
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_response(&client, &response));
    TEST_ASSERT_EQUAL_HEX8_ARRAY(response_pdu, response.data, sizeof(response_pdu));
}

static void test_rtu_broadcast_completes_after_send(void) {
    const uint8_t request_pdu[] = {0x06, 0x00, 0x01, 0x12, 0x34};
    const modlet_pdu_t request = {request_pdu, sizeof(request_pdu)};
    modlet_client_t client;
    modlet_pdu_t response;
    modlet_rtu_adu_t decoded;
    fake_t fake = {0};

    init_client(&client, &fake, MODLET_CLIENT_RTU, 0u, 100u);
    fake.write_limit = 4u;

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_start(&client, 0u, &request));
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_poll(&client));
    TEST_ASSERT_EQUAL_INT(MODLET_CLIENT_SENDING, modlet_client_state(&client));

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_poll(&client));
    TEST_ASSERT_EQUAL_INT(MODLET_CLIENT_COMPLETE, modlet_client_state(&client));

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_response(&client, &response));
    TEST_ASSERT_NULL(response.data);
    TEST_ASSERT_EQUAL_INT(0, (int)response.len);

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_rtu_adu_decode(fake.tx, fake.tx_len, &decoded));
    TEST_ASSERT_EQUAL_HEX8(0u, decoded.unit);
    TEST_ASSERT_EQUAL_INT((int)sizeof(request_pdu), (int)decoded.pdu.len);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(request_pdu, decoded.pdu.data, sizeof(request_pdu));
}

static void test_rtu_broadcast_read_rejected(void) {
    const uint8_t request_pdu[] = {0x03, 0x00, 0x00, 0x00, 0x01};
    const modlet_pdu_t request = {request_pdu, sizeof(request_pdu)};
    modlet_client_t client;
    fake_t fake = {0};

    init_client(&client, &fake, MODLET_CLIENT_RTU, 0u, 100u);

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_INVALID_ARGUMENT,
                          modlet_client_start(&client, 0u, &request));
    TEST_ASSERT_EQUAL_INT(MODLET_CLIENT_IDLE, modlet_client_state(&client));
}

#if MODLET_ENABLE_TCP && MODLET_ENABLE_RTU
#if MODLET_ENABLE_CLIENT
static void test_typed_read_holding_registers_build_and_validate(void) {
    uint8_t req_buf[8];
    size_t req_len = 0;
    uint8_t resp_pdu[] = {0x03, 0x04, 0x12, 0x34, 0xAB, 0xCD};
    const modlet_pdu_t response = {resp_pdu, sizeof(resp_pdu)};
    uint16_t registers[4];

    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_client_read_holding_registers_build(0x0010u, 2u,
                                                                      req_buf, sizeof(req_buf), &req_len));
    TEST_ASSERT_EQUAL_INT(5, (int)req_len);
    TEST_ASSERT_EQUAL_HEX8(0x03u, req_buf[0]);
    TEST_ASSERT_EQUAL_HEX8(0x00u, req_buf[1]);
    TEST_ASSERT_EQUAL_HEX8(0x10u, req_buf[2]);
    TEST_ASSERT_EQUAL_HEX8(0x00u, req_buf[3]);
    TEST_ASSERT_EQUAL_HEX8(0x02u, req_buf[4]);

    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_client_read_holding_registers_validate(&response, 2u,
                                                                        registers, 4u));
    TEST_ASSERT_EQUAL_HEX16(0x1234, registers[0]);
    TEST_ASSERT_EQUAL_HEX16(0xABCD, registers[1]);
}

static void test_typed_read_holding_registers_wrong_quantity(void) {
    uint8_t resp_pdu[] = {0x03, 0x02, 0x12, 0x34};
    const modlet_pdu_t response = {resp_pdu, sizeof(resp_pdu)};
    uint16_t registers[4];

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_INVALID_ARGUMENT,
                          modlet_client_read_holding_registers_validate(&response, 3u,
                                                                        registers, 4u));
}

static void test_typed_read_holding_registers_exception(void) {
    uint8_t resp_pdu[] = {0x83, MODLET_EXC_ILLEGAL_DATA_ADDRESS};
    const modlet_pdu_t response = {resp_pdu, sizeof(resp_pdu)};
    uint16_t registers[4];

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_EXCEPTION,
                          modlet_client_read_holding_registers_validate(&response, 1u,
                                                                        registers, 4u));
}

static void test_typed_read_coils_build_and_validate(void) {
    uint8_t req_buf[8];
    size_t req_len = 0;
    uint8_t resp_pdu[] = {0x01, 0x01, 0x05};
    const modlet_pdu_t response = {resp_pdu, sizeof(resp_pdu)};
    uint8_t bits[8];

    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_client_read_coils_build(0x0000u, 8u,
                                                          req_buf, sizeof(req_buf), &req_len));
    TEST_ASSERT_EQUAL_INT(5, (int)req_len);
    TEST_ASSERT_EQUAL_HEX8(0x01u, req_buf[0]);
    TEST_ASSERT_EQUAL_HEX8(0x00u, req_buf[1]);
    TEST_ASSERT_EQUAL_HEX8(0x00u, req_buf[2]);
    TEST_ASSERT_EQUAL_HEX8(0x00u, req_buf[3]);
    TEST_ASSERT_EQUAL_HEX8(0x08u, req_buf[4]);

    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_client_read_coils_validate(&response, 8u, bits, 8u));
    TEST_ASSERT_EQUAL_HEX8(0x05u, bits[0]);
}

static void test_typed_read_coils_wrong_quantity(void) {
    uint8_t resp_pdu[] = {0x01, 0x01, 0x05};
    const modlet_pdu_t response = {resp_pdu, sizeof(resp_pdu)};
    uint8_t bits[8];

    /* Response has byte_count=1 (fits up to 8 coils); expecting 16 needs 2 bytes. */
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_MALFORMED,
                          modlet_client_read_coils_validate(&response, 16u, bits, 8u));
}

static void test_typed_read_coils_exception(void) {
    uint8_t resp_pdu[] = {0x81, MODLET_EXC_ILLEGAL_DATA_ADDRESS};
    const modlet_pdu_t response = {resp_pdu, sizeof(resp_pdu)};
    uint8_t bits[8];

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_EXCEPTION,
                          modlet_client_read_coils_validate(&response, 8u, bits, 8u));
}

static void test_typed_write_single_register_build_and_validate(void) {
    uint8_t req_buf[8];
    size_t req_len = 0;
    uint8_t resp_pdu[] = {0x06, 0x00, 0x20, 0x12, 0x34};
    const modlet_pdu_t response = {resp_pdu, sizeof(resp_pdu)};

    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_client_write_single_register_build(0x0020u, 0x1234u,
                                                                     req_buf, sizeof(req_buf), &req_len));
    TEST_ASSERT_EQUAL_INT(5, (int)req_len);
    TEST_ASSERT_EQUAL_HEX8(0x06u, req_buf[0]);
    TEST_ASSERT_EQUAL_HEX8(0x00u, req_buf[1]);
    TEST_ASSERT_EQUAL_HEX8(0x20u, req_buf[2]);
    TEST_ASSERT_EQUAL_HEX8(0x12u, req_buf[3]);
    TEST_ASSERT_EQUAL_HEX8(0x34u, req_buf[4]);

    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_client_write_single_register_validate(&response, 0x0020u, 0x1234u));
}

static void test_typed_write_single_register_wrong_address(void) {
    uint8_t resp_pdu[] = {0x06, 0x00, 0x20, 0x12, 0x34};
    const modlet_pdu_t response = {resp_pdu, sizeof(resp_pdu)};

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_INVALID_ARGUMENT,
                          modlet_client_write_single_register_validate(&response, 0x0030u, 0x1234u));
}

static void test_typed_write_single_register_wrong_value(void) {
    uint8_t resp_pdu[] = {0x06, 0x00, 0x20, 0x12, 0x34};
    const modlet_pdu_t response = {resp_pdu, sizeof(resp_pdu)};

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_INVALID_ARGUMENT,
                          modlet_client_write_single_register_validate(&response, 0x0020u, 0x5678u));
}

static void test_typed_write_single_register_exception(void) {
    uint8_t resp_pdu[] = {0x86, MODLET_EXC_ILLEGAL_DATA_ADDRESS};
    const modlet_pdu_t response = {resp_pdu, sizeof(resp_pdu)};

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_EXCEPTION,
                          modlet_client_write_single_register_validate(&response, 0x0020u, 0x1234u));
}

static void test_typed_write_multiple_registers_build_and_validate(void) {
    static const uint16_t values[3] = {0x1111u, 0x2222u, 0x3333u};
    uint8_t req_buf[MODLET_MAX_PDU];
    size_t req_len = 0;
    uint8_t resp_pdu[] = {0x10, 0x00, 0x02, 0x00, 0x03};
    const modlet_pdu_t response = {resp_pdu, sizeof(resp_pdu)};

    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_client_write_multiple_registers_build(0x0002u, 3u, values,
                                                                        req_buf, sizeof(req_buf), &req_len));
    TEST_ASSERT_EQUAL_INT(12, (int)req_len);
    TEST_ASSERT_EQUAL_HEX8(0x10u, req_buf[0]);
    TEST_ASSERT_EQUAL_HEX8(0x00u, req_buf[1]);
    TEST_ASSERT_EQUAL_HEX8(0x02u, req_buf[2]);
    TEST_ASSERT_EQUAL_HEX8(0x00u, req_buf[3]);
    TEST_ASSERT_EQUAL_HEX8(0x03u, req_buf[4]);

    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_client_write_multiple_registers_validate(&response, 0x0002u, 3u));
}

static void test_typed_write_multiple_registers_wrong_start(void) {
    uint8_t resp_pdu[] = {0x10, 0x00, 0x02, 0x00, 0x03};
    const modlet_pdu_t response = {resp_pdu, sizeof(resp_pdu)};

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_INVALID_ARGUMENT,
                          modlet_client_write_multiple_registers_validate(&response, 0x0003u, 3u));
}

static void test_typed_write_multiple_registers_exception(void) {
    uint8_t resp_pdu[] = {0x90, MODLET_EXC_ILLEGAL_DATA_ADDRESS};
    const modlet_pdu_t response = {resp_pdu, sizeof(resp_pdu)};

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_EXCEPTION,
                          modlet_client_write_multiple_registers_validate(&response, 0x0002u, 3u));
}

static void test_typed_mask_write_register_build_and_validate(void) {
    uint8_t req_buf[8];
    size_t req_len = 0;
    uint8_t resp_pdu[] = {0x16, 0x00, 0x0A, 0xFF, 0x00, 0x00, 0x56};
    const modlet_pdu_t response = {resp_pdu, sizeof(resp_pdu)};

    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_client_mask_write_register_build(0x000Au, 0xFF00u, 0x0056u,
                                                                   req_buf, sizeof(req_buf), &req_len));
    TEST_ASSERT_EQUAL_INT(7, (int)req_len);
    TEST_ASSERT_EQUAL_HEX8(0x16u, req_buf[0]);
    TEST_ASSERT_EQUAL_HEX8(0x00u, req_buf[1]);
    TEST_ASSERT_EQUAL_HEX8(0x0Au, req_buf[2]);
    TEST_ASSERT_EQUAL_HEX8(0xFFu, req_buf[3]);
    TEST_ASSERT_EQUAL_HEX8(0x00u, req_buf[4]);
    TEST_ASSERT_EQUAL_HEX8(0x00u, req_buf[5]);
    TEST_ASSERT_EQUAL_HEX8(0x56u, req_buf[6]);

    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_client_mask_write_register_validate(&response, 0x000Au, 0xFF00u, 0x0056u));
}

static void test_typed_mask_write_register_wrong_and_mask(void) {
    uint8_t resp_pdu[] = {0x16, 0x00, 0x0A, 0xFF, 0x00, 0x00, 0x56};
    const modlet_pdu_t response = {resp_pdu, sizeof(resp_pdu)};

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_INVALID_ARGUMENT,
                          modlet_client_mask_write_register_validate(&response, 0x000Au, 0x00FFu, 0x0056u));
}

static void test_typed_mask_write_register_exception(void) {
    uint8_t resp_pdu[] = {0x96, MODLET_EXC_ILLEGAL_DATA_ADDRESS};
    const modlet_pdu_t response = {resp_pdu, sizeof(resp_pdu)};

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_EXCEPTION,
                          modlet_client_mask_write_register_validate(&response, 0x000Au, 0xFF00u, 0x0056u));
}

static void test_typed_read_write_registers_build_and_validate(void) {
    static const uint16_t values[2] = {0xAAAAu, 0xBBBBu};
    uint8_t req_buf[MODLET_MAX_PDU];
    size_t req_len = 0;
    uint8_t resp_pdu[] = {0x17, 0x08, 0x11, 0x11, 0x22, 0x22, 0x33, 0x33, 0x44, 0x44};
    const modlet_pdu_t response = {resp_pdu, sizeof(resp_pdu)};
    uint16_t registers[4];

    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_client_read_write_registers_build(0x0000u, 4u, 0x0002u, 2u, values,
                                                                    req_buf, sizeof(req_buf), &req_len));
    TEST_ASSERT_EQUAL_INT(14, (int)req_len);
    TEST_ASSERT_EQUAL_HEX8(0x17u, req_buf[0]);
    TEST_ASSERT_EQUAL_HEX8(0x00u, req_buf[1]);
    TEST_ASSERT_EQUAL_HEX8(0x00u, req_buf[2]);
    TEST_ASSERT_EQUAL_HEX8(0x00u, req_buf[3]);
    TEST_ASSERT_EQUAL_HEX8(0x04u, req_buf[4]);
    TEST_ASSERT_EQUAL_HEX8(0x00u, req_buf[5]);
    TEST_ASSERT_EQUAL_HEX8(0x02u, req_buf[6]);

    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_client_read_write_registers_validate(&response, 4u, registers, 4u));
    TEST_ASSERT_EQUAL_HEX16(0x1111, registers[0]);
    TEST_ASSERT_EQUAL_HEX16(0x2222, registers[1]);
    TEST_ASSERT_EQUAL_HEX16(0x3333, registers[2]);
    TEST_ASSERT_EQUAL_HEX16(0x4444, registers[3]);
}

static void test_typed_read_write_registers_wrong_quantity(void) {
    uint8_t resp_pdu[] = {0x17, 0x02, 0x11, 0x11};
    const modlet_pdu_t response = {resp_pdu, sizeof(resp_pdu)};
    uint16_t registers[4];

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_INVALID_ARGUMENT,
                          modlet_client_read_write_registers_validate(&response, 4u, registers, 4u));
}

static void test_typed_read_write_registers_exception(void) {
    uint8_t resp_pdu[] = {0x97, MODLET_EXC_ILLEGAL_DATA_ADDRESS};
    const modlet_pdu_t response = {resp_pdu, sizeof(resp_pdu)};
    uint16_t registers[4];

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_EXCEPTION,
                          modlet_client_read_write_registers_validate(&response, 4u, registers, 4u));
}

static void test_typed_null_pointer_guards(void) {
    uint8_t buf[8];
    size_t len = 0;
    uint8_t resp_pdu[] = {0x03, 0x02, 0x12, 0x34};
    const modlet_pdu_t response = {resp_pdu, sizeof(resp_pdu)};
    uint16_t registers[4];

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_client_read_holding_registers_build(0u, 1u, NULL, 8u, &len));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_client_read_holding_registers_build(0u, 1u, buf, 8u, NULL));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_client_read_holding_registers_validate(NULL, 1u, registers, 4u));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_client_read_holding_registers_validate(&response, 1u, NULL, 4u));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_client_write_single_register_build(0u, 0u, NULL, 8u, &len));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_client_write_single_register_build(0u, 0u, buf, 8u, NULL));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_client_write_single_register_validate(NULL, 0u, 0u));
}

static void test_client_deadline_ms(void) {
    modlet_client_t client;
    modlet_client_config_t config;
    fake_t fake = {0};

    config.transport.ctx = &fake;
    config.transport.write = fake_write;
    config.transport.read = fake_read;
    config.clock = fake_clock;
    config.clock_ctx = &fake;
    config.framing = MODLET_CLIENT_TCP;
    config.unit = 0x01;
    config.timeout_ms = 100u;

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_init(&client, &config));

    /* No transaction started: started_ms == 0, deadline is 0. */
    TEST_ASSERT_EQUAL_INT(0u, modlet_client_deadline_ms(&client, 0u));

    /* Start a transaction. */
    const uint8_t request_pdu[] = {0x03, 0x00, 0x00, 0x00, 0x01};
    const modlet_pdu_t request = {request_pdu, sizeof(request_pdu)};
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_start(&client, 1u, &request));

    /* Now == started_ms: full timeout remaining. */
    TEST_ASSERT_EQUAL_INT(100u, modlet_client_deadline_ms(&client, client.started_ms));

    /* Now halfway to deadline: 50 ms remaining. */
    TEST_ASSERT_EQUAL_INT(50u, modlet_client_deadline_ms(&client, client.started_ms + 50u));

    /* Now at deadline: 0 ms remaining. */
    TEST_ASSERT_EQUAL_INT(0u, modlet_client_deadline_ms(&client, client.started_ms + 100u));

    /* Now past deadline: 0 ms remaining (clamped). */
    TEST_ASSERT_EQUAL_INT(0u, modlet_client_deadline_ms(&client, client.started_ms + 200u));

    /* NULL client returns 0. */
    TEST_ASSERT_EQUAL_INT(0u, modlet_client_deadline_ms(NULL, 0u));
}

static void test_client_zero_timeout_no_deadline(void) {
    modlet_client_t client;
    modlet_client_config_t config;
    fake_t fake = {0};

    config.transport.ctx = &fake;
    config.transport.write = fake_write;
    config.transport.read = fake_read;
    config.clock = fake_clock;
    config.clock_ctx = &fake;
    config.framing = MODLET_CLIENT_TCP;
    config.unit = 0x01;
    config.timeout_ms = 0u;

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_init(&client, &config));
    TEST_ASSERT_EQUAL_INT(0u, modlet_client_deadline_ms(&client, 1000u));
}

#endif

static void test_guards(void) {
    const uint8_t request_pdu[] = {0x03, 0x00, 0x00, 0x00, 0x01};
    modlet_pdu_t request = {request_pdu, sizeof(request_pdu)};
    modlet_pdu_t response;
    modlet_client_t client;
    modlet_client_config_t config;
    fake_t fake = {0};
    uint8_t oversized[MODLET_MAX_PDU + 1u] = {0};

    config.transport.ctx = &fake;
    config.transport.write = fake_write;
    config.transport.read = fake_read;
    config.clock = fake_clock;
    config.clock_ctx = &fake;
    config.framing = MODLET_CLIENT_TCP;
    config.unit = 0x01;
    config.timeout_ms = 100u;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER, modlet_client_init(NULL, &config));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER, modlet_client_init(&client, NULL));
    TEST_ASSERT_EQUAL_INT(MODLET_CLIENT_IDLE, modlet_client_state(NULL));

    config.transport.write = NULL;
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_INVALID_ARGUMENT, modlet_client_init(&client, &config));
    config.transport.write = fake_write;
    config.clock = NULL;
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_INVALID_ARGUMENT, modlet_client_init(&client, &config));
    config.clock = fake_clock;
    config.framing = (modlet_client_framing_t)2;
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_INVALID_ARGUMENT, modlet_client_init(&client, &config));
    config.framing = MODLET_CLIENT_RTU;
    config.unit = 248u;
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_INVALID_ARGUMENT, modlet_client_init(&client, &config));

    config.framing = MODLET_CLIENT_TCP;
    config.unit = 0x01;
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_init(&client, &config));

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_STATE, modlet_client_poll(&client));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_STATE, modlet_client_response(&client, &response));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER, modlet_client_cancel(NULL));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER, modlet_client_response(NULL, &response));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER, modlet_client_response(&client, NULL));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER, modlet_client_start(NULL, 1u, &request));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER, modlet_client_start(&client, 1u, NULL));

    request.data = NULL;
    request.len = 1u;
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER, modlet_client_start(&client, 1u, &request));
    request.len = 0u;
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_TRUNCATED, modlet_client_start(&client, 1u, &request));
    request.data = oversized;
    request.len = sizeof(oversized);
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_MALFORMED, modlet_client_start(&client, 1u, &request));
    request.data = request_pdu;
    request.len = sizeof(request_pdu);

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_start(&client, 1u, &request));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_STATE, modlet_client_start(&client, 2u, &request));
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_cancel(&client));
}
#endif

int main(void) {
    UNITY_BEGIN();
#if MODLET_ENABLE_TCP
    RUN_TEST(test_tcp_success);
    RUN_TEST(test_client_instance_isolation);
    RUN_TEST(test_tcp_wrong_transaction_id_is_discarded);
    RUN_TEST(test_tcp_wrong_unit_and_function_are_discarded);
    RUN_TEST(test_tcp_continuous_non_matching_traffic_hits_read_bound);
    RUN_TEST(test_tcp_exception_response);
    RUN_TEST(test_tcp_timeout_and_restart);
    RUN_TEST(test_timeout_covers_sending_and_wraparound);
    RUN_TEST(test_zero_timeout_disables_deadline);
    RUN_TEST(test_cancel_sending_and_waiting_transactions);
    RUN_TEST(test_tcp_late_response_is_discarded_after_restart);
    RUN_TEST(test_tcp_bad_protocol_id_fails);
    RUN_TEST(test_tcp_framing_error_resets_parser_for_next_transaction);
#endif
    RUN_TEST(test_rtu_late_matching_response_can_complete_restart);
    RUN_TEST(test_rtu_success);
    RUN_TEST(test_rtu_wrong_unit_is_ignored);
    RUN_TEST(test_rtu_wrong_function_is_ignored);
    RUN_TEST(test_rtu_broadcast_completes_after_send);
    RUN_TEST(test_rtu_broadcast_read_rejected);
    RUN_TEST(test_rtu_bad_crc_fails);
#if MODLET_ENABLE_CLIENT
    RUN_TEST(test_typed_read_holding_registers_build_and_validate);
    RUN_TEST(test_typed_read_holding_registers_wrong_quantity);
    RUN_TEST(test_typed_read_holding_registers_exception);
    RUN_TEST(test_typed_read_coils_build_and_validate);
    RUN_TEST(test_typed_read_coils_wrong_quantity);
    RUN_TEST(test_typed_read_coils_exception);
    RUN_TEST(test_typed_write_single_register_build_and_validate);
    RUN_TEST(test_typed_write_single_register_wrong_address);
    RUN_TEST(test_typed_write_single_register_wrong_value);
    RUN_TEST(test_typed_write_single_register_exception);
    RUN_TEST(test_typed_write_multiple_registers_build_and_validate);
    RUN_TEST(test_typed_write_multiple_registers_wrong_start);
    RUN_TEST(test_typed_write_multiple_registers_exception);
    RUN_TEST(test_typed_mask_write_register_build_and_validate);
    RUN_TEST(test_typed_mask_write_register_wrong_and_mask);
    RUN_TEST(test_typed_mask_write_register_exception);
    RUN_TEST(test_typed_read_write_registers_build_and_validate);
    RUN_TEST(test_typed_read_write_registers_wrong_quantity);
    RUN_TEST(test_typed_read_write_registers_exception);
    RUN_TEST(test_typed_null_pointer_guards);
    RUN_TEST(test_client_deadline_ms);
    RUN_TEST(test_client_zero_timeout_no_deadline);
#endif
#if MODLET_ENABLE_TCP && MODLET_ENABLE_RTU
    RUN_TEST(test_guards);
#endif
    return UNITY_END();
}
