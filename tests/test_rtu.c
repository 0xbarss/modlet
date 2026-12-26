#include "modlet/modlet.h"
#include "unity.h"

void setUp(void) {}
void tearDown(void) {}

static void test_encode_request_frame(void) {
    const uint8_t pdu[] = {0x03, 0x00, 0x00, 0x00, 0x01};
    const uint8_t expected[] = {0x01, 0x03, 0x00, 0x00, 0x00, 0x01, 0x84, 0x0A};
    const modlet_pdu_t view = {pdu, sizeof(pdu)};
    uint8_t buf[MODLET_MAX_RTU_ADU];
    size_t len = 0;

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_rtu_adu_encode(0x01, &view, buf, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT((int)sizeof(expected), (int)len);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, buf, sizeof(expected));
}

static void test_spec_serial_line_vector(void) {
    const uint8_t pdu[] = {0x03, 0x00, 0x6B, 0x00, 0x03};
    const uint8_t expected[] = {0x11, 0x03, 0x00, 0x6B, 0x00, 0x03, 0x76, 0x87};
    const modlet_pdu_t view = {pdu, sizeof(pdu)};
    uint8_t buf[MODLET_MAX_RTU_ADU];
    size_t len = 0;

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_rtu_adu_encode(0x11, &view, buf, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT((int)sizeof(expected), (int)len);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, buf, sizeof(expected));
}

static void test_round_trip_request(void) {
    const uint8_t pdu[] = {0x03, 0x00, 0x00, 0x00, 0x01};
    const uint8_t expected[] = {0x01, 0x03, 0x00, 0x00, 0x00, 0x01, 0x84, 0x0A};
    const modlet_pdu_t view = {pdu, sizeof(pdu)};
    modlet_rtu_adu_t adu;
    uint8_t buf[MODLET_MAX_RTU_ADU];
    size_t len = 0;

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_rtu_adu_encode(0x01, &view, buf, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT((int)sizeof(expected), (int)len);
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_rtu_adu_decode(buf, len, &adu));
    TEST_ASSERT_EQUAL_HEX8(0x01, adu.unit);
    TEST_ASSERT_EQUAL_INT((int)sizeof(pdu), (int)adu.pdu.len);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(pdu, adu.pdu.data, sizeof(pdu));
}

static void test_broadcast_address(void) {
    const uint8_t pdu[] = {0x06, 0x00, 0x01, 0x00, 0x03};
    const uint8_t expected[] = {0x00, 0x06, 0x00, 0x01, 0x00, 0x03, 0x99, 0xDA};
    const modlet_pdu_t view = {pdu, sizeof(pdu)};
    modlet_rtu_adu_t adu;
    uint8_t buf[MODLET_MAX_RTU_ADU];
    size_t len = 0;

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_rtu_adu_encode(0x00, &view, buf, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT((int)sizeof(expected), (int)len);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, buf, sizeof(expected));
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_rtu_adu_decode(buf, len, &adu));
    TEST_ASSERT_EQUAL_HEX8(0x00, adu.unit);
}

static void test_minimum_frame(void) {
    const uint8_t frame[] = {0x01, 0x03, 0x40, 0x21};
    modlet_rtu_adu_t adu;

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_rtu_adu_decode(frame, sizeof(frame), &adu));
    TEST_ASSERT_EQUAL_HEX8(0x01, adu.unit);
    TEST_ASSERT_EQUAL_INT(1, (int)adu.pdu.len);
    TEST_ASSERT_EQUAL_HEX8(0x03, adu.pdu.data[0]);
}

static void test_maximum_frame(void) {
    uint8_t pdu[MODLET_MAX_PDU];
    modlet_pdu_t view;
    modlet_rtu_adu_t adu;
    uint8_t buf[MODLET_MAX_RTU_ADU];
    size_t len = 0;
    size_t i;

    for (i = 0; i < sizeof(pdu); i++) {
        pdu[i] = (uint8_t)i;
    }
    view.data = pdu;
    view.len = sizeof(pdu);

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_rtu_adu_encode(247u, &view, buf, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT((int)MODLET_MAX_RTU_ADU, (int)len);
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_rtu_adu_decode(buf, len, &adu));
    TEST_ASSERT_EQUAL_HEX8(247u, adu.unit);
    TEST_ASSERT_EQUAL_INT((int)sizeof(pdu), (int)adu.pdu.len);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(pdu, adu.pdu.data, sizeof(pdu));
}

static void test_bad_crc_is_rejected(void) {
    uint8_t frame[] = {0x01, 0x03, 0x00, 0x00, 0x00, 0x01, 0x84, 0x0A};
    modlet_rtu_adu_t adu;

    frame[7] ^= 0xFFu;
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_CRC, modlet_rtu_adu_decode(frame, sizeof(frame), &adu));
}

static void test_crc_covers_address_and_pdu(void) {
    uint8_t frame[] = {0x01, 0x03, 0x00, 0x00, 0x00, 0x01, 0x84, 0x0A};
    modlet_rtu_adu_t adu;

    frame[0] = 0x02;
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_CRC, modlet_rtu_adu_decode(frame, sizeof(frame), &adu));

    frame[0] = 0x01;
    frame[4] = 0x02;
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_CRC, modlet_rtu_adu_decode(frame, sizeof(frame), &adu));
}

static void test_short_frames_are_rejected(void) {
    const uint8_t frame[] = {0x01, 0x03, 0x40, 0x21};
    modlet_rtu_adu_t adu;
    size_t len;

    for (len = 0; len < 4u; len++) {
        TEST_ASSERT_EQUAL_INT(MODLET_ERR_TRUNCATED, modlet_rtu_adu_decode(frame, len, &adu));
    }
}

static void test_oversized_frame_is_rejected(void) {
    uint8_t frame[MODLET_MAX_RTU_ADU + 1u] = {0};
    modlet_rtu_adu_t adu;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_MALFORMED, modlet_rtu_adu_decode(frame, sizeof(frame), &adu));
}

static void test_reserved_unit_address_is_rejected(void) {
    const uint8_t pdu[] = {0x03, 0x00, 0x00, 0x00, 0x01};
    const modlet_pdu_t view = {pdu, sizeof(pdu)};
    uint8_t buf[MODLET_MAX_RTU_ADU];
    size_t len = 0;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_INVALID_ARGUMENT,
                          modlet_rtu_adu_encode(248u, &view, buf, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_INVALID_ARGUMENT,
                          modlet_rtu_adu_encode(255u, &view, buf, sizeof(buf), &len));
}

static void test_decode_does_not_filter_unit_address(void) {
    const uint8_t pdu[] = {0x04, 0x00, 0x00, 0x00, 0x01};
    const modlet_pdu_t view = {pdu, sizeof(pdu)};
    modlet_rtu_adu_t adu;
    uint8_t buf[MODLET_MAX_RTU_ADU];
    size_t len = 0;

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_rtu_adu_encode(0x22, &view, buf, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_rtu_adu_decode(buf, len, &adu));
    TEST_ASSERT_EQUAL_HEX8(0x22, adu.unit);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(pdu, adu.pdu.data, sizeof(pdu));
}

static void test_encode_rejects_bad_pdu_length(void) {
    uint8_t data[MODLET_MAX_PDU + 1u] = {0};
    const modlet_pdu_t empty = {data, 0};
    const modlet_pdu_t oversized = {data, sizeof(data)};
    uint8_t buf[MODLET_MAX_RTU_ADU + 1u];
    size_t len = 0;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_TRUNCATED,
                          modlet_rtu_adu_encode(0x01, &empty, buf, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_MALFORMED,
                          modlet_rtu_adu_encode(0x01, &oversized, buf, sizeof(buf), &len));
}

static void test_encode_buffer_too_small(void) {
    const uint8_t pdu[] = {0x03, 0x00, 0x00, 0x00, 0x01};
    const modlet_pdu_t view = {pdu, sizeof(pdu)};
    uint8_t buf[MODLET_MAX_RTU_ADU];
    size_t len = 0;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_BUFFER_TOO_SMALL,
                          modlet_rtu_adu_encode(0x01, &view, buf, sizeof(pdu) + 2u, &len));
}

static void test_guards(void) {
    const uint8_t pdu[] = {0x03, 0x00, 0x00, 0x00, 0x01};
    const modlet_pdu_t view = {pdu, sizeof(pdu)};
    const modlet_pdu_t no_data = {NULL, 1};
    modlet_rtu_adu_t adu = {0};
    uint8_t buf[MODLET_MAX_RTU_ADU];
    size_t len = 0;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_rtu_adu_encode(0x01, NULL, buf, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_rtu_adu_encode(0x01, &view, NULL, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_rtu_adu_encode(0x01, &view, buf, sizeof(buf), NULL));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_rtu_adu_encode(0x01, &no_data, buf, sizeof(buf), &len));

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER, modlet_rtu_adu_decode(NULL, sizeof(buf), &adu));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER, modlet_rtu_adu_decode(buf, sizeof(buf), NULL));
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_encode_request_frame);
    RUN_TEST(test_spec_serial_line_vector);
    RUN_TEST(test_round_trip_request);
    RUN_TEST(test_broadcast_address);
    RUN_TEST(test_minimum_frame);
    RUN_TEST(test_maximum_frame);
    RUN_TEST(test_bad_crc_is_rejected);
    RUN_TEST(test_crc_covers_address_and_pdu);
    RUN_TEST(test_short_frames_are_rejected);
    RUN_TEST(test_oversized_frame_is_rejected);
    RUN_TEST(test_reserved_unit_address_is_rejected);
    RUN_TEST(test_decode_does_not_filter_unit_address);
    RUN_TEST(test_encode_rejects_bad_pdu_length);
    RUN_TEST(test_encode_buffer_too_small);
    RUN_TEST(test_guards);
    return UNITY_END();
}
