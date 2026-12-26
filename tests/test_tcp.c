#include "modlet/modlet.h"
#include "unity.h"

void setUp(void) {}
void tearDown(void) {}

static size_t make_frame(uint16_t transaction_id, uint8_t unit, const uint8_t *pdu, size_t pdu_len,
                         uint8_t *buf, size_t cap) {
    const modlet_pdu_t view = {pdu, pdu_len};
    size_t len = 0;

    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_tcp_adu_encode(transaction_id, unit, &view, buf, cap, &len));
    return len;
}

static void test_encode_and_decode_request_frame(void) {
    const uint8_t pdu[] = {0x03, 0x00, 0x00, 0x00, 0x01};
    const uint8_t expected[] = {0x00, 0x01, 0x00, 0x00, 0x00, 0x06,
                                0x01, 0x03, 0x00, 0x00, 0x00, 0x01};
    modlet_tcp_adu_t adu;
    uint8_t buf[MODLET_MAX_TCP_ADU];
    size_t len;

    len = make_frame(0x0001, 0x01, pdu, sizeof(pdu), buf, sizeof(buf));
    TEST_ASSERT_EQUAL_INT((int)sizeof(expected), (int)len);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, buf, sizeof(expected));

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_tcp_adu_decode(buf, len, &adu));
    TEST_ASSERT_EQUAL_HEX16(0x0001, adu.transaction_id);
    TEST_ASSERT_EQUAL_HEX8(0x01, adu.unit);
    TEST_ASSERT_EQUAL_INT((int)sizeof(pdu), (int)adu.pdu.len);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(pdu, adu.pdu.data, sizeof(pdu));
}

static void test_boundary_frames(void) {
    const uint8_t minimum[] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x00, 0x03};
    modlet_tcp_adu_t adu;
    uint8_t pdu[MODLET_MAX_PDU];
    uint8_t buf[MODLET_MAX_TCP_ADU];
    size_t len;
    size_t i;

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_tcp_adu_decode(minimum, sizeof(minimum), &adu));
    TEST_ASSERT_EQUAL_INT(1, (int)adu.pdu.len);
    TEST_ASSERT_EQUAL_HEX8(0x03, adu.pdu.data[0]);

    for (i = 0; i < sizeof(pdu); i++) {
        pdu[i] = (uint8_t)i;
    }
    len = make_frame(0xBEEF, 0xF7, pdu, sizeof(pdu), buf, sizeof(buf));
    TEST_ASSERT_EQUAL_INT((int)MODLET_MAX_TCP_ADU, (int)len);
    TEST_ASSERT_EQUAL_HEX8(0xFE, buf[5]);

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_tcp_adu_decode(buf, len, &adu));
    TEST_ASSERT_EQUAL_HEX16(0xBEEF, adu.transaction_id);
    TEST_ASSERT_EQUAL_HEX8(0xF7, adu.unit);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(pdu, adu.pdu.data, sizeof(pdu));
}

static void test_adu_rejects_bad_framing(void) {
    uint8_t frame[] = {0x00, 0x01, 0x00, 0x00, 0x00, 0x06, 0x01, 0x03, 0x00, 0x00, 0x00, 0x01};
    uint8_t long_frame[sizeof(frame) + 1u] = {0};
    uint8_t oversized[MODLET_MAX_TCP_ADU + 1u] = {0};
    modlet_tcp_adu_t adu;
    size_t i;

    for (i = 0; i < sizeof(frame); i++) {
        TEST_ASSERT_EQUAL_INT(MODLET_ERR_TRUNCATED, modlet_tcp_adu_decode(frame, i, &adu));
        long_frame[i] = frame[i];
    }
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_MALFORMED,
                          modlet_tcp_adu_decode(long_frame, sizeof(long_frame), &adu));

    frame[3] = 0x01;
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_PROTOCOL_ID,
                          modlet_tcp_adu_decode(frame, sizeof(frame), &adu));
    frame[3] = 0x00;

    frame[5] = 0x00;
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_MALFORMED, modlet_tcp_adu_decode(frame, sizeof(frame), &adu));
    frame[5] = 0x01;
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_MALFORMED, modlet_tcp_adu_decode(frame, sizeof(frame), &adu));
    frame[5] = 0xFF;
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_MALFORMED, modlet_tcp_adu_decode(frame, sizeof(frame), &adu));
    frame[5] = 0xFE;
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_TRUNCATED, modlet_tcp_adu_decode(frame, sizeof(frame), &adu));

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_MALFORMED,
                          modlet_tcp_adu_decode(oversized, sizeof(oversized), &adu));
}

static void test_adu_guards(void) {
    const uint8_t pdu[] = {0x03, 0x00, 0x00, 0x00, 0x01};
    const modlet_pdu_t view = {pdu, sizeof(pdu)};
    const modlet_pdu_t empty = {pdu, 0};
    const modlet_pdu_t oversized = {pdu, MODLET_MAX_PDU + 1u};
    const modlet_pdu_t no_data = {NULL, 1};
    modlet_tcp_adu_t adu = {0};
    uint8_t buf[MODLET_MAX_TCP_ADU];
    size_t len = 0;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_TRUNCATED,
                          modlet_tcp_adu_encode(0x0001, 0x01, &empty, buf, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_MALFORMED,
                          modlet_tcp_adu_encode(0x0001, 0x01, &oversized, buf, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_BUFFER_TOO_SMALL,
                          modlet_tcp_adu_encode(0x0001, 0x01, &view, buf, sizeof(pdu) + 6u, &len));

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_tcp_adu_encode(0x0001, 0x01, NULL, buf, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_tcp_adu_encode(0x0001, 0x01, &view, NULL, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_tcp_adu_encode(0x0001, 0x01, &view, buf, sizeof(buf), NULL));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_tcp_adu_encode(0x0001, 0x01, &no_data, buf, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER, modlet_tcp_adu_decode(NULL, sizeof(buf), &adu));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER, modlet_tcp_adu_decode(buf, sizeof(buf), NULL));
}

static void test_parser_feed_one_byte_at_a_time(void) {
    const uint8_t pdu[] = {0x04, 0x00, 0x00, 0x00, 0x02};
    modlet_tcp_parser_t parser;
    modlet_tcp_adu_t adu;
    uint8_t frame[MODLET_MAX_TCP_ADU];
    size_t frame_len;
    size_t consumed;
    size_t i;
    modlet_err_t err;

    frame_len = make_frame(0x0102, 0x22, pdu, sizeof(pdu), frame, sizeof(frame));
    modlet_tcp_parser_init(&parser);

    for (i = 0; i < frame_len; i++) {
        TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_tcp_parser_feed(&parser, frame + i, 1u, &consumed));
        TEST_ASSERT_EQUAL_INT(1, (int)consumed);
        err = modlet_tcp_parser_next(&parser, &adu);
        if (i + 1u < frame_len) {
            TEST_ASSERT_EQUAL_INT(MODLET_ERR_TRUNCATED, err);
        } else {
            TEST_ASSERT_EQUAL_INT(MODLET_OK, err);
        }
    }

    TEST_ASSERT_EQUAL_HEX16(0x0102, adu.transaction_id);
    TEST_ASSERT_EQUAL_HEX8(0x22, adu.unit);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(pdu, adu.pdu.data, sizeof(pdu));
}

static void test_parser_handles_coalesced_frames(void) {
    const uint8_t pdu_one[] = {0x03, 0x00, 0x00, 0x00, 0x01};
    const uint8_t pdu_two[] = {0x04, 0x00, 0x00, 0x00, 0x02};
    modlet_tcp_parser_t parser;
    modlet_tcp_adu_t adu;
    uint8_t stream[2u * MODLET_MAX_TCP_ADU];
    size_t first;
    size_t second;
    size_t consumed;

    first = make_frame(0x0102, 0x01, pdu_one, sizeof(pdu_one), stream, sizeof(stream));
    second =
        make_frame(0x0304, 0x02, pdu_two, sizeof(pdu_two), stream + first, sizeof(stream) - first);

    modlet_tcp_parser_init(&parser);
    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_tcp_parser_feed(&parser, stream, first + second, &consumed));
    TEST_ASSERT_EQUAL_INT((int)(first + second), (int)consumed);

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_tcp_parser_next(&parser, &adu));
    TEST_ASSERT_EQUAL_HEX16(0x0102, adu.transaction_id);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(pdu_one, adu.pdu.data, sizeof(pdu_one));

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_tcp_parser_next(&parser, &adu));
    TEST_ASSERT_EQUAL_HEX16(0x0304, adu.transaction_id);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(pdu_two, adu.pdu.data, sizeof(pdu_two));

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_TRUNCATED, modlet_tcp_parser_next(&parser, &adu));
}

static void test_parser_handles_input_larger_than_buffer(void) {
    uint8_t pdu[MODLET_MAX_PDU];
    modlet_tcp_parser_t parser;
    modlet_tcp_adu_t adu;
    uint8_t chunk[MODLET_MAX_TCP_ADU + 1u];
    size_t len;
    size_t consumed;
    size_t i;

    for (i = 0; i < sizeof(pdu); i++) {
        pdu[i] = (uint8_t)i;
    }
    len = make_frame(0x1111, 0x01, pdu, sizeof(pdu), chunk, sizeof(chunk));
    TEST_ASSERT_EQUAL_INT((int)MODLET_MAX_TCP_ADU, (int)len);
    chunk[len] = 0xAA;

    modlet_tcp_parser_init(&parser);
    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_tcp_parser_feed(&parser, chunk, sizeof(chunk), &consumed));
    TEST_ASSERT_EQUAL_INT((int)MODLET_MAX_TCP_ADU, (int)consumed);
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_tcp_parser_next(&parser, &adu));
    TEST_ASSERT_EQUAL_HEX16(0x1111, adu.transaction_id);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(pdu, adu.pdu.data, sizeof(pdu));

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_tcp_parser_feed(&parser, chunk + len, 1u, &consumed));
    TEST_ASSERT_EQUAL_INT(1, (int)consumed);
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_TRUNCATED, modlet_tcp_parser_next(&parser, &adu));
}

static void test_parser_rejects_bad_framing(void) {
    const uint8_t pdu[] = {0x03, 0x00, 0x00, 0x00, 0x01};
    modlet_tcp_parser_t parser;
    modlet_tcp_adu_t adu;
    uint8_t frame[MODLET_MAX_TCP_ADU];
    size_t frame_len;
    size_t consumed;

    frame_len = make_frame(0x0001, 0x01, pdu, sizeof(pdu), frame, sizeof(frame));

    frame[3] = 0x01;
    modlet_tcp_parser_init(&parser);
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_tcp_parser_feed(&parser, frame, frame_len, &consumed));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_PROTOCOL_ID, modlet_tcp_parser_next(&parser, &adu));

    frame[3] = 0x00;
    frame[5] = 0x00;
    modlet_tcp_parser_init(&parser);
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_tcp_parser_feed(&parser, frame, frame_len, &consumed));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_MALFORMED, modlet_tcp_parser_next(&parser, &adu));

    frame[5] = 0xFF;
    modlet_tcp_parser_init(&parser);
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_tcp_parser_feed(&parser, frame, frame_len, &consumed));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_MALFORMED, modlet_tcp_parser_next(&parser, &adu));
}

static void test_parser_recovers_after_reinitialization(void) {
    const uint8_t pdu[] = {0x03, 0x00, 0x02, 0x00, 0x01};
    modlet_tcp_parser_t parser;
    modlet_tcp_adu_t adu;
    uint8_t frame[MODLET_MAX_TCP_ADU];
    size_t frame_len;
    size_t consumed;

    frame_len = make_frame(0x0001, 0x01, pdu, sizeof(pdu), frame, sizeof(frame));
    frame[3] = 0x01;
    modlet_tcp_parser_init(&parser);
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_tcp_parser_feed(&parser, frame, frame_len, &consumed));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_PROTOCOL_ID, modlet_tcp_parser_next(&parser, &adu));

    frame[3] = 0x00;
    modlet_tcp_parser_init(&parser);
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_tcp_parser_feed(&parser, frame, frame_len, &consumed));
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_tcp_parser_next(&parser, &adu));
    TEST_ASSERT_EQUAL_HEX16(0x0001, adu.transaction_id);
    TEST_ASSERT_EQUAL_HEX8(0x01, adu.unit);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(pdu, adu.pdu.data, sizeof(pdu));
}

static void test_parser_guards(void) {
    const uint8_t frame[] = {0x00, 0x01, 0x00, 0x00, 0x00, 0x06,
                             0x01, 0x03, 0x00, 0x00, 0x00, 0x01};
    modlet_tcp_parser_t parser;
    modlet_tcp_adu_t adu = {0};
    size_t consumed = 99;

    modlet_tcp_parser_init(NULL);
    modlet_tcp_parser_init(&parser);

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_tcp_parser_feed(NULL, frame, sizeof(frame), &consumed));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_tcp_parser_feed(&parser, frame, sizeof(frame), NULL));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_tcp_parser_feed(&parser, NULL, sizeof(frame), &consumed));
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_tcp_parser_feed(&parser, NULL, 0, &consumed));
    TEST_ASSERT_EQUAL_INT(0, (int)consumed);

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_TRUNCATED, modlet_tcp_parser_next(&parser, &adu));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER, modlet_tcp_parser_next(NULL, &adu));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER, modlet_tcp_parser_next(&parser, NULL));
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_encode_and_decode_request_frame);
    RUN_TEST(test_boundary_frames);
    RUN_TEST(test_adu_rejects_bad_framing);
    RUN_TEST(test_adu_guards);
    RUN_TEST(test_parser_feed_one_byte_at_a_time);
    RUN_TEST(test_parser_handles_coalesced_frames);
    RUN_TEST(test_parser_handles_input_larger_than_buffer);
    RUN_TEST(test_parser_rejects_bad_framing);
    RUN_TEST(test_parser_recovers_after_reinitialization);
    RUN_TEST(test_parser_guards);
    return UNITY_END();
}
