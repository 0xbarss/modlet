#include "modlet/modlet.h"
#include "unity.h"

void setUp(void) {}
void tearDown(void) {}

static void test_encode_exception_response(void) {
    const modlet_exception_response_t response = {MODLET_FC_READ_HOLDING_REGISTERS,
                                                  MODLET_EXC_ILLEGAL_DATA_ADDRESS};
    const uint8_t expected[] = {0x83, 0x02};
    uint8_t buf[2];
    size_t len = 0;

    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_exception_response_encode(&response, buf, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT(2, (int)len);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, buf, sizeof(expected));
}

static void test_encode_device_exception_codes(void) {
    const uint8_t codes[] = {MODLET_EXC_ILLEGAL_FUNCTION, MODLET_EXC_ILLEGAL_DATA_ADDRESS,
                             MODLET_EXC_ILLEGAL_DATA_VALUE, MODLET_EXC_SERVER_DEVICE_FAILURE};
    uint8_t buf[2];
    size_t len;
    size_t i;

    for (i = 0; i < sizeof(codes) / sizeof(codes[0]); i++) {
        const modlet_exception_response_t response = {MODLET_FC_WRITE_MULTIPLE_REGISTERS, codes[i]};

        TEST_ASSERT_EQUAL_INT(MODLET_OK,
                              modlet_exception_response_encode(&response, buf, sizeof(buf), &len));
        TEST_ASSERT_EQUAL_INT(2, (int)len);
        TEST_ASSERT_EQUAL_HEX8(0x90, buf[0]);
        TEST_ASSERT_EQUAL_HEX8(codes[i], buf[1]);
    }
}

static void test_encode_rejects_invalid_fields(void) {
    const modlet_exception_response_t flagged = {0x83, MODLET_EXC_ILLEGAL_FUNCTION};
    const uint8_t codes[] = {0x00, 0x05, MODLET_EXC_GATEWAY_PATH_UNAVAILABLE,
                             MODLET_EXC_GATEWAY_TARGET_FAILED_TO_RESPOND, 0xFF};
    uint8_t buf[2];
    size_t len;
    size_t i;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_VALUE,
                          modlet_exception_response_encode(&flagged, buf, sizeof(buf), &len));
    for (i = 0; i < sizeof(codes) / sizeof(codes[0]); i++) {
        const modlet_exception_response_t response = {MODLET_FC_READ_COILS, codes[i]};

        TEST_ASSERT_EQUAL_INT(MODLET_ERR_VALUE,
                              modlet_exception_response_encode(&response, buf, sizeof(buf), &len));
    }
}

static void test_decode_exception_response(void) {
    const uint8_t pdu[] = {0x83, 0x02};
    modlet_exception_response_t response = {0, 0};

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_exception_response_decode(pdu, sizeof(pdu), &response));
    TEST_ASSERT_EQUAL_HEX8(MODLET_FC_READ_HOLDING_REGISTERS, response.function);
    TEST_ASSERT_EQUAL_HEX8(MODLET_EXC_ILLEGAL_DATA_ADDRESS, response.code);
}

static void test_decode_accepts_known_exception_codes(void) {
    const uint8_t codes[] = {
        MODLET_EXC_ILLEGAL_FUNCTION,         MODLET_EXC_ILLEGAL_DATA_ADDRESS,
        MODLET_EXC_ILLEGAL_DATA_VALUE,       MODLET_EXC_SERVER_DEVICE_FAILURE,
        MODLET_EXC_GATEWAY_PATH_UNAVAILABLE, MODLET_EXC_GATEWAY_TARGET_FAILED_TO_RESPOND};
    uint8_t pdu[] = {0x80, 0x00};
    modlet_exception_response_t response;
    size_t i;

    for (i = 0; i < sizeof(codes) / sizeof(codes[0]); i++) {
        pdu[1] = codes[i];
        TEST_ASSERT_EQUAL_INT(MODLET_OK,
                              modlet_exception_response_decode(pdu, sizeof(pdu), &response));
        TEST_ASSERT_EQUAL_HEX8(0x00, response.function);
        TEST_ASSERT_EQUAL_HEX8(codes[i], response.code);
    }
}

static void test_decode_rejects_malformed_content(void) {
    const uint8_t unflagged[] = {0x03, MODLET_EXC_ILLEGAL_DATA_VALUE};
    const uint8_t unknown_code[] = {0x83, 0x05};
    modlet_exception_response_t response;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_MALFORMED, modlet_exception_response_decode(
                                                    unflagged, sizeof(unflagged), &response));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_MALFORMED, modlet_exception_response_decode(
                                                    unknown_code, sizeof(unknown_code), &response));
}

static void test_decode_rejects_wrong_length(void) {
    const uint8_t short_pdu[] = {0x83};
    const uint8_t long_pdu[] = {0x83, MODLET_EXC_ILLEGAL_FUNCTION, 0x00};
    modlet_exception_response_t response;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_TRUNCATED, modlet_exception_response_decode(
                                                    short_pdu, sizeof(short_pdu), &response));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_MALFORMED,
                          modlet_exception_response_decode(long_pdu, sizeof(long_pdu), &response));
}

static void test_encode_rejects_small_buffer(void) {
    const modlet_exception_response_t response = {MODLET_FC_READ_COILS,
                                                  MODLET_EXC_ILLEGAL_DATA_VALUE};
    uint8_t buf[2] = {0xEE, 0xEE};
    size_t len = 99;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_BUFFER_TOO_SMALL,
                          modlet_exception_response_encode(&response, buf, 1u, &len));
    TEST_ASSERT_EQUAL_INT(99, (int)len);
    TEST_ASSERT_EQUAL_HEX8(0xEE, buf[0]);
    TEST_ASSERT_EQUAL_HEX8(0xEE, buf[1]);
}

static void test_exception_rejects_null_arguments(void) {
    const modlet_exception_response_t response = {MODLET_FC_READ_COILS,
                                                  MODLET_EXC_ILLEGAL_DATA_VALUE};
    const uint8_t pdu[] = {0x81, MODLET_EXC_ILLEGAL_DATA_VALUE};
    modlet_exception_response_t decoded;
    uint8_t buf[2];
    size_t len;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_exception_response_encode(NULL, buf, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_exception_response_encode(&response, NULL, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_exception_response_encode(&response, buf, sizeof(buf), NULL));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_exception_response_decode(pdu, sizeof(pdu), NULL));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_exception_response_decode(NULL, sizeof(pdu), &decoded));
}

typedef enum raw_decoder {
    RAW_READ_REGISTERS,
    RAW_READ_BITS,
    RAW_WRITE_SINGLE,
    RAW_WRITE_MULTIPLE_COILS,
    RAW_WRITE_MULTIPLE_REGISTERS
} raw_decoder_t;

typedef struct raw_case {
    raw_decoder_t decoder;
    uint8_t pdu[10];
    size_t len;
    modlet_err_t expected;
} raw_case_t;

static modlet_err_t decode_raw(raw_decoder_t decoder, const uint8_t *pdu, size_t len) {
    switch (decoder) {
    case RAW_READ_REGISTERS: {
        modlet_read_registers_request_t request;
        return modlet_read_registers_request_decode(pdu, len, &request);
    }
    case RAW_READ_BITS: {
        modlet_read_bits_request_t request;
        return modlet_read_bits_request_decode(pdu, len, &request);
    }
    case RAW_WRITE_SINGLE: {
        modlet_write_single_request_t request;
        return modlet_write_single_request_decode(pdu, len, &request);
    }
    case RAW_WRITE_MULTIPLE_COILS: {
        modlet_write_multiple_coils_request_t request;
        uint8_t values[16];
        return modlet_write_multiple_coils_request_decode(pdu, len, &request, values,
                                                          sizeof(values));
    }
    case RAW_WRITE_MULTIPLE_REGISTERS: {
        modlet_write_multiple_registers_request_t request;
        uint16_t values[16];
        return modlet_write_multiple_registers_request_decode(pdu, len, &request, values,
                                                              sizeof(values) / sizeof(values[0]));
    }
    }

    return MODLET_ERR_INVALID_ARGUMENT;
}

static void test_raw_pdu_error_mapping(void) {
    static const raw_case_t cases[] = {
        {RAW_READ_REGISTERS, {0x11, 0x00, 0x00, 0x00, 0x01}, 5, MODLET_ERR_UNSUPPORTED_FUNCTION},
        {RAW_READ_REGISTERS, {0x03, 0x00, 0x00, 0x00, 0x00}, 5, MODLET_ERR_QUANTITY},
        {RAW_READ_REGISTERS, {0x03, 0x00, 0x00, 0x00, 0x7E}, 5, MODLET_ERR_QUANTITY},
        {RAW_READ_BITS, {0x01, 0x00, 0x00, 0x07, 0xD1}, 5, MODLET_ERR_QUANTITY},
        {RAW_WRITE_MULTIPLE_COILS, {0x0F, 0x00, 0x00, 0x07, 0xB1, 0x00}, 6, MODLET_ERR_QUANTITY},
        {RAW_WRITE_MULTIPLE_REGISTERS,
         {0x10, 0x00, 0x00, 0x00, 0x7C, 0xF8},
         6,
         MODLET_ERR_QUANTITY},
        {RAW_READ_REGISTERS, {0x03, 0xFF, 0xFF, 0x00, 0x02}, 5, MODLET_ERR_ADDRESS},
        {RAW_WRITE_MULTIPLE_REGISTERS,
         {0x10, 0xFF, 0xFF, 0x00, 0x02, 0x04, 0x00, 0x01, 0x00, 0x02},
         10,
         MODLET_ERR_ADDRESS},
        {RAW_WRITE_MULTIPLE_COILS,
         {0x0F, 0x00, 0x00, 0x00, 0x0A, 0x01, 0x00},
         7,
         MODLET_ERR_MALFORMED},
        {RAW_READ_REGISTERS, {0x03, 0x00, 0x00, 0x00}, 4, MODLET_ERR_TRUNCATED},
        {RAW_WRITE_SINGLE, {0x05, 0x00, 0x00, 0x12, 0x34}, 5, MODLET_ERR_VALUE},
        {RAW_READ_REGISTERS, {0x03, 0x00, 0x00, 0x00, 0x01, 0xAA}, 6, MODLET_ERR_MALFORMED},
    };
    size_t i;

    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        TEST_ASSERT_EQUAL_INT(cases[i].expected,
                              decode_raw(cases[i].decoder, cases[i].pdu, cases[i].len));
    }
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_encode_exception_response);
    RUN_TEST(test_encode_device_exception_codes);
    RUN_TEST(test_encode_rejects_invalid_fields);
    RUN_TEST(test_decode_exception_response);
    RUN_TEST(test_decode_accepts_known_exception_codes);
    RUN_TEST(test_decode_rejects_malformed_content);
    RUN_TEST(test_decode_rejects_wrong_length);
    RUN_TEST(test_encode_rejects_small_buffer);
    RUN_TEST(test_exception_rejects_null_arguments);
    RUN_TEST(test_raw_pdu_error_mapping);
    return UNITY_END();
}
