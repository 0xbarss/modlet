#include "modlet/modlet.h"
#include "unity.h"

void setUp(void) {}
void tearDown(void) {}

static void test_encode_read_coils_request(void) {
    const modlet_read_bits_request_t request = {MODLET_FC_READ_COILS, 0x0013u, 0x0013u};
    const uint8_t expected[] = {0x01, 0x00, 0x13, 0x00, 0x13};
    uint8_t buf[8];
    size_t len = 0;

    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_read_bits_request_encode(&request, buf, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT(5, (int)len);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, buf, sizeof(expected));
}

static void test_encode_read_discrete_inputs_request_at_address_limit(void) {
    const modlet_read_bits_request_t request = {MODLET_FC_READ_DISCRETE_INPUTS, 0xFFFFu, 1u};
    const uint8_t expected[] = {0x02, 0xFF, 0xFF, 0x00, 0x01};
    uint8_t buf[5];
    size_t len = 0;

    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_read_bits_request_encode(&request, buf, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT(5, (int)len);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, buf, sizeof(expected));
}

static void test_decode_read_coils_request(void) {
    const uint8_t pdu[] = {0x01, 0x00, 0x13, 0x00, 0x13};
    modlet_read_bits_request_t request = {0x00, 0u, 0u};

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_read_bits_request_decode(pdu, sizeof(pdu), &request));
    TEST_ASSERT_EQUAL_HEX8(MODLET_FC_READ_COILS, request.function);
    TEST_ASSERT_EQUAL_HEX16(0x0013, request.start);
    TEST_ASSERT_EQUAL_HEX16(0x0013, request.quantity);
}

static void test_request_quantity_limits(void) {
    const uint8_t none[] = {0x01, 0x00, 0x00, 0x00, 0x00};
    const uint8_t too_many[] = {0x01, 0x00, 0x00, 0x07, 0xD1};
    modlet_read_bits_request_t request;
    modlet_read_bits_request_t encoded = {MODLET_FC_READ_COILS, 0u, 0u};
    uint8_t buf[5];
    size_t len;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_QUANTITY,
                          modlet_read_bits_request_decode(none, sizeof(none), &request));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_QUANTITY,
                          modlet_read_bits_request_decode(too_many, sizeof(too_many), &request));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_QUANTITY,
                          modlet_read_bits_request_encode(&encoded, buf, sizeof(buf), &len));
    encoded.quantity = MODLET_MAX_READ_COILS + 1u;
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_QUANTITY,
                          modlet_read_bits_request_encode(&encoded, buf, sizeof(buf), &len));

    encoded.quantity = MODLET_MAX_READ_COILS;
    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_read_bits_request_encode(&encoded, buf, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT(5, (int)len);
}

static void test_request_rejects_address_overflow(void) {
    const uint8_t pdu[] = {0x01, 0xFF, 0xFF, 0x00, 0x02};
    const modlet_read_bits_request_t request = {MODLET_FC_READ_COILS, 0xFFFFu, 2u};
    modlet_read_bits_request_t decoded;
    uint8_t buf[5];
    size_t len;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_ADDRESS,
                          modlet_read_bits_request_decode(pdu, sizeof(pdu), &decoded));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_ADDRESS,
                          modlet_read_bits_request_encode(&request, buf, sizeof(buf), &len));
}

static void test_request_rejects_unsupported_function(void) {
    const uint8_t pdu[] = {0x03, 0x00, 0x00, 0x00, 0x01};
    const modlet_read_bits_request_t request = {0x03, 0u, 1u};
    modlet_read_bits_request_t decoded;
    uint8_t buf[5];
    size_t len;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_UNSUPPORTED_FUNCTION,
                          modlet_read_bits_request_decode(pdu, sizeof(pdu), &decoded));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_UNSUPPORTED_FUNCTION,
                          modlet_read_bits_request_encode(&request, buf, sizeof(buf), &len));
}

static void test_request_rejects_short_or_long_pdu(void) {
    const uint8_t short_pdu[] = {0x01, 0x00, 0x01, 0x00};
    const uint8_t long_pdu[] = {0x01, 0x00, 0x01, 0x00, 0x01, 0xAA};
    modlet_read_bits_request_t request;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_TRUNCATED,
                          modlet_read_bits_request_decode(short_pdu, sizeof(short_pdu), &request));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_MALFORMED,
                          modlet_read_bits_request_decode(long_pdu, sizeof(long_pdu), &request));
}

static void test_request_encode_rejects_small_buffer(void) {
    const modlet_read_bits_request_t request = {MODLET_FC_READ_COILS, 0u, 1u};
    uint8_t buf[5] = {0xEE, 0xEE, 0xEE, 0xEE, 0xEE};
    size_t len = 99;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_BUFFER_TOO_SMALL,
                          modlet_read_bits_request_encode(&request, buf, 4u, &len));
    TEST_ASSERT_EQUAL_INT(99, (int)len);
    TEST_ASSERT_EQUAL_HEX8(0xEE, buf[0]);
}

static void test_request_rejects_null_arguments(void) {
    const modlet_read_bits_request_t request = {MODLET_FC_READ_COILS, 0u, 1u};
    const uint8_t pdu[] = {0x01, 0x00, 0x00, 0x00, 0x01};
    modlet_read_bits_request_t decoded;
    uint8_t buf[5];
    size_t len;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_read_bits_request_encode(NULL, buf, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_read_bits_request_encode(&request, NULL, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_read_bits_request_encode(&request, buf, sizeof(buf), NULL));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_read_bits_request_decode(pdu, sizeof(pdu), NULL));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_read_bits_request_decode(NULL, sizeof(pdu), &decoded));
}

static void test_encode_read_coils_response(void) {
    const uint8_t bits[] = {0xCD, 0x6B, 0x05};
    const modlet_read_bits_response_t response = {MODLET_FC_READ_COILS, 19u, bits};
    const uint8_t expected[] = {0x01, 0x03, 0xCD, 0x6B, 0x05};
    uint8_t buf[8];
    size_t len = 0;

    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_read_bits_response_encode(&response, buf, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT(5, (int)len);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, buf, sizeof(expected));
}

static void test_response_encode_clears_padding_bits(void) {
    const uint8_t bits[] = {0xCD, 0x6B, 0xFF};
    const modlet_read_bits_response_t response = {MODLET_FC_READ_COILS, 19u, bits};
    const uint8_t expected[] = {0x01, 0x03, 0xCD, 0x6B, 0x07};
    uint8_t buf[5];
    size_t len = 0;

    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_read_bits_response_encode(&response, buf, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT(5, (int)len);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, buf, sizeof(expected));
}

static void test_decode_read_discrete_inputs_response(void) {
    const uint8_t pdu[] = {0x02, 0x03, 0xCD, 0x6B, 0x05};
    uint8_t bits[3] = {0};
    modlet_read_bits_response_t response;

    TEST_ASSERT_EQUAL_INT(
        MODLET_OK, modlet_read_bits_response_decode(pdu, sizeof(pdu), &response, 19u, bits, 3u));
    TEST_ASSERT_EQUAL_HEX8(MODLET_FC_READ_DISCRETE_INPUTS, response.function);
    TEST_ASSERT_EQUAL_HEX16(19, response.quantity);
    TEST_ASSERT_EQUAL_PTR(bits, response.bits);
    TEST_ASSERT_EQUAL_HEX8(0xCD, bits[0]);
    TEST_ASSERT_EQUAL_HEX8(0x6B, bits[1]);
    TEST_ASSERT_EQUAL_HEX8(0x05, bits[2]);
}

static void test_response_decode_clears_padding_bits(void) {
    const uint8_t pdu[] = {0x01, 0x03, 0xCD, 0x6B, 0xFF};
    uint8_t bits[3] = {0};
    modlet_read_bits_response_t response;

    TEST_ASSERT_EQUAL_INT(
        MODLET_OK, modlet_read_bits_response_decode(pdu, sizeof(pdu), &response, 19u, bits, 3u));
    TEST_ASSERT_EQUAL_HEX8(0x07, bits[2]);
}

static void test_response_single_bit_round_trip(void) {
    const uint8_t bits[] = {0x01};
    const modlet_read_bits_response_t response = {MODLET_FC_READ_DISCRETE_INPUTS, 1u, bits};
    const uint8_t expected[] = {0x02, 0x01, 0x01};
    modlet_read_bits_response_t decoded;
    uint8_t pdu[3];
    uint8_t output[1] = {0};
    size_t len = 0;

    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_read_bits_response_encode(&response, pdu, sizeof(pdu), &len));
    TEST_ASSERT_EQUAL_INT(3, (int)len);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, pdu, sizeof(expected));
    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_read_bits_response_decode(pdu, len, &decoded, 1u, output, 1u));
    TEST_ASSERT_EQUAL_HEX16(1, decoded.quantity);
    TEST_ASSERT_EQUAL_HEX8(0x01, output[0]);
}

static void test_response_maximum_quantity_round_trip(void) {
    uint8_t input[250];
    uint8_t output[250] = {0};
    modlet_read_bits_response_t response = {MODLET_FC_READ_COILS, MODLET_MAX_READ_COILS, input};
    modlet_read_bits_response_t decoded;
    uint8_t pdu[252];
    size_t len = 0;
    size_t i;

    for (i = 0; i < sizeof(input); i++) {
        input[i] = (uint8_t)(i * 7u + 1u);
    }

    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_read_bits_response_encode(&response, pdu, sizeof(pdu), &len));
    TEST_ASSERT_EQUAL_INT(252, (int)len);
    TEST_ASSERT_EQUAL_HEX8(250, pdu[1]);

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_read_bits_response_decode(pdu, len, &decoded,
                                                                      MODLET_MAX_READ_COILS, output,
                                                                      sizeof(output)));
    TEST_ASSERT_EQUAL_HEX16(MODLET_MAX_READ_COILS, decoded.quantity);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(input, output, sizeof(input));
}

static void test_response_quantity_limits(void) {
    uint8_t bits[1] = {0};
    modlet_read_bits_response_t response = {MODLET_FC_READ_COILS, 0u, bits};
    modlet_read_bits_response_t decoded;
    uint8_t buf[4];
    size_t len;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_QUANTITY,
                          modlet_read_bits_response_decode(NULL, 0u, &decoded, 0u, bits, 1u));
    TEST_ASSERT_EQUAL_INT(
        MODLET_ERR_QUANTITY,
        modlet_read_bits_response_decode(NULL, 0u, &decoded, MODLET_MAX_READ_COILS + 1u, bits, 1u));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_QUANTITY,
                          modlet_read_bits_response_encode(&response, buf, sizeof(buf), &len));
    response.quantity = MODLET_MAX_READ_COILS + 1u;
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_QUANTITY,
                          modlet_read_bits_response_encode(&response, buf, sizeof(buf), &len));
}

static void test_response_rejects_byte_count_mismatch(void) {
    const uint8_t short_count[] = {0x01, 0x01, 0x00};
    const uint8_t long_count[] = {0x01, 0x02, 0x00, 0x00};
    uint8_t bits[2] = {0};
    modlet_read_bits_response_t response;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_MALFORMED,
                          modlet_read_bits_response_decode(short_count, sizeof(short_count),
                                                           &response, 9u, bits, 2u));
    TEST_ASSERT_EQUAL_INT(
        MODLET_ERR_MALFORMED,
        modlet_read_bits_response_decode(long_count, sizeof(long_count), &response, 8u, bits, 2u));
}

static void test_response_rejects_short_or_long_pdu(void) {
    const uint8_t short_pdu[] = {0x01, 0x02, 0x00};
    const uint8_t long_pdu[] = {0x01, 0x02, 0x00, 0x00, 0xAA};
    uint8_t bits[2] = {0};
    modlet_read_bits_response_t response;

    TEST_ASSERT_EQUAL_INT(
        MODLET_ERR_TRUNCATED,
        modlet_read_bits_response_decode(short_pdu, sizeof(short_pdu), &response, 16u, bits, 2u));
    TEST_ASSERT_EQUAL_INT(
        MODLET_ERR_MALFORMED,
        modlet_read_bits_response_decode(long_pdu, sizeof(long_pdu), &response, 16u, bits, 2u));
}

static void test_response_rejects_small_buffer(void) {
    const uint8_t pdu[] = {0x01, 0x02, 0x00, 0x01};
    uint8_t bits[2] = {0xEE, 0xEE};
    modlet_read_bits_response_t response;

    TEST_ASSERT_EQUAL_INT(
        MODLET_ERR_BUFFER_TOO_SMALL,
        modlet_read_bits_response_decode(pdu, sizeof(pdu), &response, 16u, bits, 1u));
    TEST_ASSERT_EQUAL_HEX8(0xEE, bits[0]);
    TEST_ASSERT_EQUAL_HEX8(0xEE, bits[1]);
}

static void test_response_encode_rejects_small_buffer(void) {
    const uint8_t bits[] = {0x01, 0x02, 0x03};
    const modlet_read_bits_response_t response = {MODLET_FC_READ_COILS, 19u, bits};
    uint8_t buf[4] = {0xEE, 0xEE, 0xEE, 0xEE};
    size_t len = 99;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_BUFFER_TOO_SMALL,
                          modlet_read_bits_response_encode(&response, buf, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT(99, (int)len);
    TEST_ASSERT_EQUAL_HEX8(0xEE, buf[0]);
}

static void test_response_rejects_unsupported_function_or_null_bits(void) {
    const uint8_t wrong_function[] = {0x03, 0x01, 0x01};
    const uint8_t pdu[] = {0x01, 0x01, 0x01};
    uint8_t bits[1] = {0};
    modlet_read_bits_response_t response;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_UNSUPPORTED_FUNCTION,
                          modlet_read_bits_response_decode(wrong_function, sizeof(wrong_function),
                                                           &response, 8u, bits, 1u));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER, modlet_read_bits_response_decode(
                                                       pdu, sizeof(pdu), &response, 8u, NULL, 1u));
}

static void test_response_rejects_null_arguments(void) {
    const uint8_t bits[] = {0x01};
    const modlet_read_bits_response_t response = {MODLET_FC_READ_COILS, 1u, bits};
    const uint8_t pdu[] = {0x01, 0x01, 0x01};
    uint8_t buf[3];
    uint8_t output[1];
    size_t len;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_read_bits_response_encode(NULL, buf, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_read_bits_response_encode(&response, NULL, 3u, &len));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_read_bits_response_encode(&response, buf, sizeof(buf), NULL));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_read_bits_response_decode(pdu, sizeof(pdu), NULL, 1u, output, 1u));
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_encode_read_coils_request);
    RUN_TEST(test_encode_read_discrete_inputs_request_at_address_limit);
    RUN_TEST(test_decode_read_coils_request);
    RUN_TEST(test_request_quantity_limits);
    RUN_TEST(test_request_rejects_address_overflow);
    RUN_TEST(test_request_rejects_unsupported_function);
    RUN_TEST(test_request_rejects_short_or_long_pdu);
    RUN_TEST(test_request_encode_rejects_small_buffer);
    RUN_TEST(test_request_rejects_null_arguments);
    RUN_TEST(test_encode_read_coils_response);
    RUN_TEST(test_response_encode_clears_padding_bits);
    RUN_TEST(test_decode_read_discrete_inputs_response);
    RUN_TEST(test_response_decode_clears_padding_bits);
    RUN_TEST(test_response_single_bit_round_trip);
    RUN_TEST(test_response_maximum_quantity_round_trip);
    RUN_TEST(test_response_quantity_limits);
    RUN_TEST(test_response_rejects_byte_count_mismatch);
    RUN_TEST(test_response_rejects_short_or_long_pdu);
    RUN_TEST(test_response_rejects_small_buffer);
    RUN_TEST(test_response_encode_rejects_small_buffer);
    RUN_TEST(test_response_rejects_unsupported_function_or_null_bits);
    RUN_TEST(test_response_rejects_null_arguments);
    return UNITY_END();
}
