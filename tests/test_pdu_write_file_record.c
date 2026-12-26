#include "modlet/modlet.h"
#include "unity.h"

void setUp(void) {}
void tearDown(void) {}

static void test_request_encode_and_decode(void) {
    const uint16_t first_values[] = {0x1234u, 0x5678u};
    const uint16_t second_values[] = {0xABCDu};
    const modlet_write_file_record_subrequest_t subrequests[] = {
        {0x1234u, 0x0010u, 2u, first_values},
        {0xABCDu, 0x0102u, 1u, second_values},
    };
    const modlet_write_file_record_request_t request = {
        MODLET_FC_WRITE_FILE_RECORD,
        2u,
        subrequests,
    };
    const uint8_t expected[] = {
        0x15, 0x14, 0x06, 0x12, 0x34, 0x00, 0x10, 0x00, 0x02, 0x12, 0x34,
        0x56, 0x78, 0x06, 0xAB, 0xCD, 0x01, 0x02, 0x00, 0x01, 0xAB, 0xCD,
    };
    modlet_write_file_record_request_t decoded;
    modlet_write_file_record_subrequest_t decoded_subrequests[2];
    uint16_t registers[3];
    uint8_t buf[MODLET_MAX_PDU];
    size_t len = 0u;

    TEST_ASSERT_EQUAL_INT(
        MODLET_OK, modlet_write_file_record_request_encode(&request, buf, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_UINT(sizeof(expected), len);
    TEST_ASSERT_EQUAL_MEMORY(expected, buf, sizeof(expected));
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_write_file_record_request_decode(buf, len, &decoded,
                                                                             decoded_subrequests,
                                                                             2u, registers, 3u));
    TEST_ASSERT_EQUAL_UINT(2u, decoded.count);
    TEST_ASSERT_EQUAL_UINT(0x1234u, decoded.subrequests[0].file_number);
    TEST_ASSERT_EQUAL_UINT(0x0010u, decoded.subrequests[0].record_number);
    TEST_ASSERT_EQUAL_UINT(2u, decoded.subrequests[0].record_length);
    TEST_ASSERT_EQUAL_UINT16_ARRAY(first_values, decoded.subrequests[0].registers, 2u);
    TEST_ASSERT_EQUAL_UINT16_ARRAY(second_values, decoded.subrequests[1].registers, 1u);
}

static void test_request_rejects_bad_reference_and_lengths(void) {
    const uint16_t values[] = {1u};
    const modlet_write_file_record_subrequest_t bad_length[] = {
        {1u, 0u, 0u, values},
    };
    const modlet_write_file_record_request_t request = {
        MODLET_FC_WRITE_FILE_RECORD,
        1u,
        bad_length,
    };
    const uint8_t bad_reference[] = {0x15, 0x09, 0x05, 0x00, 0x01, 0x00,
                                     0x00, 0x00, 0x01, 0x00, 0x01};
    const uint8_t zero_length[] = {0x15, 0x09, 0x06, 0x00, 0x01, 0x00,
                                   0x00, 0x00, 0x00, 0x00, 0x01};
    const uint8_t too_many_records[] = {0x15, 0x0B, 0x06, 0x00, 0x01, 0x00, 0x00,
                                        0x00, 0x7D, 0x00, 0x01, 0x00, 0x02};
    modlet_write_file_record_request_t decoded;
    modlet_write_file_record_subrequest_t decoded_subrequests[1];
    uint16_t registers[2];

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_QUANTITY, modlet_write_file_record_request_encode(
                                                   &request, (uint8_t[MODLET_MAX_PDU]){0},
                                                   MODLET_MAX_PDU, &(size_t){0u}));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_VALUE, modlet_write_file_record_request_decode(
                                                bad_reference, sizeof(bad_reference), &decoded,
                                                decoded_subrequests, 1u, registers, 2u));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_QUANTITY, modlet_write_file_record_request_decode(
                                                   zero_length, sizeof(zero_length), &decoded,
                                                   decoded_subrequests, 1u, registers, 2u));
    TEST_ASSERT_EQUAL_INT(
        MODLET_ERR_QUANTITY,
        modlet_write_file_record_request_decode(too_many_records, sizeof(too_many_records),
                                                &decoded, decoded_subrequests, 1u, registers, 2u));
}

static void test_request_rejects_truncation_and_small_outputs(void) {
    const uint8_t valid[] = {0x15, 0x09, 0x06, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01, 0x00, 0x01};
    modlet_write_file_record_request_t decoded;
    modlet_write_file_record_subrequest_t subrequests[1];
    uint16_t registers[1];

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_TRUNCATED,
                          modlet_write_file_record_request_decode(
                              valid, sizeof(valid) - 1u, &decoded, subrequests, 1u, registers, 1u));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_BUFFER_TOO_SMALL,
                          modlet_write_file_record_request_decode(valid, sizeof(valid), &decoded,
                                                                  subrequests, 0u, registers, 1u));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_BUFFER_TOO_SMALL,
                          modlet_write_file_record_request_decode(valid, sizeof(valid), &decoded,
                                                                  subrequests, 1u, registers, 0u));
}

static void test_response_encode_and_decode(void) {
    const uint16_t first_values[] = {0x1234u, 0x5678u};
    const uint16_t second_values[] = {0xABCDu};
    const modlet_write_file_record_response_subrequest_t subresponses[] = {
        {0x1234u, 0x0010u, 2u, first_values},
        {0xABCDu, 0x0102u, 1u, second_values},
    };
    const modlet_write_file_record_response_t response = {
        MODLET_FC_WRITE_FILE_RECORD,
        2u,
        subresponses,
    };
    const uint8_t expected[] = {
        0x15, 0x14, 0x06, 0x12, 0x34, 0x00, 0x10, 0x00, 0x02, 0x12, 0x34,
        0x56, 0x78, 0x06, 0xAB, 0xCD, 0x01, 0x02, 0x00, 0x01, 0xAB, 0xCD,
    };
    modlet_write_file_record_response_t decoded;
    modlet_write_file_record_response_subrequest_t decoded_subresponses[2];
    uint16_t registers[3];
    uint8_t buf[MODLET_MAX_PDU];
    size_t len = 0u;

    TEST_ASSERT_EQUAL_INT(
        MODLET_OK, modlet_write_file_record_response_encode(&response, buf, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_UINT(sizeof(expected), len);
    TEST_ASSERT_EQUAL_MEMORY(expected, buf, sizeof(expected));
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_write_file_record_response_decode(buf, len, &decoded,
                                                                              decoded_subresponses,
                                                                              2u, registers, 3u));
    TEST_ASSERT_EQUAL_UINT(2u, decoded.count);
    TEST_ASSERT_EQUAL_UINT(0x1234u, decoded.subresponses[0].file_number);
    TEST_ASSERT_EQUAL_UINT(0xABCDu, decoded.subresponses[1].file_number);
    TEST_ASSERT_EQUAL_UINT16_ARRAY(first_values, registers, 2u);
    TEST_ASSERT_EQUAL_UINT16(second_values[0], registers[2]);
}

static void test_response_rejects_invalid_shape(void) {
    const uint8_t bad_byte_count[] = {0x15, 0x08, 0x06, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01, 0x00};
    const uint8_t bad_reference[] = {0x15, 0x09, 0x05, 0x00, 0x01, 0x00,
                                     0x00, 0x00, 0x01, 0x00, 0x01};
    modlet_write_file_record_response_t response;
    modlet_write_file_record_response_subrequest_t subresponses[1];
    uint16_t registers[1];

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_MALFORMED, modlet_write_file_record_response_decode(
                                                    bad_byte_count, sizeof(bad_byte_count),
                                                    &response, subresponses, 1u, registers, 1u));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_VALUE, modlet_write_file_record_response_decode(
                                                bad_reference, sizeof(bad_reference), &response,
                                                subresponses, 1u, registers, 1u));
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_request_encode_and_decode);
    RUN_TEST(test_request_rejects_bad_reference_and_lengths);
    RUN_TEST(test_request_rejects_truncation_and_small_outputs);
    RUN_TEST(test_response_encode_and_decode);
    RUN_TEST(test_response_rejects_invalid_shape);
    return UNITY_END();
}
