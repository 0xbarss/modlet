#include "modlet/modlet.h"
#include "unity.h"

void setUp(void) {}
void tearDown(void) {}

static void test_request_encode_and_decode(void) {
    const uint16_t file_number = 0x1234u;
    const uint16_t record_number = 0x0010u;
    const modlet_read_file_record_subrequest_t subrequests[] = {
        {file_number, record_number, 2u},
        {0xABCDu, 0x0102u, 1u},
    };
    const modlet_read_file_record_request_t request = {
        MODLET_FC_READ_FILE_RECORD,
        2u,
        subrequests,
    };
    const uint8_t expected[] = {
        0x14, 0x0E, 0x06, 0x12, 0x34, 0x00, 0x10, 0x00,
        0x02, 0x06, 0xAB, 0xCD, 0x01, 0x02, 0x00, 0x01,
    };
    modlet_read_file_record_request_t decoded;
    modlet_read_file_record_subrequest_t decoded_subrequests[2];
    uint8_t buf[MODLET_MAX_PDU];
    size_t len = 0u;

    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_read_file_record_request_encode(&request, buf, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_UINT(sizeof(expected), len);
    TEST_ASSERT_EQUAL_MEMORY(expected, buf, sizeof(expected));
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_read_file_record_request_decode(
                                         buf, len, &decoded, decoded_subrequests, 2u));
    TEST_ASSERT_EQUAL_UINT(2u, decoded.count);
    TEST_ASSERT_EQUAL_UINT(file_number, decoded.subrequests[0].file_number);
    TEST_ASSERT_EQUAL_UINT(record_number, decoded.subrequests[0].record_number);
    TEST_ASSERT_EQUAL_UINT(2u, decoded.subrequests[0].record_length);
    TEST_ASSERT_EQUAL_UINT(0xABCDu, decoded.subrequests[1].file_number);
}

static void test_request_rejects_invalid_fields(void) {
    const uint8_t bad_reference[] = {0x14, 0x07, 0x05, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01};
    const uint8_t zero_length[] = {0x14, 0x07, 0x06, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00};
    const uint8_t out_of_range[] = {0x14, 0x07, 0x06, 0x00, 0x01, 0x27, 0x10, 0x00, 0x01};
    const uint8_t bad_byte_count[] = {0x14, 0x06, 0x06, 0x00, 0x01, 0x00, 0x00, 0x00};
    modlet_read_file_record_request_t decoded;
    modlet_read_file_record_subrequest_t subrequests[1];

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_VALUE,
                          modlet_read_file_record_request_decode(
                              bad_reference, sizeof(bad_reference), &decoded, subrequests, 1u));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_QUANTITY,
                          modlet_read_file_record_request_decode(zero_length, sizeof(zero_length),
                                                                 &decoded, subrequests, 1u));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_ADDRESS,
                          modlet_read_file_record_request_decode(out_of_range, sizeof(out_of_range),
                                                                 &decoded, subrequests, 1u));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_MALFORMED,
                          modlet_read_file_record_request_decode(
                              bad_byte_count, sizeof(bad_byte_count), &decoded, subrequests, 1u));
}

static void test_request_rejects_trailing_data_and_short_output(void) {
    const uint8_t valid[] = {0x14, 0x07, 0x06, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01};
    const uint8_t trailing[] = {0x14, 0x07, 0x06, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01, 0x00};
    modlet_read_file_record_request_t decoded;
    modlet_read_file_record_subrequest_t subrequests[1];

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_read_file_record_request_decode(
                                         valid, sizeof(valid), &decoded, subrequests, 1u));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_MALFORMED,
                          modlet_read_file_record_request_decode(trailing, sizeof(trailing),
                                                                 &decoded, subrequests, 1u));
    TEST_ASSERT_EQUAL_INT(
        MODLET_ERR_BUFFER_TOO_SMALL,
        modlet_read_file_record_request_decode(valid, sizeof(valid), &decoded, subrequests, 0u));
}

static void test_response_encode_and_decode(void) {
    const uint16_t first_values[] = {0x1234u, 0x5678u};
    const uint16_t second_values[] = {0xABCDu};
    const modlet_read_file_record_subresponse_t subresponses[] = {
        {2u, first_values},
        {1u, second_values},
    };
    const modlet_read_file_record_response_t response = {
        MODLET_FC_READ_FILE_RECORD,
        2u,
        subresponses,
    };
    const uint8_t expected[] = {
        0x14, 0x0A, 0x05, 0x06, 0x12, 0x34, 0x56, 0x78, 0x03, 0x06, 0xAB, 0xCD,
    };
    modlet_read_file_record_response_t decoded;
    modlet_read_file_record_subresponse_t decoded_subresponses[2];
    uint16_t registers[3];
    uint8_t buf[MODLET_MAX_PDU];
    size_t len = 0u;

    TEST_ASSERT_EQUAL_INT(
        MODLET_OK, modlet_read_file_record_response_encode(&response, buf, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_UINT(sizeof(expected), len);
    TEST_ASSERT_EQUAL_MEMORY(expected, buf, sizeof(expected));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_BUFFER_TOO_SMALL,
                          modlet_read_file_record_response_encode(&response, buf, 5u, &len));
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_read_file_record_response_decode(buf, len, &decoded,
                                                                             decoded_subresponses,
                                                                             2u, registers, 3u));
    TEST_ASSERT_EQUAL_UINT(2u, decoded.count);
    TEST_ASSERT_EQUAL_UINT(2u, decoded.subresponses[0].record_length);
    TEST_ASSERT_EQUAL_UINT(1u, decoded.subresponses[1].record_length);
    TEST_ASSERT_EQUAL_UINT16_ARRAY(first_values, registers, 2u);
    TEST_ASSERT_EQUAL_UINT16(second_values[0], registers[2]);
}

static void test_response_rejects_invalid_aggregate(void) {
    const uint16_t values[125] = {0u};
    const modlet_read_file_record_subresponse_t subresponses[] = {
        {125u, values},
    };
    const modlet_read_file_record_response_t response = {
        MODLET_FC_READ_FILE_RECORD,
        1u,
        subresponses,
    };
    uint8_t buf[MODLET_MAX_PDU];
    size_t len = 0u;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_MALFORMED, modlet_read_file_record_response_encode(
                                                    &response, buf, sizeof(buf), &len));
}

static void test_response_decode_rejects_malformed_subresponses(void) {
    const uint8_t bad_reference[] = {0x14, 0x04, 0x03, 0x05, 0x00, 0x01};
    const uint8_t invalid_length[] = {0x14, 0x03, 0x02, 0x06, 0x00};
    const uint8_t odd_record_bytes[] = {0x14, 0x04, 0x04, 0x06, 0x00, 0x01};
    modlet_read_file_record_response_t response;
    modlet_read_file_record_subresponse_t subresponses[1];
    uint16_t registers[2];

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_VALUE, modlet_read_file_record_response_decode(
                                                bad_reference, sizeof(bad_reference), &response,
                                                subresponses, 1u, registers, 2u));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_MALFORMED, modlet_read_file_record_response_decode(
                                                    invalid_length, sizeof(invalid_length),
                                                    &response, subresponses, 1u, registers, 2u));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_MALFORMED, modlet_read_file_record_response_decode(
                                                    odd_record_bytes, sizeof(odd_record_bytes),
                                                    &response, subresponses, 1u, registers, 2u));
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_request_encode_and_decode);
    RUN_TEST(test_request_rejects_invalid_fields);
    RUN_TEST(test_request_rejects_trailing_data_and_short_output);
    RUN_TEST(test_response_encode_and_decode);
    RUN_TEST(test_response_rejects_invalid_aggregate);
    RUN_TEST(test_response_decode_rejects_malformed_subresponses);
    return UNITY_END();
}
