#include "modlet/modlet.h"
#include "unity.h"

void setUp(void) {}
void tearDown(void) {}

static void test_encode_write_single_coil(void) {
    const modlet_write_single_request_t request = {MODLET_FC_WRITE_SINGLE_COIL, 0x00ACu,
                                                   MODLET_COIL_ON};
    const uint8_t expected[] = {0x05, 0x00, 0xAC, 0xFF, 0x00};
    uint8_t buf[8];
    size_t len = 0;

    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_write_single_request_encode(&request, buf, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT(5, (int)len);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, buf, sizeof(expected));
}

static void test_encode_write_single_coil_off_at_maximum_address(void) {
    const modlet_write_single_request_t request = {MODLET_FC_WRITE_SINGLE_COIL, 0xFFFFu,
                                                   MODLET_COIL_OFF};
    const uint8_t expected[] = {0x05, 0xFF, 0xFF, 0x00, 0x00};
    uint8_t buf[5];
    size_t len = 0;

    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_write_single_request_encode(&request, buf, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT(5, (int)len);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, buf, sizeof(expected));
}

static void test_encode_write_single_register(void) {
    const modlet_write_single_request_t request = {MODLET_FC_WRITE_SINGLE_REGISTER, 0x0001u,
                                                   0x0003u};
    const uint8_t expected[] = {0x06, 0x00, 0x01, 0x00, 0x03};
    uint8_t buf[5];
    size_t len = 0;

    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_write_single_request_encode(&request, buf, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT(5, (int)len);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, buf, sizeof(expected));
}

static void test_decode_write_single_coil_request(void) {
    const uint8_t pdu[] = {0x05, 0x00, 0xAC, 0xFF, 0x00};
    modlet_write_single_request_t request = {0x00, 0u, 0u};

    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_write_single_request_decode(pdu, sizeof(pdu), &request));
    TEST_ASSERT_EQUAL_HEX8(MODLET_FC_WRITE_SINGLE_COIL, request.function);
    TEST_ASSERT_EQUAL_HEX16(0x00AC, request.address);
    TEST_ASSERT_EQUAL_HEX16(MODLET_COIL_ON, request.value);
}

static void test_decode_write_single_register_at_maximums(void) {
    const uint8_t pdu[] = {0x06, 0xFF, 0xFF, 0xFF, 0xFF};
    modlet_write_single_request_t request;

    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_write_single_request_decode(pdu, sizeof(pdu), &request));
    TEST_ASSERT_EQUAL_HEX8(MODLET_FC_WRITE_SINGLE_REGISTER, request.function);
    TEST_ASSERT_EQUAL_HEX16(0xFFFF, request.address);
    TEST_ASSERT_EQUAL_HEX16(0xFFFF, request.value);
}

static void test_request_rejects_illegal_coil_codes(void) {
    const uint16_t codes[] = {0x0001u, 0x00FFu, 0xFFFFu};
    modlet_write_single_request_t request = {MODLET_FC_WRITE_SINGLE_COIL, 0u, 0u};
    modlet_write_single_request_t decoded;
    uint8_t pdu[] = {0x05, 0x00, 0x00, 0x00, 0x00};
    uint8_t buf[5];
    size_t len;
    size_t i;

    for (i = 0; i < sizeof(codes) / sizeof(codes[0]); i++) {
        request.value = codes[i];
        TEST_ASSERT_EQUAL_INT(MODLET_ERR_VALUE,
                              modlet_write_single_request_encode(&request, buf, sizeof(buf), &len));

        pdu[3] = (uint8_t)(codes[i] >> 8);
        pdu[4] = (uint8_t)(codes[i] & 0xFFu);
        TEST_ASSERT_EQUAL_INT(MODLET_ERR_VALUE,
                              modlet_write_single_request_decode(pdu, sizeof(pdu), &decoded));
    }
}

static void test_request_accepts_register_value_range(void) {
    const uint16_t values[] = {0x0000u, 0x0001u, 0x1234u, 0xFFFFu};
    modlet_write_single_request_t request = {MODLET_FC_WRITE_SINGLE_REGISTER, 0xFFFFu, 0u};
    modlet_write_single_request_t decoded;
    uint8_t buf[5];
    size_t len;
    size_t i;

    for (i = 0; i < sizeof(values) / sizeof(values[0]); i++) {
        request.value = values[i];
        TEST_ASSERT_EQUAL_INT(MODLET_OK,
                              modlet_write_single_request_encode(&request, buf, sizeof(buf), &len));
        TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_write_single_request_decode(buf, len, &decoded));
        TEST_ASSERT_EQUAL_HEX16(values[i], decoded.value);
    }
}

static void test_request_rejects_unsupported_function(void) {
    const uint8_t pdu[] = {0x03, 0x00, 0x00, 0x00, 0x01};
    const modlet_write_single_request_t request = {MODLET_FC_READ_HOLDING_REGISTERS, 0u, 1u};
    modlet_write_single_request_t decoded;
    uint8_t buf[5];
    size_t len;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_UNSUPPORTED_FUNCTION,
                          modlet_write_single_request_decode(pdu, sizeof(pdu), &decoded));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_UNSUPPORTED_FUNCTION,
                          modlet_write_single_request_encode(&request, buf, sizeof(buf), &len));
}

static void test_request_rejects_short_or_long_pdu(void) {
    const uint8_t short_pdu[] = {0x06, 0x00, 0x01, 0x00};
    const uint8_t long_pdu[] = {0x06, 0x00, 0x01, 0x00, 0x03, 0xAA};
    modlet_write_single_request_t request;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_TRUNCATED, modlet_write_single_request_decode(
                                                    short_pdu, sizeof(short_pdu), &request));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_MALFORMED,
                          modlet_write_single_request_decode(long_pdu, sizeof(long_pdu), &request));
}

static void test_request_encode_rejects_small_buffer(void) {
    const modlet_write_single_request_t request = {MODLET_FC_WRITE_SINGLE_COIL, 0u, MODLET_COIL_ON};
    uint8_t buf[5] = {0xEE, 0xEE, 0xEE, 0xEE, 0xEE};
    size_t len = 99;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_BUFFER_TOO_SMALL,
                          modlet_write_single_request_encode(&request, buf, 4u, &len));
    TEST_ASSERT_EQUAL_INT(99, (int)len);
    TEST_ASSERT_EQUAL_HEX8(0xEE, buf[0]);
}

static void test_request_rejects_null_arguments(void) {
    const modlet_write_single_request_t request = {MODLET_FC_WRITE_SINGLE_COIL, 0u, MODLET_COIL_ON};
    const uint8_t pdu[] = {0x05, 0x00, 0x00, 0xFF, 0x00};
    modlet_write_single_request_t decoded;
    uint8_t buf[5];
    size_t len;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_write_single_request_encode(NULL, buf, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_write_single_request_encode(&request, NULL, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_write_single_request_encode(&request, buf, sizeof(buf), NULL));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_write_single_request_decode(pdu, sizeof(pdu), NULL));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_write_single_request_decode(NULL, sizeof(pdu), &decoded));
}

static void test_encode_write_single_response(void) {
    const modlet_write_single_response_t coil = {MODLET_FC_WRITE_SINGLE_COIL, 0x00ACu,
                                                 MODLET_COIL_ON};
    const modlet_write_single_response_t reg = {MODLET_FC_WRITE_SINGLE_REGISTER, 0x0001u, 0x0003u};
    const uint8_t expected_coil[] = {0x05, 0x00, 0xAC, 0xFF, 0x00};
    const uint8_t expected_reg[] = {0x06, 0x00, 0x01, 0x00, 0x03};
    uint8_t buf[5];
    size_t len = 0;

    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_write_single_response_encode(&coil, buf, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT(5, (int)len);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(expected_coil, buf, sizeof(expected_coil));

    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_write_single_response_encode(&reg, buf, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT(5, (int)len);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(expected_reg, buf, sizeof(expected_reg));
}

static void test_decode_write_single_response(void) {
    const uint8_t coil_pdu[] = {0x05, 0xFF, 0xFF, 0x00, 0x00};
    const uint8_t reg_pdu[] = {0x06, 0x00, 0x01, 0xFF, 0xFF};
    modlet_write_single_response_t response;

    TEST_ASSERT_EQUAL_INT(
        MODLET_OK, modlet_write_single_response_decode(coil_pdu, sizeof(coil_pdu), &response));
    TEST_ASSERT_EQUAL_HEX8(MODLET_FC_WRITE_SINGLE_COIL, response.function);
    TEST_ASSERT_EQUAL_HEX16(0xFFFF, response.address);
    TEST_ASSERT_EQUAL_HEX16(MODLET_COIL_OFF, response.value);

    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_write_single_response_decode(reg_pdu, sizeof(reg_pdu), &response));
    TEST_ASSERT_EQUAL_HEX8(MODLET_FC_WRITE_SINGLE_REGISTER, response.function);
    TEST_ASSERT_EQUAL_HEX16(0x0001, response.address);
    TEST_ASSERT_EQUAL_HEX16(0xFFFF, response.value);
}

static void test_response_rejects_illegal_coil_code(void) {
    const uint8_t pdu[] = {0x05, 0x00, 0x00, 0x00, 0x01};
    const modlet_write_single_response_t response = {MODLET_FC_WRITE_SINGLE_COIL, 0u, 0x0001u};
    modlet_write_single_response_t decoded;
    uint8_t buf[5];
    size_t len;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_VALUE,
                          modlet_write_single_response_decode(pdu, sizeof(pdu), &decoded));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_VALUE,
                          modlet_write_single_response_encode(&response, buf, sizeof(buf), &len));
}

static void test_response_rejects_unsupported_function(void) {
    const uint8_t pdu[] = {0x03, 0x00, 0x00, 0x00, 0x01};
    const modlet_write_single_response_t response = {MODLET_FC_READ_HOLDING_REGISTERS, 0u, 1u};
    modlet_write_single_response_t decoded;
    uint8_t buf[5];
    size_t len;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_UNSUPPORTED_FUNCTION,
                          modlet_write_single_response_decode(pdu, sizeof(pdu), &decoded));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_UNSUPPORTED_FUNCTION,
                          modlet_write_single_response_encode(&response, buf, sizeof(buf), &len));
}

static void test_response_rejects_short_or_long_pdu(void) {
    const uint8_t short_pdu[] = {0x05, 0x00, 0x00, 0xFF};
    const uint8_t long_pdu[] = {0x05, 0x00, 0x00, 0xFF, 0x00, 0xAA};
    modlet_write_single_response_t response;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_TRUNCATED, modlet_write_single_response_decode(
                                                    short_pdu, sizeof(short_pdu), &response));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_MALFORMED, modlet_write_single_response_decode(
                                                    long_pdu, sizeof(long_pdu), &response));
}

static void test_response_encode_rejects_small_buffer(void) {
    const modlet_write_single_response_t response = {MODLET_FC_WRITE_SINGLE_REGISTER, 0u, 0u};
    uint8_t buf[5] = {0xEE, 0xEE, 0xEE, 0xEE, 0xEE};
    size_t len = 99;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_BUFFER_TOO_SMALL,
                          modlet_write_single_response_encode(&response, buf, 4u, &len));
    TEST_ASSERT_EQUAL_INT(99, (int)len);
    TEST_ASSERT_EQUAL_HEX8(0xEE, buf[0]);
}

static void test_response_rejects_null_arguments(void) {
    const modlet_write_single_response_t response = {MODLET_FC_WRITE_SINGLE_COIL, 0u,
                                                     MODLET_COIL_ON};
    const uint8_t pdu[] = {0x05, 0x00, 0x00, 0xFF, 0x00};
    modlet_write_single_response_t decoded;
    uint8_t buf[5];
    size_t len;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_write_single_response_encode(NULL, buf, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_write_single_response_encode(&response, NULL, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_write_single_response_encode(&response, buf, sizeof(buf), NULL));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_write_single_response_decode(pdu, sizeof(pdu), NULL));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_write_single_response_decode(NULL, sizeof(pdu), &decoded));
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_encode_write_single_coil);
    RUN_TEST(test_encode_write_single_coil_off_at_maximum_address);
    RUN_TEST(test_encode_write_single_register);
    RUN_TEST(test_decode_write_single_coil_request);
    RUN_TEST(test_decode_write_single_register_at_maximums);
    RUN_TEST(test_request_rejects_illegal_coil_codes);
    RUN_TEST(test_request_accepts_register_value_range);
    RUN_TEST(test_request_rejects_unsupported_function);
    RUN_TEST(test_request_rejects_short_or_long_pdu);
    RUN_TEST(test_request_encode_rejects_small_buffer);
    RUN_TEST(test_request_rejects_null_arguments);
    RUN_TEST(test_encode_write_single_response);
    RUN_TEST(test_decode_write_single_response);
    RUN_TEST(test_response_rejects_illegal_coil_code);
    RUN_TEST(test_response_rejects_unsupported_function);
    RUN_TEST(test_response_rejects_short_or_long_pdu);
    RUN_TEST(test_response_encode_rejects_small_buffer);
    RUN_TEST(test_response_rejects_null_arguments);
    return UNITY_END();
}
