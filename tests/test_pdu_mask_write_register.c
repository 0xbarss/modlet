#include "modlet/modlet.h"
#include "unity.h"

void setUp(void) {}
void tearDown(void) {}

static void test_encode_request_and_response(void) {
    const modlet_mask_write_register_request_t request = {MODLET_FC_MASK_WRITE_REGISTER, 0x0004u,
                                                          0xFF00u, 0x0056u};
    const modlet_mask_write_register_response_t response = {MODLET_FC_MASK_WRITE_REGISTER, 0x0004u,
                                                            0xFF00u, 0x0056u};
    const uint8_t expected[] = {0x16, 0x00, 0x04, 0xFF, 0x00, 0x00, 0x56};
    uint8_t buf[7];
    size_t len = 0;

    TEST_ASSERT_EQUAL_INT(
        MODLET_OK, modlet_mask_write_register_request_encode(&request, buf, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT(7, (int)len);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, buf, sizeof(expected));

    TEST_ASSERT_EQUAL_INT(
        MODLET_OK, modlet_mask_write_register_response_encode(&response, buf, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT(7, (int)len);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, buf, sizeof(expected));
}

static void test_decode_request_and_response(void) {
    const uint8_t pdu[] = {0x16, 0xFF, 0xFF, 0x00, 0x00, 0xFF, 0xFF};
    modlet_mask_write_register_request_t request;
    modlet_mask_write_register_response_t response;

    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_mask_write_register_request_decode(pdu, sizeof(pdu), &request));
    TEST_ASSERT_EQUAL_HEX8(MODLET_FC_MASK_WRITE_REGISTER, request.function);
    TEST_ASSERT_EQUAL_HEX16(0xFFFFu, request.address);
    TEST_ASSERT_EQUAL_HEX16(0x0000u, request.and_mask);
    TEST_ASSERT_EQUAL_HEX16(0xFFFFu, request.or_mask);

    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_mask_write_register_response_decode(pdu, sizeof(pdu), &response));
    TEST_ASSERT_EQUAL_HEX8(MODLET_FC_MASK_WRITE_REGISTER, response.function);
    TEST_ASSERT_EQUAL_HEX16(0xFFFFu, response.address);
    TEST_ASSERT_EQUAL_HEX16(0x0000u, response.and_mask);
    TEST_ASSERT_EQUAL_HEX16(0xFFFFu, response.or_mask);
}

static void test_codecs_reject_unsupported_function(void) {
    const uint8_t pdu[] = {0x06, 0x00, 0x01, 0x00, 0x03, 0x00, 0x00};
    const modlet_mask_write_register_request_t request = {0x06, 0u, 0u, 0u};
    const modlet_mask_write_register_response_t response = {0x06, 0u, 0u, 0u};
    modlet_mask_write_register_request_t decoded_request;
    modlet_mask_write_register_response_t decoded_response;
    uint8_t buf[7];
    size_t len = 0;

    TEST_ASSERT_EQUAL_INT(
        MODLET_ERR_UNSUPPORTED_FUNCTION,
        modlet_mask_write_register_request_encode(&request, buf, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT(
        MODLET_ERR_UNSUPPORTED_FUNCTION,
        modlet_mask_write_register_request_decode(pdu, sizeof(pdu), &decoded_request));
    TEST_ASSERT_EQUAL_INT(
        MODLET_ERR_UNSUPPORTED_FUNCTION,
        modlet_mask_write_register_response_encode(&response, buf, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT(
        MODLET_ERR_UNSUPPORTED_FUNCTION,
        modlet_mask_write_register_response_decode(pdu, sizeof(pdu), &decoded_response));
}

static void test_decoders_reject_short_or_long_pdu(void) {
    const uint8_t pdu[] = {0x16, 0x00, 0x01, 0x00, 0x02, 0x00, 0x03};
    const uint8_t long_pdu[] = {0x16, 0x00, 0x01, 0x00, 0x02, 0x00, 0x03, 0xAA};
    modlet_mask_write_register_request_t request;
    modlet_mask_write_register_response_t response;
    size_t len;

    for (len = 0u; len < sizeof(pdu); len++) {
        TEST_ASSERT_EQUAL_INT(MODLET_ERR_TRUNCATED,
                              modlet_mask_write_register_request_decode(pdu, len, &request));
        TEST_ASSERT_EQUAL_INT(MODLET_ERR_TRUNCATED,
                              modlet_mask_write_register_response_decode(pdu, len, &response));
    }
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_MALFORMED, modlet_mask_write_register_request_decode(
                                                    long_pdu, sizeof(long_pdu), &request));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_MALFORMED, modlet_mask_write_register_response_decode(
                                                    long_pdu, sizeof(long_pdu), &response));
}

static void test_encoders_reject_small_buffer_without_writing(void) {
    const modlet_mask_write_register_request_t request = {MODLET_FC_MASK_WRITE_REGISTER, 0u, 0u,
                                                          0u};
    const modlet_mask_write_register_response_t response = {MODLET_FC_MASK_WRITE_REGISTER, 0u, 0u,
                                                            0u};
    uint8_t buf[7] = {0xEE, 0xEE, 0xEE, 0xEE, 0xEE, 0xEE, 0xEE};
    size_t len = 99u;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_BUFFER_TOO_SMALL,
                          modlet_mask_write_register_request_encode(&request, buf, 6u, &len));
    TEST_ASSERT_EQUAL_INT(99, (int)len);
    TEST_ASSERT_EQUAL_HEX8(0xEE, buf[0]);

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_BUFFER_TOO_SMALL,
                          modlet_mask_write_register_response_encode(&response, buf, 6u, &len));
    TEST_ASSERT_EQUAL_INT(99, (int)len);
    TEST_ASSERT_EQUAL_HEX8(0xEE, buf[0]);
}

static void test_codecs_reject_null_arguments(void) {
    const modlet_mask_write_register_request_t request = {MODLET_FC_MASK_WRITE_REGISTER, 0u, 0u,
                                                          0u};
    const modlet_mask_write_register_response_t response = {MODLET_FC_MASK_WRITE_REGISTER, 0u, 0u,
                                                            0u};
    const uint8_t pdu[] = {0x16, 0x00, 0x00, 0xFF, 0x00, 0x00, 0xFF};
    modlet_mask_write_register_request_t decoded_request;
    modlet_mask_write_register_response_t decoded_response;
    uint8_t buf[7];
    size_t len = 0;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_mask_write_register_request_encode(NULL, buf, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER, modlet_mask_write_register_request_encode(
                                                       &request, NULL, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER, modlet_mask_write_register_request_encode(
                                                       &request, buf, sizeof(buf), NULL));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_mask_write_register_request_decode(pdu, sizeof(pdu), NULL));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER, modlet_mask_write_register_request_decode(
                                                       NULL, sizeof(pdu), &decoded_request));

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_mask_write_register_response_encode(NULL, buf, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER, modlet_mask_write_register_response_encode(
                                                       &response, NULL, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER, modlet_mask_write_register_response_encode(
                                                       &response, buf, sizeof(buf), NULL));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_mask_write_register_response_decode(pdu, sizeof(pdu), NULL));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER, modlet_mask_write_register_response_decode(
                                                       NULL, sizeof(pdu), &decoded_response));
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_encode_request_and_response);
    RUN_TEST(test_decode_request_and_response);
    RUN_TEST(test_codecs_reject_unsupported_function);
    RUN_TEST(test_decoders_reject_short_or_long_pdu);
    RUN_TEST(test_encoders_reject_small_buffer_without_writing);
    RUN_TEST(test_codecs_reject_null_arguments);
    return UNITY_END();
}
