#include <string.h>

#include "modlet/modlet.h"
#include "unity.h"

void setUp(void) {}
void tearDown(void) {}

static void test_encode_request(void) {
    const uint16_t values[] = {0x000Au, 0x0102u};
    const modlet_read_write_registers_request_t request = {
        MODLET_FC_READ_WRITE_MULTIPLE_REGISTERS, 0x0003u, 2u, 0x0001u, 2u, values};
    const uint8_t expected[] = {0x17, 0x00, 0x03, 0x00, 0x02, 0x00, 0x01,
                                0x00, 0x02, 0x04, 0x00, 0x0A, 0x01, 0x02};
    uint8_t buf[14];
    size_t len = 0;

    TEST_ASSERT_EQUAL_INT(
        MODLET_OK, modlet_read_write_registers_request_encode(&request, buf, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT(14, (int)len);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, buf, sizeof(expected));
}

static void test_decode_request(void) {
    const uint8_t pdu[] = {0x17, 0x00, 0x03, 0x00, 0x02, 0x00, 0x01,
                           0x00, 0x02, 0x04, 0x00, 0x0A, 0x01, 0x02};
    modlet_read_write_registers_request_t request;
    uint16_t values[2] = {0};

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_read_write_registers_request_decode(
                                         pdu, sizeof(pdu), &request, values, 2u));
    TEST_ASSERT_EQUAL_HEX8(MODLET_FC_READ_WRITE_MULTIPLE_REGISTERS, request.function);
    TEST_ASSERT_EQUAL_HEX16(0x0003, request.read_start);
    TEST_ASSERT_EQUAL_HEX16(2, request.read_quantity);
    TEST_ASSERT_EQUAL_HEX16(0x0001, request.write_start);
    TEST_ASSERT_EQUAL_HEX16(2, request.write_quantity);
    TEST_ASSERT_EQUAL_PTR(values, request.values);
    TEST_ASSERT_EQUAL_HEX16(0x000A, values[0]);
    TEST_ASSERT_EQUAL_HEX16(0x0102, values[1]);
}

static void test_request_maximum_round_trip(void) {
    uint16_t input[MODLET_MAX_FC17_WRITE_REGISTERS];
    uint16_t output[MODLET_MAX_FC17_WRITE_REGISTERS] = {0};
    const modlet_read_write_registers_request_t request = {
        MODLET_FC_READ_WRITE_MULTIPLE_REGISTERS, 0u,   MODLET_MAX_READ_REGISTERS, 0u,
        MODLET_MAX_FC17_WRITE_REGISTERS,         input};
    modlet_read_write_registers_request_t decoded;
    uint8_t pdu[252];
    size_t len = 0;
    size_t i;

    for (i = 0; i < MODLET_MAX_FC17_WRITE_REGISTERS; i++) {
        input[i] = (uint16_t)(i * 257u + 1u);
    }

    TEST_ASSERT_EQUAL_INT(
        MODLET_OK, modlet_read_write_registers_request_encode(&request, pdu, sizeof(pdu), &len));
    TEST_ASSERT_EQUAL_INT(252, (int)len);
    TEST_ASSERT_EQUAL_HEX8(242, pdu[9]);

    TEST_ASSERT_EQUAL_INT(
        MODLET_OK, modlet_read_write_registers_request_decode(pdu, len, &decoded, output,
                                                              MODLET_MAX_FC17_WRITE_REGISTERS));
    TEST_ASSERT_EQUAL_HEX16(MODLET_MAX_READ_REGISTERS, decoded.read_quantity);
    TEST_ASSERT_EQUAL_HEX16(MODLET_MAX_FC17_WRITE_REGISTERS, decoded.write_quantity);
    TEST_ASSERT_EQUAL_HEX16_ARRAY(input, output, MODLET_MAX_FC17_WRITE_REGISTERS);
}

static void test_request_quantity_limits(void) {
    uint16_t values[1] = {0};
    modlet_read_write_registers_request_t request = {
        MODLET_FC_READ_WRITE_MULTIPLE_REGISTERS, 0u, 0u, 0u, 1u, values};
    const uint8_t read_none[] = {0x17, 0x00, 0x00, 0x00, 0x00, 0x00,
                                 0x00, 0x00, 0x01, 0x02, 0x00, 0x01};
    const uint8_t read_too_many[] = {0x17, 0x00, 0x00, 0x00, 0x7E, 0x00,
                                     0x00, 0x00, 0x01, 0x02, 0x00, 0x01};
    const uint8_t write_none[] = {0x17, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00};
    const uint8_t write_too_many[] = {0x17, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x7A, 0xF4};
    modlet_read_write_registers_request_t decoded;
    uint8_t buf[252];
    size_t len;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_QUANTITY,
                          modlet_read_write_registers_request_decode(read_none, sizeof(read_none),
                                                                     &decoded, values, 1u));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_QUANTITY,
                          modlet_read_write_registers_request_decode(
                              read_too_many, sizeof(read_too_many), &decoded, values, 1u));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_QUANTITY, modlet_read_write_registers_request_encode(
                                                   &request, buf, sizeof(buf), &len));

    request.read_quantity = 1u;
    request.write_quantity = 0u;
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_QUANTITY, modlet_read_write_registers_request_encode(
                                                   &request, buf, sizeof(buf), &len));
    request.write_quantity = MODLET_MAX_FC17_WRITE_REGISTERS + 1u;
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_QUANTITY, modlet_read_write_registers_request_encode(
                                                   &request, buf, sizeof(buf), &len));

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_QUANTITY,
                          modlet_read_write_registers_request_decode(write_none, sizeof(write_none),
                                                                     &decoded, values, 1u));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_QUANTITY,
                          modlet_read_write_registers_request_decode(
                              write_too_many, sizeof(write_too_many), &decoded, values, 1u));
}

static void test_request_rejects_address_overflow(void) {
    const uint16_t values[] = {0x0001u, 0x0002u};
    const uint8_t read_overflow[] = {0x17, 0xFF, 0xFF, 0x00, 0x02, 0x00,
                                     0x00, 0x00, 0x01, 0x02, 0x00, 0x01};
    const uint8_t write_overflow[] = {0x17, 0x00, 0x00, 0x00, 0x01, 0xFF, 0xFF,
                                      0x00, 0x02, 0x04, 0x00, 0x01, 0x00, 0x02};
    modlet_read_write_registers_request_t request = {
        MODLET_FC_READ_WRITE_MULTIPLE_REGISTERS, 0xFFFFu, 2u, 0u, 1u, values};
    modlet_read_write_registers_request_t decoded;
    uint8_t buf[14];
    uint16_t output[2];
    size_t len;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_ADDRESS,
                          modlet_read_write_registers_request_decode(
                              read_overflow, sizeof(read_overflow), &decoded, output, 2u));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_ADDRESS,
                          modlet_read_write_registers_request_decode(
                              write_overflow, sizeof(write_overflow), &decoded, output, 2u));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_ADDRESS, modlet_read_write_registers_request_encode(
                                                  &request, buf, sizeof(buf), &len));

    request.read_start = 0u;
    request.write_start = 0xFFFFu;
    request.write_quantity = 2u;
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_ADDRESS, modlet_read_write_registers_request_encode(
                                                  &request, buf, sizeof(buf), &len));
}

static void test_request_rejects_byte_count_mismatch(void) {
    const uint8_t short_count[] = {0x17, 0x00, 0x00, 0x00, 0x01, 0x00,
                                   0x00, 0x00, 0x02, 0x02, 0x00, 0x01};
    const uint8_t long_count[] = {0x17, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00,
                                  0x00, 0x01, 0x04, 0x00, 0x01, 0x00, 0x02};
    modlet_read_write_registers_request_t decoded;
    uint16_t values[3] = {0};

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_MALFORMED,
                          modlet_read_write_registers_request_decode(
                              short_count, sizeof(short_count), &decoded, values, 3u));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_MALFORMED,
                          modlet_read_write_registers_request_decode(long_count, sizeof(long_count),
                                                                     &decoded, values, 3u));
}

static void test_request_rejects_short_or_long_pdu(void) {
    const uint8_t short_pdu[] = {0x17, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00,
                                 0x00, 0x02, 0x04, 0x00, 0x01, 0x02};
    const uint8_t long_pdu[] = {0x17, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00,
                                0x02, 0x04, 0x00, 0x01, 0x00, 0x02, 0xAA};
    modlet_read_write_registers_request_t decoded;
    uint16_t values[2] = {0};

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_TRUNCATED,
                          modlet_read_write_registers_request_decode(short_pdu, sizeof(short_pdu),
                                                                     &decoded, values, 2u));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_MALFORMED,
                          modlet_read_write_registers_request_decode(long_pdu, sizeof(long_pdu),
                                                                     &decoded, values, 2u));
}

static void test_request_accepts_address_range_ending_at_maximum(void) {
    const uint16_t values[] = {0x1234u};
    const uint8_t expected[] = {0x17, 0xFF, 0xFF, 0x00, 0x01, 0xFF,
                                0xFF, 0x00, 0x01, 0x02, 0x12, 0x34};
    const modlet_read_write_registers_request_t request = {
        MODLET_FC_READ_WRITE_MULTIPLE_REGISTERS, 0xFFFFu, 1u, 0xFFFFu, 1u, values};
    modlet_read_write_registers_request_t decoded;
    uint16_t output[1] = {0};
    uint8_t pdu[sizeof(expected)];
    size_t len = 0;

    TEST_ASSERT_EQUAL_INT(
        MODLET_OK, modlet_read_write_registers_request_encode(&request, pdu, sizeof(pdu), &len));
    TEST_ASSERT_EQUAL_INT((int)sizeof(expected), (int)len);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, pdu, sizeof(expected));
    TEST_ASSERT_EQUAL_INT(
        MODLET_OK, modlet_read_write_registers_request_decode(pdu, len, &decoded, output, 1u));
    TEST_ASSERT_EQUAL_HEX16(0xFFFFu, decoded.read_start);
    TEST_ASSERT_EQUAL_HEX16(0xFFFFu, decoded.write_start);
    TEST_ASSERT_EQUAL_HEX16(0x1234u, output[0]);
}

static void test_request_rejects_each_truncated_prefix(void) {
    const uint8_t pdu[] = {0x17, 0xFF, 0xFF, 0x00, 0x01, 0xFF, 0xFF, 0x00, 0x01, 0x02, 0x12, 0x34};
    modlet_read_write_registers_request_t decoded;
    uint16_t output[1];
    size_t len;

    for (len = 0u; len < sizeof(pdu); len++) {
        TEST_ASSERT_EQUAL_INT(MODLET_ERR_TRUNCATED, modlet_read_write_registers_request_decode(
                                                        pdu, len, &decoded, output, 1u));
    }
}

static void test_request_encode_rejects_small_buffer(void) {
    const uint16_t values[] = {0x000Au, 0x0102u};
    const modlet_read_write_registers_request_t request = {
        MODLET_FC_READ_WRITE_MULTIPLE_REGISTERS, 0u, 2u, 0u, 2u, values};
    uint8_t buf[14];
    size_t len = 99;

    memset(buf, 0xEE, sizeof(buf));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_BUFFER_TOO_SMALL,
                          modlet_read_write_registers_request_encode(&request, buf, 13u, &len));
    TEST_ASSERT_EQUAL_INT(99, (int)len);
    TEST_ASSERT_EQUAL_HEX8(0xEE, buf[0]);
}

static void test_request_decode_rejects_small_buffer(void) {
    const uint8_t pdu[] = {0x17, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00,
                           0x00, 0x02, 0x04, 0x00, 0x01, 0x00, 0x02};
    modlet_read_write_registers_request_t decoded;
    uint16_t values[2] = {0xEEEEu, 0xEEEEu};

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_BUFFER_TOO_SMALL, modlet_read_write_registers_request_decode(
                                                           pdu, sizeof(pdu), &decoded, values, 1u));
    TEST_ASSERT_EQUAL_HEX16(0xEEEE, values[0]);
    TEST_ASSERT_EQUAL_HEX16(0xEEEE, values[1]);
}

static void test_request_rejects_null_arguments(void) {
    const uint16_t values[] = {0x0001u};
    const modlet_read_write_registers_request_t request = {
        MODLET_FC_READ_WRITE_MULTIPLE_REGISTERS, 0u, 1u, 0u, 1u, values};
    const uint8_t pdu[] = {0x17, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01, 0x02, 0x00, 0x01};
    modlet_read_write_registers_request_t decoded;
    uint8_t buf[12];
    uint16_t output[1];
    size_t len;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_read_write_registers_request_encode(NULL, buf, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER, modlet_read_write_registers_request_encode(
                                                       &request, NULL, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER, modlet_read_write_registers_request_encode(
                                                       &request, buf, sizeof(buf), NULL));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER, modlet_read_write_registers_request_decode(
                                                       pdu, sizeof(pdu), NULL, output, 1u));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER, modlet_read_write_registers_request_decode(
                                                       NULL, sizeof(pdu), &decoded, output, 1u));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER, modlet_read_write_registers_request_decode(
                                                       pdu, sizeof(pdu), &decoded, NULL, 1u));
}

static void test_request_rejects_unsupported_function(void) {
    const uint16_t values[] = {0x0001u};
    const uint8_t pdu[] = {0x10, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01, 0x02, 0x00, 0x01};
    const modlet_read_write_registers_request_t request = {
        MODLET_FC_WRITE_MULTIPLE_REGISTERS, 0u, 1u, 0u, 1u, values};
    modlet_read_write_registers_request_t decoded;
    uint8_t buf[12];
    uint16_t output[1];
    size_t len;

    TEST_ASSERT_EQUAL_INT(
        MODLET_ERR_UNSUPPORTED_FUNCTION,
        modlet_read_write_registers_request_decode(pdu, sizeof(pdu), &decoded, output, 1u));
    TEST_ASSERT_EQUAL_INT(
        MODLET_ERR_UNSUPPORTED_FUNCTION,
        modlet_read_write_registers_request_encode(&request, buf, sizeof(buf), &len));
}

static void test_encode_response(void) {
    const uint16_t registers[] = {0x1234u, 0xABCDu};
    const modlet_read_write_registers_response_t response = {
        MODLET_FC_READ_WRITE_MULTIPLE_REGISTERS, 2u, registers};
    const uint8_t expected[] = {0x17, 0x04, 0x12, 0x34, 0xAB, 0xCD};
    uint8_t buf[6];
    size_t len = 0;

    TEST_ASSERT_EQUAL_INT(
        MODLET_OK, modlet_read_write_registers_response_encode(&response, buf, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT(6, (int)len);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, buf, sizeof(expected));
}

static void test_decode_response(void) {
    const uint8_t pdu[] = {0x17, 0x04, 0x12, 0x34, 0xAB, 0xCD};
    modlet_read_write_registers_response_t response;
    uint16_t registers[2] = {0};

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_read_write_registers_response_decode(
                                         pdu, sizeof(pdu), &response, registers, 2u));
    TEST_ASSERT_EQUAL_HEX8(MODLET_FC_READ_WRITE_MULTIPLE_REGISTERS, response.function);
    TEST_ASSERT_EQUAL_HEX16(2, response.quantity);
    TEST_ASSERT_EQUAL_PTR(registers, response.registers);
    TEST_ASSERT_EQUAL_HEX16(0x1234, registers[0]);
    TEST_ASSERT_EQUAL_HEX16(0xABCD, registers[1]);
}

static void test_response_maximum_round_trip(void) {
    uint16_t input[MODLET_MAX_READ_REGISTERS];
    uint16_t output[MODLET_MAX_READ_REGISTERS] = {0};
    const modlet_read_write_registers_response_t response = {
        MODLET_FC_READ_WRITE_MULTIPLE_REGISTERS, MODLET_MAX_READ_REGISTERS, input};
    modlet_read_write_registers_response_t decoded;
    uint8_t pdu[252];
    size_t len = 0;
    size_t i;

    for (i = 0; i < MODLET_MAX_READ_REGISTERS; i++) {
        input[i] = (uint16_t)(i * 251u + 3u);
    }

    TEST_ASSERT_EQUAL_INT(
        MODLET_OK, modlet_read_write_registers_response_encode(&response, pdu, sizeof(pdu), &len));
    TEST_ASSERT_EQUAL_INT(252, (int)len);
    TEST_ASSERT_EQUAL_HEX8(250, pdu[1]);

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_read_write_registers_response_decode(
                                         pdu, len, &decoded, output, MODLET_MAX_READ_REGISTERS));
    TEST_ASSERT_EQUAL_HEX16(MODLET_MAX_READ_REGISTERS, decoded.quantity);
    TEST_ASSERT_EQUAL_HEX16_ARRAY(input, output, MODLET_MAX_READ_REGISTERS);
}

static void test_response_quantity_limits(void) {
    const uint16_t registers[] = {0x1234u};
    const uint8_t none[] = {0x17, 0x00};
    const uint8_t too_many[] = {0x17, 0xFC};
    modlet_read_write_registers_response_t response = {MODLET_FC_READ_WRITE_MULTIPLE_REGISTERS, 0u,
                                                       registers};
    modlet_read_write_registers_response_t decoded;
    uint8_t buf[252];
    uint16_t output[1];
    size_t len;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_QUANTITY, modlet_read_write_registers_response_decode(
                                                   none, sizeof(none), &decoded, output, 1u));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_QUANTITY,
                          modlet_read_write_registers_response_decode(too_many, sizeof(too_many),
                                                                      &decoded, output, 1u));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_QUANTITY, modlet_read_write_registers_response_encode(
                                                   &response, buf, sizeof(buf), &len));

    response.quantity = MODLET_MAX_READ_REGISTERS + 1u;
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_QUANTITY, modlet_read_write_registers_response_encode(
                                                   &response, buf, sizeof(buf), &len));
}

static void test_response_rejects_odd_byte_count(void) {
    const uint8_t pdu[] = {0x17, 0x03, 0x00, 0x00, 0x00};
    modlet_read_write_registers_response_t response;
    uint16_t registers[2] = {0};

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_MALFORMED, modlet_read_write_registers_response_decode(
                                                    pdu, sizeof(pdu), &response, registers, 2u));
}

static void test_response_rejects_short_or_long_pdu(void) {
    const uint8_t short_pdu[] = {0x17, 0x04, 0x12, 0x34};
    const uint8_t long_pdu[] = {0x17, 0x02, 0x12, 0x34, 0xAA};
    modlet_read_write_registers_response_t response;
    uint16_t registers[2] = {0};

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_TRUNCATED,
                          modlet_read_write_registers_response_decode(short_pdu, sizeof(short_pdu),
                                                                      &response, registers, 2u));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_MALFORMED,
                          modlet_read_write_registers_response_decode(long_pdu, sizeof(long_pdu),
                                                                      &response, registers, 2u));
}

static void test_response_accepts_minimum_quantity_and_rejects_each_truncated_prefix(void) {
    const uint8_t pdu[] = {0x17, 0x02, 0x12, 0x34};
    const uint16_t input[] = {0x1234u};
    const modlet_read_write_registers_response_t response = {
        MODLET_FC_READ_WRITE_MULTIPLE_REGISTERS, 1u, input};
    modlet_read_write_registers_response_t decoded;
    uint16_t output[1] = {0};
    uint8_t encoded[sizeof(pdu)];
    size_t len = 0;
    size_t prefix_len;

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_read_write_registers_response_encode(
                                         &response, encoded, sizeof(encoded), &len));
    TEST_ASSERT_EQUAL_INT((int)sizeof(pdu), (int)len);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(pdu, encoded, sizeof(pdu));
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_read_write_registers_response_decode(
                                         pdu, sizeof(pdu), &decoded, output, 1u));
    TEST_ASSERT_EQUAL_HEX16(0x1234u, output[0]);

    for (prefix_len = 0u; prefix_len < sizeof(pdu); prefix_len++) {
        TEST_ASSERT_EQUAL_INT(MODLET_ERR_TRUNCATED, modlet_read_write_registers_response_decode(
                                                        pdu, prefix_len, &decoded, output, 1u));
    }
}

static void test_response_encode_rejects_small_buffer(void) {
    const uint16_t registers[] = {0x1234u, 0xABCDu};
    const modlet_read_write_registers_response_t response = {
        MODLET_FC_READ_WRITE_MULTIPLE_REGISTERS, 2u, registers};
    uint8_t buf[6];
    size_t len = 99;

    memset(buf, 0xEE, sizeof(buf));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_BUFFER_TOO_SMALL,
                          modlet_read_write_registers_response_encode(&response, buf, 5u, &len));
    TEST_ASSERT_EQUAL_INT(99, (int)len);
    TEST_ASSERT_EQUAL_HEX8(0xEE, buf[0]);
}

static void test_response_decode_rejects_small_buffer(void) {
    const uint8_t pdu[] = {0x17, 0x04, 0x12, 0x34, 0xAB, 0xCD};
    modlet_read_write_registers_response_t response;
    uint16_t registers[2] = {0xEEEEu, 0xEEEEu};

    TEST_ASSERT_EQUAL_INT(
        MODLET_ERR_BUFFER_TOO_SMALL,
        modlet_read_write_registers_response_decode(pdu, sizeof(pdu), &response, registers, 1u));
    TEST_ASSERT_EQUAL_HEX16(0xEEEE, registers[0]);
    TEST_ASSERT_EQUAL_HEX16(0xEEEE, registers[1]);
}

static void test_response_rejects_null_arguments(void) {
    const uint16_t registers[] = {0x1234u};
    const modlet_read_write_registers_response_t response = {
        MODLET_FC_READ_WRITE_MULTIPLE_REGISTERS, 1u, registers};
    const uint8_t pdu[] = {0x17, 0x02, 0x12, 0x34};
    modlet_read_write_registers_response_t decoded;
    uint8_t buf[4];
    uint16_t output[1];
    size_t len;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER, modlet_read_write_registers_response_encode(
                                                       NULL, buf, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER, modlet_read_write_registers_response_encode(
                                                       &response, NULL, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER, modlet_read_write_registers_response_encode(
                                                       &response, buf, sizeof(buf), NULL));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER, modlet_read_write_registers_response_decode(
                                                       pdu, sizeof(pdu), NULL, output, 1u));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER, modlet_read_write_registers_response_decode(
                                                       NULL, sizeof(pdu), &decoded, output, 1u));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER, modlet_read_write_registers_response_decode(
                                                       pdu, sizeof(pdu), &decoded, NULL, 1u));
}

static void test_response_rejects_unsupported_function(void) {
    const uint16_t registers[] = {0x1234u};
    const uint8_t pdu[] = {0x03, 0x02, 0x12, 0x34};
    const modlet_read_write_registers_response_t response = {MODLET_FC_READ_HOLDING_REGISTERS, 1u,
                                                             registers};
    modlet_read_write_registers_response_t decoded;
    uint8_t buf[4];
    uint16_t output[1];
    size_t len;

    TEST_ASSERT_EQUAL_INT(
        MODLET_ERR_UNSUPPORTED_FUNCTION,
        modlet_read_write_registers_response_decode(pdu, sizeof(pdu), &decoded, output, 1u));
    TEST_ASSERT_EQUAL_INT(
        MODLET_ERR_UNSUPPORTED_FUNCTION,
        modlet_read_write_registers_response_encode(&response, buf, sizeof(buf), &len));
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_encode_request);
    RUN_TEST(test_decode_request);
    RUN_TEST(test_request_maximum_round_trip);
    RUN_TEST(test_request_quantity_limits);
    RUN_TEST(test_request_rejects_address_overflow);
    RUN_TEST(test_request_rejects_byte_count_mismatch);
    RUN_TEST(test_request_rejects_short_or_long_pdu);
    RUN_TEST(test_request_accepts_address_range_ending_at_maximum);
    RUN_TEST(test_request_rejects_each_truncated_prefix);
    RUN_TEST(test_request_encode_rejects_small_buffer);
    RUN_TEST(test_request_decode_rejects_small_buffer);
    RUN_TEST(test_request_rejects_null_arguments);
    RUN_TEST(test_request_rejects_unsupported_function);
    RUN_TEST(test_encode_response);
    RUN_TEST(test_decode_response);
    RUN_TEST(test_response_maximum_round_trip);
    RUN_TEST(test_response_quantity_limits);
    RUN_TEST(test_response_rejects_odd_byte_count);
    RUN_TEST(test_response_rejects_short_or_long_pdu);
    RUN_TEST(test_response_accepts_minimum_quantity_and_rejects_each_truncated_prefix);
    RUN_TEST(test_response_encode_rejects_small_buffer);
    RUN_TEST(test_response_decode_rejects_small_buffer);
    RUN_TEST(test_response_rejects_null_arguments);
    RUN_TEST(test_response_rejects_unsupported_function);
    return UNITY_END();
}
