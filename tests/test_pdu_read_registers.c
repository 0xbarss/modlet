#include "modlet/modlet.h"
#include "unity.h"

void setUp(void) {}
void tearDown(void) {}

static void test_encode_holding_registers_request(void) {
    const modlet_read_registers_request_t request = {MODLET_FC_READ_HOLDING_REGISTERS, 0x006Bu, 3u};
    const uint8_t expected[] = {0x03, 0x00, 0x6B, 0x00, 0x03};
    uint8_t buf[8];
    size_t len = 0;

    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_read_registers_request_encode(&request, buf, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT(5, (int)len);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, buf, sizeof(expected));
}

static void test_encode_input_registers_request_at_address_limit(void) {
    const modlet_read_registers_request_t request = {MODLET_FC_READ_INPUT_REGISTERS, 0xFFFFu, 1u};
    const uint8_t expected[] = {0x04, 0xFF, 0xFF, 0x00, 0x01};
    uint8_t buf[5];
    size_t len = 0;

    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_read_registers_request_encode(&request, buf, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT(5, (int)len);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, buf, sizeof(expected));
}

static void test_decode_holding_registers_request(void) {
    const uint8_t pdu[] = {0x03, 0x00, 0x6B, 0x00, 0x03};
    modlet_read_registers_request_t request = {0x00, 0u, 0u};

    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_read_registers_request_decode(pdu, sizeof(pdu), &request));
    TEST_ASSERT_EQUAL_HEX8(MODLET_FC_READ_HOLDING_REGISTERS, request.function);
    TEST_ASSERT_EQUAL_HEX16(0x006B, request.start);
    TEST_ASSERT_EQUAL_HEX16(3, request.quantity);
}

static void test_request_quantity_limits(void) {
    const uint8_t none[] = {0x03, 0x00, 0x00, 0x00, 0x00};
    const uint8_t too_many[] = {0x03, 0x00, 0x00, 0x00, 0x7E};
    modlet_read_registers_request_t request;
    modlet_read_registers_request_t encoded = {MODLET_FC_READ_HOLDING_REGISTERS, 0u, 0u};
    uint8_t buf[5];
    size_t len;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_QUANTITY,
                          modlet_read_registers_request_decode(none, sizeof(none), &request));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_QUANTITY, modlet_read_registers_request_decode(
                                                   too_many, sizeof(too_many), &request));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_QUANTITY,
                          modlet_read_registers_request_encode(&encoded, buf, sizeof(buf), &len));
    encoded.quantity = 126u;
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_QUANTITY,
                          modlet_read_registers_request_encode(&encoded, buf, sizeof(buf), &len));

    encoded.quantity = MODLET_MAX_READ_REGISTERS;
    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_read_registers_request_encode(&encoded, buf, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT(5, (int)len);
}

static void test_request_rejects_address_overflow(void) {
    const uint8_t pdu[] = {0x03, 0xFF, 0xFF, 0x00, 0x02};
    const modlet_read_registers_request_t request = {MODLET_FC_READ_HOLDING_REGISTERS, 0xFFFFu, 2u};
    modlet_read_registers_request_t decoded;
    uint8_t buf[5];
    size_t len;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_ADDRESS,
                          modlet_read_registers_request_decode(pdu, sizeof(pdu), &decoded));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_ADDRESS,
                          modlet_read_registers_request_encode(&request, buf, sizeof(buf), &len));
}

static void test_request_rejects_unsupported_function(void) {
    const uint8_t pdu[] = {0x06, 0x00, 0x00, 0x00, 0x01};
    const modlet_read_registers_request_t request = {0x06, 0u, 1u};
    modlet_read_registers_request_t decoded;
    uint8_t buf[5];
    size_t len;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_UNSUPPORTED_FUNCTION,
                          modlet_read_registers_request_decode(pdu, sizeof(pdu), &decoded));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_UNSUPPORTED_FUNCTION,
                          modlet_read_registers_request_encode(&request, buf, sizeof(buf), &len));
}

static void test_request_rejects_short_or_long_pdu(void) {
    const uint8_t short_pdu[] = {0x03, 0x00, 0x01, 0x00};
    const uint8_t long_pdu[] = {0x03, 0x00, 0x01, 0x00, 0x01, 0xAA};
    modlet_read_registers_request_t request;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_TRUNCATED, modlet_read_registers_request_decode(
                                                    short_pdu, sizeof(short_pdu), &request));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_MALFORMED, modlet_read_registers_request_decode(
                                                    long_pdu, sizeof(long_pdu), &request));
}

static void test_request_encode_rejects_small_buffer(void) {
    const modlet_read_registers_request_t request = {MODLET_FC_READ_HOLDING_REGISTERS, 0u, 1u};
    uint8_t buf[5] = {0xEE, 0xEE, 0xEE, 0xEE, 0xEE};
    size_t len = 99;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_BUFFER_TOO_SMALL,
                          modlet_read_registers_request_encode(&request, buf, 4u, &len));
    TEST_ASSERT_EQUAL_INT(99, (int)len);
    TEST_ASSERT_EQUAL_HEX8(0xEE, buf[0]);
}

static void test_request_rejects_null_arguments(void) {
    const modlet_read_registers_request_t request = {MODLET_FC_READ_HOLDING_REGISTERS, 0u, 1u};
    const uint8_t pdu[] = {0x03, 0x00, 0x00, 0x00, 0x01};
    modlet_read_registers_request_t decoded;
    uint8_t buf[5];
    size_t len;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_read_registers_request_encode(NULL, buf, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_read_registers_request_encode(&request, NULL, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_read_registers_request_encode(&request, buf, sizeof(buf), NULL));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_read_registers_request_decode(pdu, sizeof(pdu), NULL));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_read_registers_request_decode(NULL, sizeof(pdu), &decoded));
}

static void test_encode_holding_registers_response(void) {
    const uint16_t registers[] = {0x000A, 0x0102, 0xFFFF};
    const modlet_read_registers_response_t response = {MODLET_FC_READ_HOLDING_REGISTERS, 3u,
                                                       registers};
    const uint8_t expected[] = {0x03, 0x06, 0x00, 0x0A, 0x01, 0x02, 0xFF, 0xFF};
    uint8_t buf[8];
    size_t len = 0;

    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_read_registers_response_encode(&response, buf, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT(8, (int)len);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, buf, sizeof(expected));
}

static void test_decode_input_registers_response(void) {
    const uint8_t pdu[] = {0x04, 0x06, 0x00, 0x0A, 0x01, 0x02, 0xFF, 0xFF};
    uint16_t registers[3] = {0};
    modlet_read_registers_response_t response;

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_read_registers_response_decode(
                                         pdu, sizeof(pdu), &response, registers, 3u));
    TEST_ASSERT_EQUAL_HEX8(MODLET_FC_READ_INPUT_REGISTERS, response.function);
    TEST_ASSERT_EQUAL_HEX16(3, response.quantity);
    TEST_ASSERT_EQUAL_PTR(registers, response.registers);
    TEST_ASSERT_EQUAL_HEX16(0x000A, registers[0]);
    TEST_ASSERT_EQUAL_HEX16(0x0102, registers[1]);
    TEST_ASSERT_EQUAL_HEX16(0xFFFF, registers[2]);
}

static void test_response_maximum_quantity_round_trip(void) {
    uint16_t input[MODLET_MAX_READ_REGISTERS];
    uint16_t output[MODLET_MAX_READ_REGISTERS] = {0};
    modlet_read_registers_response_t response = {MODLET_FC_READ_HOLDING_REGISTERS,
                                                 MODLET_MAX_READ_REGISTERS, input};
    modlet_read_registers_response_t decoded;
    uint8_t pdu[252];
    size_t len = 0;
    size_t i;

    for (i = 0; i < MODLET_MAX_READ_REGISTERS; i++) {
        input[i] = (uint16_t)(0x1000u + i);
    }

    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_read_registers_response_encode(&response, pdu, sizeof(pdu), &len));
    TEST_ASSERT_EQUAL_INT(252, (int)len);
    TEST_ASSERT_EQUAL_HEX8(0xFA, pdu[1]);

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_read_registers_response_decode(
                                         pdu, len, &decoded, output, MODLET_MAX_READ_REGISTERS));
    TEST_ASSERT_EQUAL_HEX16(MODLET_MAX_READ_REGISTERS, decoded.quantity);
    for (i = 0; i < MODLET_MAX_READ_REGISTERS; i++) {
        TEST_ASSERT_EQUAL_HEX16(input[i], output[i]);
    }
}

static void test_response_quantity_limits(void) {
    const uint8_t none[] = {0x03, 0x00};
    const uint8_t too_many[] = {0x03, 0xFC};
    uint16_t registers[1] = {0};
    modlet_read_registers_response_t response = {MODLET_FC_READ_HOLDING_REGISTERS, 0u, registers};
    modlet_read_registers_response_t decoded;
    uint8_t buf[4];
    size_t len;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_QUANTITY, modlet_read_registers_response_decode(
                                                   none, sizeof(none), &decoded, registers, 1u));
    TEST_ASSERT_EQUAL_INT(
        MODLET_ERR_QUANTITY,
        modlet_read_registers_response_decode(too_many, sizeof(too_many), &decoded, registers, 1u));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_QUANTITY,
                          modlet_read_registers_response_encode(&response, buf, sizeof(buf), &len));
    response.quantity = 126u;
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_QUANTITY,
                          modlet_read_registers_response_encode(&response, buf, sizeof(buf), &len));
}

static void test_response_rejects_odd_byte_count(void) {
    const uint8_t pdu[] = {0x03, 0x03, 0x00, 0x01, 0x00};
    uint16_t registers[2] = {0};
    modlet_read_registers_response_t response;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_MALFORMED, modlet_read_registers_response_decode(
                                                    pdu, sizeof(pdu), &response, registers, 2u));
}

static void test_response_rejects_short_or_long_pdu(void) {
    const uint8_t short_pdu[] = {0x03, 0x04, 0x00, 0x01, 0x00};
    const uint8_t long_pdu[] = {0x03, 0x02, 0x00, 0x01, 0xAA};
    uint16_t registers[2] = {0};
    modlet_read_registers_response_t response;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_TRUNCATED,
                          modlet_read_registers_response_decode(short_pdu, sizeof(short_pdu),
                                                                &response, registers, 2u));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_MALFORMED,
                          modlet_read_registers_response_decode(long_pdu, sizeof(long_pdu),
                                                                &response, registers, 2u));
}

static void test_response_rejects_small_buffer(void) {
    const uint8_t pdu[] = {0x03, 0x04, 0x00, 0x01, 0x00, 0x02};
    uint16_t registers[2] = {0xBEEF, 0xBEEF};
    modlet_read_registers_response_t response;

    TEST_ASSERT_EQUAL_INT(
        MODLET_ERR_BUFFER_TOO_SMALL,
        modlet_read_registers_response_decode(pdu, sizeof(pdu), &response, registers, 1u));
    TEST_ASSERT_EQUAL_HEX16(0xBEEF, registers[0]);
    TEST_ASSERT_EQUAL_HEX16(0xBEEF, registers[1]);
}

static void test_response_encode_rejects_small_buffer(void) {
    const uint16_t registers[] = {0x0001, 0x0002, 0x0003};
    const modlet_read_registers_response_t response = {MODLET_FC_READ_INPUT_REGISTERS, 3u,
                                                       registers};
    uint8_t buf[7] = {0xEE, 0xEE, 0xEE, 0xEE, 0xEE, 0xEE, 0xEE};
    size_t len = 99;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_BUFFER_TOO_SMALL,
                          modlet_read_registers_response_encode(&response, buf, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT(99, (int)len);
    TEST_ASSERT_EQUAL_HEX8(0xEE, buf[0]);
}

static void test_response_rejects_unsupported_function_or_null_registers(void) {
    const uint8_t wrong_function[] = {0x06, 0x02, 0x00, 0x01};
    const uint8_t pdu[] = {0x03, 0x02, 0x00, 0x01};
    uint16_t registers[1] = {0};
    modlet_read_registers_response_t response;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_UNSUPPORTED_FUNCTION,
                          modlet_read_registers_response_decode(
                              wrong_function, sizeof(wrong_function), &response, registers, 1u));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER, modlet_read_registers_response_decode(
                                                       pdu, sizeof(pdu), &response, NULL, 1u));
}

static void test_response_rejects_null_arguments(void) {
    const uint16_t registers[] = {0x0001};
    const modlet_read_registers_response_t response = {MODLET_FC_READ_HOLDING_REGISTERS, 1u,
                                                       registers};
    const uint8_t pdu[] = {0x03, 0x02, 0x00, 0x01};
    uint8_t buf[4];
    uint16_t output[1];
    size_t len;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_read_registers_response_encode(NULL, buf, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_read_registers_response_encode(&response, NULL, 4u, &len));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_read_registers_response_encode(&response, buf, sizeof(buf), NULL));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER, modlet_read_registers_response_decode(
                                                       pdu, sizeof(pdu), NULL, output, 1u));
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_encode_holding_registers_request);
    RUN_TEST(test_encode_input_registers_request_at_address_limit);
    RUN_TEST(test_decode_holding_registers_request);
    RUN_TEST(test_request_quantity_limits);
    RUN_TEST(test_request_rejects_address_overflow);
    RUN_TEST(test_request_rejects_unsupported_function);
    RUN_TEST(test_request_rejects_short_or_long_pdu);
    RUN_TEST(test_request_encode_rejects_small_buffer);
    RUN_TEST(test_request_rejects_null_arguments);
    RUN_TEST(test_encode_holding_registers_response);
    RUN_TEST(test_decode_input_registers_response);
    RUN_TEST(test_response_maximum_quantity_round_trip);
    RUN_TEST(test_response_quantity_limits);
    RUN_TEST(test_response_rejects_odd_byte_count);
    RUN_TEST(test_response_rejects_short_or_long_pdu);
    RUN_TEST(test_response_rejects_small_buffer);
    RUN_TEST(test_response_encode_rejects_small_buffer);
    RUN_TEST(test_response_rejects_unsupported_function_or_null_registers);
    RUN_TEST(test_response_rejects_null_arguments);
    return UNITY_END();
}
