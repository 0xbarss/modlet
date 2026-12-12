#include "modlet/modlet.h"
#include "unity.h"

void setUp(void) {}
void tearDown(void) {}

static void test_encode_write_multiple_coils_request(void) {
    const u8 values[] = {0xCD, 0x01};
    const modlet_write_multiple_coils_request_t request = {MODLET_FC_WRITE_MULTIPLE_COILS, 0x0013u,
                                                           10u, values};
    const u8 expected[] = {0x0F, 0x00, 0x13, 0x00, 0x0A, 0x02, 0xCD, 0x01};
    u8 buf[8];
    usize len = 0;

    TEST_ASSERT_EQUAL_INT(
        MODLET_OK, modlet_write_multiple_coils_request_encode(&request, buf, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT(8, (int)len);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, buf, sizeof(expected));
}

static void test_coils_encode_clears_padding_bits(void) {
    const u8 values[] = {0xFF, 0xFF};
    const modlet_write_multiple_coils_request_t request = {MODLET_FC_WRITE_MULTIPLE_COILS, 0u, 10u,
                                                           values};
    const u8 expected[] = {0x0F, 0x00, 0x00, 0x00, 0x0A, 0x02, 0xFF, 0x03};
    u8 buf[8];
    usize len = 0;

    TEST_ASSERT_EQUAL_INT(
        MODLET_OK, modlet_write_multiple_coils_request_encode(&request, buf, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, buf, sizeof(expected));
    TEST_ASSERT_EQUAL_HEX8(0xFF, values[1]);
}

static void test_decode_write_multiple_coils_request(void) {
    const u8 pdu[] = {0x0F, 0x00, 0x13, 0x00, 0x0A, 0x02, 0xCD, 0x01};
    modlet_write_multiple_coils_request_t request;
    u8 values[2] = {0};

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_write_multiple_coils_request_decode(
                                         pdu, sizeof(pdu), &request, values, sizeof(values)));
    TEST_ASSERT_EQUAL_HEX8(MODLET_FC_WRITE_MULTIPLE_COILS, request.function);
    TEST_ASSERT_EQUAL_HEX16(0x0013, request.start);
    TEST_ASSERT_EQUAL_HEX16(10, request.quantity);
    TEST_ASSERT_EQUAL_PTR(values, request.values);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(values, request.values, 2);
    TEST_ASSERT_EQUAL_HEX8(0xCD, values[0]);
    TEST_ASSERT_EQUAL_HEX8(0x01, values[1]);
}

static void test_coils_decode_clears_padding_bits(void) {
    const u8 pdu[] = {0x0F, 0x00, 0x00, 0x00, 0x0A, 0x02, 0xFF, 0xFF};
    modlet_write_multiple_coils_request_t request;
    u8 values[2] = {0};

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_write_multiple_coils_request_decode(
                                         pdu, sizeof(pdu), &request, values, sizeof(values)));
    TEST_ASSERT_EQUAL_HEX8(0xFF, values[0]);
    TEST_ASSERT_EQUAL_HEX8(0x03, values[1]);
}

static void test_coils_maximum_quantity_round_trip(void) {
    u8 input[MODLET_MAX_WRITE_COILS / 8u];
    u8 output[MODLET_MAX_WRITE_COILS / 8u] = {0};
    const modlet_write_multiple_coils_request_t request = {MODLET_FC_WRITE_MULTIPLE_COILS, 0u,
                                                           MODLET_MAX_WRITE_COILS, input};
    modlet_write_multiple_coils_request_t decoded;
    u8 pdu[252];
    usize len = 0;
    usize i;

    for (i = 0; i < sizeof(input); i++) {
        input[i] = (u8)(i * 5u + 3u);
    }

    TEST_ASSERT_EQUAL_INT(
        MODLET_OK, modlet_write_multiple_coils_request_encode(&request, pdu, sizeof(pdu), &len));
    TEST_ASSERT_EQUAL_INT(252, (int)len);
    TEST_ASSERT_EQUAL_HEX8(246, pdu[5]);

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_write_multiple_coils_request_decode(
                                         pdu, len, &decoded, output, sizeof(output)));
    TEST_ASSERT_EQUAL_HEX16(MODLET_MAX_WRITE_COILS, decoded.quantity);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(input, output, sizeof(input));
}

static void test_coils_quantity_limits(void) {
    u8 values[1] = {0};
    const modlet_write_multiple_coils_request_t request = {MODLET_FC_WRITE_MULTIPLE_COILS, 0u, 0u,
                                                           values};
    const u8 none[] = {0x0F, 0x00, 0x00, 0x00, 0x00, 0x00};
    const u8 too_many[] = {0x0F, 0x00, 0x00, 0x07, 0xB1, 0x00};
    modlet_write_multiple_coils_request_t decoded;
    u8 buf[252];
    usize len;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_QUANTITY, modlet_write_multiple_coils_request_decode(
                                                   none, sizeof(none), &decoded, values, 1u));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_QUANTITY,
                          modlet_write_multiple_coils_request_decode(too_many, sizeof(too_many),
                                                                     &decoded, values, 1u));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_QUANTITY, modlet_write_multiple_coils_request_encode(
                                                   &request, buf, sizeof(buf), &len));
}

static void test_coils_rejects_address_overflow(void) {
    const u8 values[] = {0x01, 0x00};
    const u8 pdu[] = {0x0F, 0xFF, 0xFF, 0x00, 0x02, 0x01, 0x00};
    const modlet_write_multiple_coils_request_t request = {MODLET_FC_WRITE_MULTIPLE_COILS, 0xFFFFu,
                                                           2u, values};
    modlet_write_multiple_coils_request_t decoded;
    u8 buf[7];
    u8 output[1];
    usize len;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_ADDRESS,
                          modlet_write_multiple_coils_request_decode(pdu, sizeof(pdu), &decoded,
                                                                     output, sizeof(output)));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_ADDRESS, modlet_write_multiple_coils_request_encode(
                                                  &request, buf, sizeof(buf), &len));
}

static void test_coils_rejects_byte_count_mismatch(void) {
    const u8 short_count[] = {0x0F, 0x00, 0x00, 0x00, 0x0A, 0x01, 0x00};
    const u8 long_count[] = {0x0F, 0x00, 0x00, 0x00, 0x0A, 0x03, 0x00, 0x00, 0x00};
    modlet_write_multiple_coils_request_t decoded;
    u8 values[3] = {0};

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_MALFORMED,
                          modlet_write_multiple_coils_request_decode(
                              short_count, sizeof(short_count), &decoded, values, sizeof(values)));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_MALFORMED,
                          modlet_write_multiple_coils_request_decode(
                              long_count, sizeof(long_count), &decoded, values, sizeof(values)));
}

static void test_coils_rejects_short_or_long_pdu(void) {
    const u8 short_pdu[] = {0x0F, 0x00, 0x00, 0x00, 0x0A, 0x02, 0xCD};
    const u8 long_pdu[] = {0x0F, 0x00, 0x00, 0x00, 0x0A, 0x02, 0xCD, 0x01, 0xAA};
    modlet_write_multiple_coils_request_t decoded;
    u8 values[2] = {0};

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_TRUNCATED,
                          modlet_write_multiple_coils_request_decode(
                              short_pdu, sizeof(short_pdu), &decoded, values, sizeof(values)));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_MALFORMED,
                          modlet_write_multiple_coils_request_decode(
                              long_pdu, sizeof(long_pdu), &decoded, values, sizeof(values)));
}

static void test_coils_encode_rejects_small_buffer(void) {
    const u8 values[] = {0xCD, 0x01};
    const modlet_write_multiple_coils_request_t request = {MODLET_FC_WRITE_MULTIPLE_COILS, 0u, 10u,
                                                           values};
    u8 buf[8] = {0xEE, 0xEE, 0xEE, 0xEE, 0xEE, 0xEE, 0xEE, 0xEE};
    usize len = 99;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_BUFFER_TOO_SMALL,
                          modlet_write_multiple_coils_request_encode(&request, buf, 7u, &len));
    TEST_ASSERT_EQUAL_INT(99, (int)len);
    TEST_ASSERT_EQUAL_HEX8(0xEE, buf[0]);
}

static void test_coils_decode_rejects_small_buffer(void) {
    const u8 pdu[] = {0x0F, 0x00, 0x00, 0x00, 0x0A, 0x02, 0xCD, 0x01};
    modlet_write_multiple_coils_request_t decoded;
    u8 values[2] = {0xEE, 0xEE};

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_BUFFER_TOO_SMALL, modlet_write_multiple_coils_request_decode(
                                                           pdu, sizeof(pdu), &decoded, values, 1u));
    TEST_ASSERT_EQUAL_HEX8(0xEE, values[0]);
    TEST_ASSERT_EQUAL_HEX8(0xEE, values[1]);
}

static void test_coils_rejects_null_arguments(void) {
    const u8 values[] = {0x01};
    const modlet_write_multiple_coils_request_t request = {MODLET_FC_WRITE_MULTIPLE_COILS, 0u, 1u,
                                                           values};
    const u8 pdu[] = {0x0F, 0x00, 0x00, 0x00, 0x01, 0x01, 0x01};
    modlet_write_multiple_coils_request_t decoded;
    u8 buf[7];
    u8 output[1];
    usize len;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_write_multiple_coils_request_encode(NULL, buf, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER, modlet_write_multiple_coils_request_encode(
                                                       &request, NULL, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER, modlet_write_multiple_coils_request_encode(
                                                       &request, buf, sizeof(buf), NULL));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER, modlet_write_multiple_coils_request_decode(
                                                       pdu, sizeof(pdu), NULL, output, 1u));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER, modlet_write_multiple_coils_request_decode(
                                                       NULL, sizeof(pdu), &decoded, output, 1u));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER, modlet_write_multiple_coils_request_decode(
                                                       pdu, sizeof(pdu), &decoded, NULL, 1u));
}

static void test_coils_rejects_unsupported_function(void) {
    const u8 values[] = {0x01};
    const u8 pdu[] = {0x10, 0x00, 0x00, 0x00, 0x01, 0x02, 0x00, 0x01};
    const modlet_write_multiple_coils_request_t request = {MODLET_FC_WRITE_MULTIPLE_REGISTERS, 0u,
                                                           1u, values};
    modlet_write_multiple_coils_request_t decoded;
    u8 buf[8];
    u8 output[1];
    usize len;

    TEST_ASSERT_EQUAL_INT(
        MODLET_ERR_UNSUPPORTED_FUNCTION,
        modlet_write_multiple_coils_request_decode(pdu, sizeof(pdu), &decoded, output, 1u));
    TEST_ASSERT_EQUAL_INT(
        MODLET_ERR_UNSUPPORTED_FUNCTION,
        modlet_write_multiple_coils_request_encode(&request, buf, sizeof(buf), &len));
}

static void test_encode_write_multiple_registers_request(void) {
    const u16 values[] = {0x000Au, 0x0102u};
    const modlet_write_multiple_registers_request_t request = {MODLET_FC_WRITE_MULTIPLE_REGISTERS,
                                                               0x0001u, 2u, values};
    const u8 expected[] = {0x10, 0x00, 0x01, 0x00, 0x02, 0x04, 0x00, 0x0A, 0x01, 0x02};
    u8 buf[10];
    usize len = 0;

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_write_multiple_registers_request_encode(
                                         &request, buf, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT(10, (int)len);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, buf, sizeof(expected));
}

static void test_decode_write_multiple_registers_request(void) {
    const u8 pdu[] = {0x10, 0x00, 0x01, 0x00, 0x02, 0x04, 0x00, 0x0A, 0x01, 0x02};
    modlet_write_multiple_registers_request_t request;
    u16 values[2] = {0};

    TEST_ASSERT_EQUAL_INT(
        MODLET_OK, modlet_write_multiple_registers_request_decode(
                       pdu, sizeof(pdu), &request, values, sizeof(values) / sizeof(values[0])));
    TEST_ASSERT_EQUAL_HEX8(MODLET_FC_WRITE_MULTIPLE_REGISTERS, request.function);
    TEST_ASSERT_EQUAL_HEX16(0x0001, request.start);
    TEST_ASSERT_EQUAL_HEX16(2, request.quantity);
    TEST_ASSERT_EQUAL_PTR(values, request.values);
    TEST_ASSERT_EQUAL_HEX16(0x000A, values[0]);
    TEST_ASSERT_EQUAL_HEX16(0x0102, values[1]);
}

static void test_registers_maximum_quantity_round_trip(void) {
    u16 input[MODLET_MAX_WRITE_REGISTERS];
    u16 output[MODLET_MAX_WRITE_REGISTERS] = {0};
    const modlet_write_multiple_registers_request_t request = {
        MODLET_FC_WRITE_MULTIPLE_REGISTERS, 0u, MODLET_MAX_WRITE_REGISTERS, input};
    modlet_write_multiple_registers_request_t decoded;
    u8 pdu[252];
    usize len = 0;
    usize i;

    for (i = 0; i < MODLET_MAX_WRITE_REGISTERS; i++) {
        input[i] = (u16)(i * 257u + 1u);
    }

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_write_multiple_registers_request_encode(
                                         &request, pdu, sizeof(pdu), &len));
    TEST_ASSERT_EQUAL_INT(252, (int)len);
    TEST_ASSERT_EQUAL_HEX8(246, pdu[5]);

    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_write_multiple_registers_request_decode(
                              pdu, len, &decoded, output, sizeof(output) / sizeof(output[0])));
    TEST_ASSERT_EQUAL_HEX16(MODLET_MAX_WRITE_REGISTERS, decoded.quantity);
    TEST_ASSERT_EQUAL_HEX16_ARRAY(input, output, MODLET_MAX_WRITE_REGISTERS);
}

static void test_registers_quantity_limits(void) {
    u16 values[1] = {0};
    const modlet_write_multiple_registers_request_t request = {MODLET_FC_WRITE_MULTIPLE_REGISTERS,
                                                               0u, 0u, values};
    const u8 none[] = {0x10, 0x00, 0x00, 0x00, 0x00, 0x00};
    const u8 too_many[] = {0x10, 0x00, 0x00, 0x00, 0x7C, 0xF8};
    modlet_write_multiple_registers_request_t decoded;
    u8 buf[252];
    usize len;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_QUANTITY, modlet_write_multiple_registers_request_decode(
                                                   none, sizeof(none), &decoded, values, 1u));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_QUANTITY,
                          modlet_write_multiple_registers_request_decode(too_many, sizeof(too_many),
                                                                         &decoded, values, 1u));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_QUANTITY, modlet_write_multiple_registers_request_encode(
                                                   &request, buf, sizeof(buf), &len));
}

static void test_registers_rejects_address_overflow(void) {
    const u16 values[] = {0x0001u, 0x0002u};
    const u8 pdu[] = {0x10, 0xFF, 0xFF, 0x00, 0x02, 0x04, 0x00, 0x01, 0x00, 0x02};
    const modlet_write_multiple_registers_request_t request = {MODLET_FC_WRITE_MULTIPLE_REGISTERS,
                                                               0xFFFFu, 2u, values};
    modlet_write_multiple_registers_request_t decoded;
    u8 buf[10];
    u16 output[2];
    usize len;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_ADDRESS, modlet_write_multiple_registers_request_decode(
                                                  pdu, sizeof(pdu), &decoded, output, 2u));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_ADDRESS, modlet_write_multiple_registers_request_encode(
                                                  &request, buf, sizeof(buf), &len));
}

static void test_registers_rejects_byte_count_mismatch(void) {
    const u8 short_count[] = {0x10, 0x00, 0x00, 0x00, 0x02, 0x02, 0x00, 0x0A};
    const u8 odd_count[] = {0x10, 0x00, 0x00, 0x00, 0x01, 0x03, 0x00, 0x00, 0x00};
    modlet_write_multiple_registers_request_t decoded;
    u16 values[2] = {0};

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_MALFORMED,
                          modlet_write_multiple_registers_request_decode(
                              short_count, sizeof(short_count), &decoded, values, 2u));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_MALFORMED,
                          modlet_write_multiple_registers_request_decode(
                              odd_count, sizeof(odd_count), &decoded, values, 2u));
}

static void test_registers_rejects_short_or_long_pdu(void) {
    const u8 short_pdu[] = {0x10, 0x00, 0x00, 0x00, 0x02, 0x04, 0x00, 0x0A, 0x01};
    const u8 long_pdu[] = {0x10, 0x00, 0x00, 0x00, 0x02, 0x04, 0x00, 0x0A, 0x01, 0x02, 0xAA};
    modlet_write_multiple_registers_request_t decoded;
    u16 values[2] = {0};

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_TRUNCATED,
                          modlet_write_multiple_registers_request_decode(
                              short_pdu, sizeof(short_pdu), &decoded, values, 2u));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_MALFORMED,
                          modlet_write_multiple_registers_request_decode(long_pdu, sizeof(long_pdu),
                                                                         &decoded, values, 2u));
}

static void test_registers_encode_rejects_small_buffer(void) {
    const u16 values[] = {0x000Au, 0x0102u};
    const modlet_write_multiple_registers_request_t request = {MODLET_FC_WRITE_MULTIPLE_REGISTERS,
                                                               0u, 2u, values};
    u8 buf[10] = {0xEE, 0xEE, 0xEE, 0xEE, 0xEE, 0xEE, 0xEE, 0xEE, 0xEE, 0xEE};
    usize len = 99;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_BUFFER_TOO_SMALL,
                          modlet_write_multiple_registers_request_encode(&request, buf, 9u, &len));
    TEST_ASSERT_EQUAL_INT(99, (int)len);
    TEST_ASSERT_EQUAL_HEX8(0xEE, buf[0]);
}

static void test_registers_decode_rejects_small_buffer(void) {
    const u8 pdu[] = {0x10, 0x00, 0x00, 0x00, 0x02, 0x04, 0x00, 0x0A, 0x01, 0x02};
    modlet_write_multiple_registers_request_t decoded;
    u16 values[2] = {0xEEEEu, 0xEEEEu};

    TEST_ASSERT_EQUAL_INT(
        MODLET_ERR_BUFFER_TOO_SMALL,
        modlet_write_multiple_registers_request_decode(pdu, sizeof(pdu), &decoded, values, 1u));
    TEST_ASSERT_EQUAL_HEX16(0xEEEE, values[0]);
    TEST_ASSERT_EQUAL_HEX16(0xEEEE, values[1]);
}

static void test_registers_rejects_null_arguments(void) {
    const u16 values[] = {0x0001u};
    const modlet_write_multiple_registers_request_t request = {MODLET_FC_WRITE_MULTIPLE_REGISTERS,
                                                               0u, 1u, values};
    const u8 pdu[] = {0x10, 0x00, 0x00, 0x00, 0x01, 0x02, 0x00, 0x01};
    modlet_write_multiple_registers_request_t decoded;
    u8 buf[8];
    u16 output[1];
    usize len;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER, modlet_write_multiple_registers_request_encode(
                                                       NULL, buf, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER, modlet_write_multiple_registers_request_encode(
                                                       &request, NULL, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER, modlet_write_multiple_registers_request_encode(
                                                       &request, buf, sizeof(buf), NULL));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER, modlet_write_multiple_registers_request_decode(
                                                       pdu, sizeof(pdu), NULL, output, 1u));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER, modlet_write_multiple_registers_request_decode(
                                                       NULL, sizeof(pdu), &decoded, output, 1u));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER, modlet_write_multiple_registers_request_decode(
                                                       pdu, sizeof(pdu), &decoded, NULL, 1u));
}

static void test_registers_rejects_unsupported_function(void) {
    const u16 values[] = {0x0001u};
    const u8 pdu[] = {0x0F, 0x00, 0x00, 0x00, 0x01, 0x01, 0x01};
    const modlet_write_multiple_registers_request_t request = {MODLET_FC_WRITE_MULTIPLE_COILS, 0u,
                                                               1u, values};
    modlet_write_multiple_registers_request_t decoded;
    u8 buf[8];
    u16 output[1];
    usize len;

    TEST_ASSERT_EQUAL_INT(
        MODLET_ERR_UNSUPPORTED_FUNCTION,
        modlet_write_multiple_registers_request_decode(pdu, sizeof(pdu), &decoded, output, 1u));
    TEST_ASSERT_EQUAL_INT(
        MODLET_ERR_UNSUPPORTED_FUNCTION,
        modlet_write_multiple_registers_request_encode(&request, buf, sizeof(buf), &len));
}

static void test_encode_write_multiple_response(void) {
    const modlet_write_multiple_response_t coils = {MODLET_FC_WRITE_MULTIPLE_COILS, 0x0013u, 10u};
    const modlet_write_multiple_response_t regs = {MODLET_FC_WRITE_MULTIPLE_REGISTERS, 0x0001u, 2u};
    const u8 expected_coils[] = {0x0F, 0x00, 0x13, 0x00, 0x0A};
    const u8 expected_regs[] = {0x10, 0x00, 0x01, 0x00, 0x02};
    u8 buf[5];
    usize len = 0;

    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_write_multiple_response_encode(&coils, buf, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT(5, (int)len);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(expected_coils, buf, sizeof(expected_coils));

    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_write_multiple_response_encode(&regs, buf, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT(5, (int)len);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(expected_regs, buf, sizeof(expected_regs));
}

static void test_decode_write_multiple_response(void) {
    const u8 coils_pdu[] = {0x0F, 0x00, 0x13, 0x00, 0x0A};
    const u8 regs_pdu[] = {0x10, 0xFF, 0xFE, 0x00, 0x02};
    modlet_write_multiple_response_t response;

    TEST_ASSERT_EQUAL_INT(
        MODLET_OK, modlet_write_multiple_response_decode(coils_pdu, sizeof(coils_pdu), &response));
    TEST_ASSERT_EQUAL_HEX8(MODLET_FC_WRITE_MULTIPLE_COILS, response.function);
    TEST_ASSERT_EQUAL_HEX16(0x0013, response.start);
    TEST_ASSERT_EQUAL_HEX16(10, response.quantity);

    TEST_ASSERT_EQUAL_INT(
        MODLET_OK, modlet_write_multiple_response_decode(regs_pdu, sizeof(regs_pdu), &response));
    TEST_ASSERT_EQUAL_HEX8(MODLET_FC_WRITE_MULTIPLE_REGISTERS, response.function);
    TEST_ASSERT_EQUAL_HEX16(0xFFFE, response.start);
    TEST_ASSERT_EQUAL_HEX16(2, response.quantity);
}

static void test_response_quantity_limits(void) {
    modlet_write_multiple_response_t response = {MODLET_FC_WRITE_MULTIPLE_COILS, 0u, 0u};
    u8 buf[5];
    usize len;

    response.quantity = MODLET_MAX_WRITE_COILS;
    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_write_multiple_response_encode(&response, buf, sizeof(buf), &len));
    response.quantity = MODLET_MAX_WRITE_COILS + 1u;
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_QUANTITY,
                          modlet_write_multiple_response_encode(&response, buf, sizeof(buf), &len));

    response.function = MODLET_FC_WRITE_MULTIPLE_REGISTERS;
    response.quantity = MODLET_MAX_WRITE_REGISTERS;
    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_write_multiple_response_encode(&response, buf, sizeof(buf), &len));
    response.quantity = MODLET_MAX_WRITE_REGISTERS + 1u;
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_QUANTITY,
                          modlet_write_multiple_response_encode(&response, buf, sizeof(buf), &len));
}

static void test_response_rejects_address_overflow(void) {
    const u8 pdu[] = {0x0F, 0xFF, 0xFF, 0x00, 0x02};
    const modlet_write_multiple_response_t response = {MODLET_FC_WRITE_MULTIPLE_COILS, 0xFFFFu, 2u};
    modlet_write_multiple_response_t decoded;
    u8 buf[5];
    usize len;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_ADDRESS,
                          modlet_write_multiple_response_decode(pdu, sizeof(pdu), &decoded));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_ADDRESS,
                          modlet_write_multiple_response_encode(&response, buf, sizeof(buf), &len));
}

static void test_response_rejects_unsupported_function(void) {
    const u8 pdu[] = {0x05, 0x00, 0x00, 0x00, 0x01};
    const modlet_write_multiple_response_t response = {MODLET_FC_WRITE_SINGLE_COIL, 0u, 1u};
    modlet_write_multiple_response_t decoded;
    u8 buf[5];
    usize len;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_UNSUPPORTED_FUNCTION,
                          modlet_write_multiple_response_decode(pdu, sizeof(pdu), &decoded));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_UNSUPPORTED_FUNCTION,
                          modlet_write_multiple_response_encode(&response, buf, sizeof(buf), &len));
}

static void test_response_rejects_short_or_long_pdu(void) {
    const u8 short_pdu[] = {0x0F, 0x00, 0x00, 0x0A};
    const u8 long_pdu[] = {0x0F, 0x00, 0x00, 0x00, 0x0A, 0xAA};
    modlet_write_multiple_response_t response;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_TRUNCATED, modlet_write_multiple_response_decode(
                                                    short_pdu, sizeof(short_pdu), &response));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_MALFORMED, modlet_write_multiple_response_decode(
                                                    long_pdu, sizeof(long_pdu), &response));
}

static void test_response_encode_rejects_small_buffer(void) {
    const modlet_write_multiple_response_t response = {MODLET_FC_WRITE_MULTIPLE_COILS, 0u, 1u};
    u8 buf[5] = {0xEE, 0xEE, 0xEE, 0xEE, 0xEE};
    usize len = 99;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_BUFFER_TOO_SMALL,
                          modlet_write_multiple_response_encode(&response, buf, 4u, &len));
    TEST_ASSERT_EQUAL_INT(99, (int)len);
    TEST_ASSERT_EQUAL_HEX8(0xEE, buf[0]);
}

static void test_response_rejects_null_arguments(void) {
    const modlet_write_multiple_response_t response = {MODLET_FC_WRITE_MULTIPLE_COILS, 0u, 1u};
    const u8 pdu[] = {0x0F, 0x00, 0x00, 0x00, 0x01};
    modlet_write_multiple_response_t decoded;
    u8 buf[5];
    usize len;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_write_multiple_response_encode(NULL, buf, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER, modlet_write_multiple_response_encode(
                                                       &response, NULL, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_write_multiple_response_encode(&response, buf, sizeof(buf), NULL));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_write_multiple_response_decode(pdu, sizeof(pdu), NULL));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_write_multiple_response_decode(NULL, sizeof(pdu), &decoded));
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_encode_write_multiple_coils_request);
    RUN_TEST(test_coils_encode_clears_padding_bits);
    RUN_TEST(test_decode_write_multiple_coils_request);
    RUN_TEST(test_coils_decode_clears_padding_bits);
    RUN_TEST(test_coils_maximum_quantity_round_trip);
    RUN_TEST(test_coils_quantity_limits);
    RUN_TEST(test_coils_rejects_address_overflow);
    RUN_TEST(test_coils_rejects_byte_count_mismatch);
    RUN_TEST(test_coils_rejects_short_or_long_pdu);
    RUN_TEST(test_coils_encode_rejects_small_buffer);
    RUN_TEST(test_coils_decode_rejects_small_buffer);
    RUN_TEST(test_coils_rejects_null_arguments);
    RUN_TEST(test_coils_rejects_unsupported_function);
    RUN_TEST(test_encode_write_multiple_registers_request);
    RUN_TEST(test_decode_write_multiple_registers_request);
    RUN_TEST(test_registers_maximum_quantity_round_trip);
    RUN_TEST(test_registers_quantity_limits);
    RUN_TEST(test_registers_rejects_address_overflow);
    RUN_TEST(test_registers_rejects_byte_count_mismatch);
    RUN_TEST(test_registers_rejects_short_or_long_pdu);
    RUN_TEST(test_registers_encode_rejects_small_buffer);
    RUN_TEST(test_registers_decode_rejects_small_buffer);
    RUN_TEST(test_registers_rejects_null_arguments);
    RUN_TEST(test_registers_rejects_unsupported_function);
    RUN_TEST(test_encode_write_multiple_response);
    RUN_TEST(test_decode_write_multiple_response);
    RUN_TEST(test_response_quantity_limits);
    RUN_TEST(test_response_rejects_address_overflow);
    RUN_TEST(test_response_rejects_unsupported_function);
    RUN_TEST(test_response_rejects_short_or_long_pdu);
    RUN_TEST(test_response_encode_rejects_small_buffer);
    RUN_TEST(test_response_rejects_null_arguments);
    return UNITY_END();
}
