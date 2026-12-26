#include "modlet/modlet.h"
#include "unity.h"

void setUp(void) {}
void tearDown(void) {}

static const uint8_t vendor[] = {'m', 'o', 'd'};
static const uint8_t product[] = {'i', 'o'};
static const uint8_t revision[] = {'1', '.', '0'};
static const modlet_device_id_object_t basic_objects[] = {
    {MODLET_DEVID_VENDOR_NAME, 3u, vendor},
    {MODLET_DEVID_PRODUCT_CODE, 2u, product},
    {MODLET_DEVID_MAJOR_MINOR_REVISION, 3u, revision},
};

static void test_encode_request(void) {
    const modlet_read_device_id_request_t request = {MODLET_FC_READ_DEVICE_IDENTIFICATION,
                                                     MODLET_MEI_READ_DEVICE_IDENTIFICATION,
                                                     MODLET_DEVID_EXTENDED, 0u};
    const uint8_t expected[] = {0x2B, 0x0E, 0x03, 0x00};
    uint8_t buf[4];
    size_t len = 0;

    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_read_device_id_request_encode(&request, buf, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT(4, (int)len);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, buf, sizeof(expected));
}

static void test_decode_request(void) {
    const uint8_t pdu[] = {0x2B, 0x0E, 0x04, 0x80};
    modlet_read_device_id_request_t request;

    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_read_device_id_request_decode(pdu, sizeof(pdu), &request));
    TEST_ASSERT_EQUAL_HEX8(MODLET_FC_READ_DEVICE_IDENTIFICATION, request.function);
    TEST_ASSERT_EQUAL_HEX8(MODLET_MEI_READ_DEVICE_IDENTIFICATION, request.mei);
    TEST_ASSERT_EQUAL_HEX8(MODLET_DEVID_SPECIFIC, request.read_code);
    TEST_ASSERT_EQUAL_HEX8(0x80, request.object_id);
}

static void test_request_rejects_invalid_read_code(void) {
    modlet_read_device_id_request_t request = {MODLET_FC_READ_DEVICE_IDENTIFICATION,
                                               MODLET_MEI_READ_DEVICE_IDENTIFICATION,
                                               MODLET_DEVID_SPECIFIC + 1u, 0u};
    const uint8_t none[] = {0x2B, 0x0E, 0x00, 0x00};
    const uint8_t too_high[] = {0x2B, 0x0E, 0x05, 0x00};
    modlet_read_device_id_request_t decoded;
    uint8_t buf[4];
    size_t len;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_VALUE,
                          modlet_read_device_id_request_encode(&request, buf, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_VALUE,
                          modlet_read_device_id_request_decode(none, sizeof(none), &decoded));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_VALUE, modlet_read_device_id_request_decode(
                                                too_high, sizeof(too_high), &decoded));
}

static void test_request_accepts_each_read_code(void) {
    modlet_read_device_id_request_t request = {MODLET_FC_READ_DEVICE_IDENTIFICATION,
                                               MODLET_MEI_READ_DEVICE_IDENTIFICATION, 0u, 0u};
    modlet_read_device_id_request_t decoded;
    uint8_t pdu[4];
    size_t len = 0;
    uint8_t read_code;

    for (read_code = MODLET_DEVID_BASIC; read_code <= MODLET_DEVID_SPECIFIC; read_code++) {
        request.read_code = read_code;
        request.object_id =
            read_code == MODLET_DEVID_BASIC
                ? MODLET_DEVID_VENDOR_NAME
                : (read_code == MODLET_DEVID_REGULAR ? MODLET_DEVID_USER_APPLICATION_NAME : 0xFFu);
        TEST_ASSERT_EQUAL_INT(
            MODLET_OK, modlet_read_device_id_request_encode(&request, pdu, sizeof(pdu), &len));
        TEST_ASSERT_EQUAL_INT((int)sizeof(pdu), (int)len);
        TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_read_device_id_request_decode(pdu, len, &decoded));
        TEST_ASSERT_EQUAL_HEX8(read_code, decoded.read_code);
        TEST_ASSERT_EQUAL_HEX8(request.object_id, decoded.object_id);
    }
}

static void test_request_rejects_unsupported_function_or_mei(void) {
    modlet_read_device_id_request_t request = {MODLET_FC_READ_HOLDING_REGISTERS,
                                               MODLET_MEI_READ_DEVICE_IDENTIFICATION,
                                               MODLET_DEVID_BASIC, 0u};
    const uint8_t wrong_function[] = {0x03, 0x0E, 0x01, 0x00};
    const uint8_t wrong_mei[] = {0x2B, 0x0D, 0x01, 0x00};
    modlet_read_device_id_request_t decoded;
    uint8_t buf[4];
    size_t len;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_UNSUPPORTED_FUNCTION,
                          modlet_read_device_id_request_encode(&request, buf, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT(
        MODLET_ERR_UNSUPPORTED_FUNCTION,
        modlet_read_device_id_request_decode(wrong_function, sizeof(wrong_function), &decoded));
    TEST_ASSERT_EQUAL_INT(
        MODLET_ERR_UNSUPPORTED_FUNCTION,
        modlet_read_device_id_request_decode(wrong_mei, sizeof(wrong_mei), &decoded));
    request.function = MODLET_FC_READ_DEVICE_IDENTIFICATION;
    request.mei = 0x0Du;
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_UNSUPPORTED_FUNCTION,
                          modlet_read_device_id_request_encode(&request, buf, sizeof(buf), &len));
}

static void test_request_rejects_short_or_long_pdu(void) {
    const uint8_t short_pdu[] = {0x2B, 0x0E, 0x01};
    const uint8_t long_pdu[] = {0x2B, 0x0E, 0x01, 0x00, 0xAA};
    modlet_read_device_id_request_t decoded;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_TRUNCATED, modlet_read_device_id_request_decode(
                                                    short_pdu, sizeof(short_pdu), &decoded));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_MALFORMED, modlet_read_device_id_request_decode(
                                                    long_pdu, sizeof(long_pdu), &decoded));
}

static void test_request_rejects_each_truncated_prefix(void) {
    const uint8_t pdu[] = {0x2B, 0x0E, 0x04, 0xFF};
    modlet_read_device_id_request_t decoded;
    size_t len;

    for (len = 0u; len < sizeof(pdu); len++) {
        TEST_ASSERT_EQUAL_INT(MODLET_ERR_TRUNCATED,
                              modlet_read_device_id_request_decode(pdu, len, &decoded));
    }
}

static void test_request_encode_rejects_small_buffer(void) {
    const modlet_read_device_id_request_t request = {MODLET_FC_READ_DEVICE_IDENTIFICATION,
                                                     MODLET_MEI_READ_DEVICE_IDENTIFICATION,
                                                     MODLET_DEVID_BASIC, 0u};
    uint8_t buf[4] = {0xEE, 0xEE, 0xEE, 0xEE};
    size_t len = 99;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_BUFFER_TOO_SMALL,
                          modlet_read_device_id_request_encode(&request, buf, 3u, &len));
    TEST_ASSERT_EQUAL_INT(99, (int)len);
    TEST_ASSERT_EQUAL_HEX8(0xEE, buf[0]);
}

static void test_request_rejects_null_arguments(void) {
    const modlet_read_device_id_request_t request = {MODLET_FC_READ_DEVICE_IDENTIFICATION,
                                                     MODLET_MEI_READ_DEVICE_IDENTIFICATION,
                                                     MODLET_DEVID_BASIC, 0u};
    const uint8_t pdu[] = {0x2B, 0x0E, 0x01, 0x00};
    modlet_read_device_id_request_t decoded;
    uint8_t buf[4];
    size_t len;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_read_device_id_request_encode(NULL, buf, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_read_device_id_request_encode(&request, NULL, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_read_device_id_request_encode(&request, buf, sizeof(buf), NULL));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_read_device_id_request_decode(pdu, sizeof(pdu), NULL));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_read_device_id_request_decode(NULL, sizeof(pdu), &decoded));
}

static void test_encode_response(void) {
    const modlet_read_device_id_response_t response = {
        MODLET_FC_READ_DEVICE_IDENTIFICATION,
        MODLET_MEI_READ_DEVICE_IDENTIFICATION,
        MODLET_DEVID_BASIC,
        (uint8_t)(MODLET_DEVID_INDIVIDUAL_ACCESS | MODLET_DEVID_BASIC),
        0u,
        0u,
        3u,
        basic_objects};
    const uint8_t expected[] = {0x2B, 0x0E, 0x01, 0x81, 0x00, 0x00, 0x03, 0x00, 0x03, 'm', 'o',
                                'd',  0x01, 0x02, 'i',  'o',  0x02, 0x03, '1',  '.',  '0'};
    uint8_t buf[32];
    size_t len = 0;

    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_read_device_id_response_encode(&response, buf, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT((int)sizeof(expected), (int)len);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, buf, sizeof(expected));
}

static void test_decode_response(void) {
    const uint8_t pdu[] = {0x2B, 0x0E, 0x03, 0x83, 0x00, 0x00, 0x03, 0x00, 0x03, 'm',
                           'o',  'd',  0x01, 0x02, 'i',  'o',  0x80, 0x02, 0xAA, 0xBB};
    modlet_read_device_id_response_t response;
    modlet_device_id_object_t objects[3];

    TEST_ASSERT_EQUAL_INT(
        MODLET_OK, modlet_read_device_id_response_decode(pdu, sizeof(pdu), &response, objects, 3u));
    TEST_ASSERT_EQUAL_HEX8(MODLET_FC_READ_DEVICE_IDENTIFICATION, response.function);
    TEST_ASSERT_EQUAL_HEX8(MODLET_MEI_READ_DEVICE_IDENTIFICATION, response.mei);
    TEST_ASSERT_EQUAL_HEX8(MODLET_DEVID_EXTENDED, response.read_code);
    TEST_ASSERT_EQUAL_HEX8(MODLET_DEVID_INDIVIDUAL_ACCESS | MODLET_DEVID_EXTENDED,
                           response.conformity);
    TEST_ASSERT_EQUAL_HEX8(0, response.more_follows);
    TEST_ASSERT_EQUAL_HEX8(0, response.next_object_id);
    TEST_ASSERT_EQUAL_HEX8(3, response.count);
    TEST_ASSERT_EQUAL_PTR(objects, response.objects);
    TEST_ASSERT_EQUAL_HEX8(MODLET_DEVID_VENDOR_NAME, objects[0].id);
    TEST_ASSERT_EQUAL_HEX8(3, objects[0].length);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(vendor, objects[0].value, 3u);
    TEST_ASSERT_EQUAL_HEX8(MODLET_DEVID_PRODUCT_CODE, objects[1].id);
    TEST_ASSERT_EQUAL_HEX8(2, objects[1].length);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(product, objects[1].value, 2u);
    TEST_ASSERT_EQUAL_HEX8(0x80, objects[2].id);
    TEST_ASSERT_EQUAL_HEX8(2, objects[2].length);
    TEST_ASSERT_EQUAL_HEX8(0xAA, objects[2].value[0]);
    TEST_ASSERT_EQUAL_HEX8(0xBB, objects[2].value[1]);
}

static void test_response_maximum_object(void) {
    uint8_t value[MODLET_MAX_DEVICE_ID_OBJECT_LENGTH];
    const modlet_device_id_object_t object = {MODLET_DEVID_VENDOR_NAME,
                                              MODLET_MAX_DEVICE_ID_OBJECT_LENGTH, value};
    const modlet_read_device_id_response_t response = {
        MODLET_FC_READ_DEVICE_IDENTIFICATION,
        MODLET_MEI_READ_DEVICE_IDENTIFICATION,
        MODLET_DEVID_BASIC,
        (uint8_t)(MODLET_DEVID_INDIVIDUAL_ACCESS | MODLET_DEVID_BASIC),
        0u,
        0u,
        1u,
        &object};
    modlet_read_device_id_response_t decoded;
    modlet_device_id_object_t decoded_objects[1];
    uint8_t pdu[MODLET_MAX_PDU];
    size_t len = 0;
    size_t i;

    for (i = 0; i < MODLET_MAX_DEVICE_ID_OBJECT_LENGTH; i++) {
        value[i] = (uint8_t)i;
    }
    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_read_device_id_response_encode(&response, pdu, sizeof(pdu), &len));
    TEST_ASSERT_EQUAL_INT((int)MODLET_MAX_PDU, (int)len);

    TEST_ASSERT_EQUAL_INT(
        MODLET_OK, modlet_read_device_id_response_decode(pdu, len, &decoded, decoded_objects, 1u));
    TEST_ASSERT_EQUAL_HEX8(1, decoded.count);
    TEST_ASSERT_EQUAL_HEX8(MODLET_MAX_DEVICE_ID_OBJECT_LENGTH, decoded_objects[0].length);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(value, decoded_objects[0].value,
                                 MODLET_MAX_DEVICE_ID_OBJECT_LENGTH);
}

static void test_response_more_follows(void) {
    const modlet_read_device_id_response_t response = {
        MODLET_FC_READ_DEVICE_IDENTIFICATION,
        MODLET_MEI_READ_DEVICE_IDENTIFICATION,
        MODLET_DEVID_BASIC,
        (uint8_t)(MODLET_DEVID_INDIVIDUAL_ACCESS | MODLET_DEVID_BASIC),
        0xFFu,
        MODLET_DEVID_PRODUCT_CODE,
        1u,
        basic_objects};
    const uint8_t expected[] = {0x2B, 0x0E, 0x01, 0x81, 0xFF, 0x01,
                                0x01, 0x00, 0x03, 'm',  'o',  'd'};
    uint8_t buf[16];
    size_t len = 0;

    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_read_device_id_response_encode(&response, buf, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT((int)sizeof(expected), (int)len);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, buf, sizeof(expected));
}

static void test_specific_response_accepts_private_id_maximum(void) {
    const uint8_t value[] = {'x'};
    const modlet_device_id_object_t object = {0xFFu, 1u, value};
    const modlet_read_device_id_response_t response = {
        MODLET_FC_READ_DEVICE_IDENTIFICATION,
        MODLET_MEI_READ_DEVICE_IDENTIFICATION,
        MODLET_DEVID_SPECIFIC,
        (uint8_t)(MODLET_DEVID_INDIVIDUAL_ACCESS | MODLET_DEVID_EXTENDED),
        0u,
        0u,
        1u,
        &object};
    modlet_read_device_id_response_t decoded;
    modlet_device_id_object_t decoded_objects[1];
    uint8_t pdu[10];
    size_t len = 0;

    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_read_device_id_response_encode(&response, pdu, sizeof(pdu), &len));
    TEST_ASSERT_EQUAL_INT((int)sizeof(pdu), (int)len);
    TEST_ASSERT_EQUAL_INT(
        MODLET_OK, modlet_read_device_id_response_decode(pdu, len, &decoded, decoded_objects, 1u));
    TEST_ASSERT_EQUAL_HEX8(MODLET_DEVID_SPECIFIC, decoded.read_code);
    TEST_ASSERT_EQUAL_HEX8(0xFFu, decoded_objects[0].id);
    TEST_ASSERT_EQUAL_HEX8('x', decoded_objects[0].value[0]);
}

static void test_response_accepts_each_conformity_level_boundary(void) {
    const uint8_t value[] = {'x'};
    modlet_device_id_object_t object = {MODLET_DEVID_MAJOR_MINOR_REVISION, 1u, value};
    modlet_read_device_id_response_t response = {MODLET_FC_READ_DEVICE_IDENTIFICATION,
                                                 MODLET_MEI_READ_DEVICE_IDENTIFICATION,
                                                 MODLET_DEVID_EXTENDED,
                                                 MODLET_DEVID_BASIC,
                                                 0u,
                                                 0u,
                                                 1u,
                                                 &object};
    modlet_read_device_id_response_t decoded;
    modlet_device_id_object_t decoded_objects[1];
    uint8_t pdu[10];
    size_t len = 0;
    uint8_t level;

    for (level = MODLET_DEVID_BASIC; level <= MODLET_DEVID_EXTENDED; level++) {
        response.conformity = (uint8_t)(MODLET_DEVID_INDIVIDUAL_ACCESS | level);
        object.id =
            level == MODLET_DEVID_BASIC
                ? MODLET_DEVID_MAJOR_MINOR_REVISION
                : (level == MODLET_DEVID_REGULAR ? MODLET_DEVID_USER_APPLICATION_NAME : 0xFFu);
        TEST_ASSERT_EQUAL_INT(
            MODLET_OK, modlet_read_device_id_response_encode(&response, pdu, sizeof(pdu), &len));
        TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_read_device_id_response_decode(
                                             pdu, len, &decoded, decoded_objects, 1u));
        TEST_ASSERT_EQUAL_HEX8(response.conformity, decoded.conformity);
        TEST_ASSERT_EQUAL_HEX8(object.id, decoded_objects[0].id);
    }
}

static void test_response_rejects_invalid_continuation(void) {
    modlet_read_device_id_response_t response = {
        MODLET_FC_READ_DEVICE_IDENTIFICATION,
        MODLET_MEI_READ_DEVICE_IDENTIFICATION,
        MODLET_DEVID_BASIC,
        (uint8_t)(MODLET_DEVID_INDIVIDUAL_ACCESS | MODLET_DEVID_BASIC),
        0xFFu,
        MODLET_DEVID_MAJOR_MINOR_REVISION,
        3u,
        basic_objects};
    const uint8_t same_id[] = {0x2B, 0x0E, 0x01, 0x81, 0xFF, 0x02, 0x03, 0x00,
                               0x01, 'a',  0x01, 0x01, 'b',  0x02, 0x01, 'c'};
    const uint8_t reserved_id[] = {0x2B, 0x0E, 0x03, 0x83, 0xFF, 0x07, 0x01, 0x00, 0x01, 'a'};
    const uint8_t above_conformity[] = {0x2B, 0x0E, 0x02, 0x81, 0xFF, 0x03, 0x01, 0x00, 0x01, 'a'};
    const uint8_t specific_more[] = {0x2B, 0x0E, 0x04, 0x83, 0xFF, 0x80, 0x01, 0x04, 0x01, 'a'};
    modlet_read_device_id_response_t decoded;
    modlet_device_id_object_t objects[3];
    uint8_t buf[32];
    size_t len = 0;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_VALUE,
                          modlet_read_device_id_response_encode(&response, buf, sizeof(buf), &len));
    response.next_object_id = MODLET_DEVID_USER_APPLICATION_NAME + 1u;
    response.read_code = MODLET_DEVID_EXTENDED;
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_VALUE,
                          modlet_read_device_id_response_encode(&response, buf, sizeof(buf), &len));
    response.read_code = MODLET_DEVID_REGULAR;
    response.conformity = MODLET_DEVID_BASIC;
    response.count = 1u;
    response.next_object_id = MODLET_DEVID_VENDOR_URL;
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_VALUE,
                          modlet_read_device_id_response_encode(&response, buf, sizeof(buf), &len));

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_VALUE, modlet_read_device_id_response_decode(
                                                same_id, sizeof(same_id), &decoded, objects, 3u));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_VALUE,
                          modlet_read_device_id_response_decode(reserved_id, sizeof(reserved_id),
                                                                &decoded, objects, 3u));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_VALUE,
                          modlet_read_device_id_response_decode(
                              above_conformity, sizeof(above_conformity), &decoded, objects, 3u));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_VALUE,
                          modlet_read_device_id_response_decode(
                              specific_more, sizeof(specific_more), &decoded, objects, 3u));
}

static void test_response_rejects_objects_above_conformity(void) {
    const uint8_t regular_object_value[] = {'u'};
    const modlet_device_id_object_t regular_object = {MODLET_DEVID_VENDOR_URL, 1u,
                                                      regular_object_value};
    modlet_read_device_id_response_t response = {MODLET_FC_READ_DEVICE_IDENTIFICATION,
                                                 MODLET_MEI_READ_DEVICE_IDENTIFICATION,
                                                 MODLET_DEVID_REGULAR,
                                                 MODLET_DEVID_BASIC,
                                                 0u,
                                                 0u,
                                                 1u,
                                                 &regular_object};
    const uint8_t pdu[] = {0x2B, 0x0E, 0x02, 0x81, 0x00, 0x00, 0x01, 0x03, 0x01, 'u'};
    modlet_read_device_id_response_t decoded;
    modlet_device_id_object_t objects[1];
    uint8_t buf[16];
    size_t len = 0;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_VALUE,
                          modlet_read_device_id_response_encode(&response, buf, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_VALUE, modlet_read_device_id_response_decode(
                                                pdu, sizeof(pdu), &decoded, objects, 1u));
}

static void test_response_requires_valid_header_fields(void) {
    modlet_read_device_id_response_t response = {
        MODLET_FC_READ_DEVICE_IDENTIFICATION,
        MODLET_MEI_READ_DEVICE_IDENTIFICATION,
        MODLET_DEVID_BASIC,
        (uint8_t)(MODLET_DEVID_INDIVIDUAL_ACCESS | MODLET_DEVID_BASIC),
        0u,
        0u,
        3u,
        basic_objects};
    uint8_t buf[32];
    size_t len;

    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_read_device_id_response_encode(&response, buf, sizeof(buf), &len));

    response.read_code = MODLET_DEVID_SPECIFIC;
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_VALUE,
                          modlet_read_device_id_response_encode(&response, buf, sizeof(buf), &len));
    response.read_code = MODLET_DEVID_BASIC;

    response.conformity = 0u;
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_VALUE,
                          modlet_read_device_id_response_encode(&response, buf, sizeof(buf), &len));
    response.conformity = 0x04u;
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_VALUE,
                          modlet_read_device_id_response_encode(&response, buf, sizeof(buf), &len));
    response.conformity = 0x83u;

    response.more_follows = 1u;
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_VALUE,
                          modlet_read_device_id_response_encode(&response, buf, sizeof(buf), &len));
    response.more_follows = 0u;

    response.next_object_id = 1u;
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_VALUE,
                          modlet_read_device_id_response_encode(&response, buf, sizeof(buf), &len));
    response.next_object_id = 0u;

    response.count = 0u;
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_VALUE,
                          modlet_read_device_id_response_encode(&response, buf, sizeof(buf), &len));
    response.count = 3u;

    response.function = MODLET_FC_READ_HOLDING_REGISTERS;
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_UNSUPPORTED_FUNCTION,
                          modlet_read_device_id_response_encode(&response, buf, sizeof(buf), &len));
    response.function = MODLET_FC_READ_DEVICE_IDENTIFICATION;
    response.mei = 0x0Du;
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_UNSUPPORTED_FUNCTION,
                          modlet_read_device_id_response_encode(&response, buf, sizeof(buf), &len));
}

static void test_response_rejects_invalid_objects(void) {
    const modlet_device_id_object_t zero_length = {0u, 0u, vendor};
    const modlet_device_id_object_t too_long = {0u, MODLET_MAX_DEVICE_ID_OBJECT_LENGTH + 1u,
                                                vendor};
    const modlet_device_id_object_t null_value = {0u, 1u, NULL};
    const modlet_device_id_object_t basic_out_of_range = {3u, 1u, vendor};
    const modlet_device_id_object_t regular_reserved = {0x07u, 1u, vendor};
    const modlet_device_id_object_t unsorted[2] = {{1u, 1u, vendor}, {0u, 1u, vendor}};
    const modlet_device_id_object_t duplicate[2] = {{1u, 1u, vendor}, {1u, 1u, product}};
    modlet_read_device_id_response_t response = {
        MODLET_FC_READ_DEVICE_IDENTIFICATION,
        MODLET_MEI_READ_DEVICE_IDENTIFICATION,
        MODLET_DEVID_BASIC,
        (uint8_t)(MODLET_DEVID_INDIVIDUAL_ACCESS | MODLET_DEVID_BASIC),
        0u,
        0u,
        1u,
        &zero_length};
    uint8_t buf[32];
    size_t len;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_VALUE,
                          modlet_read_device_id_response_encode(&response, buf, sizeof(buf), &len));
    response.objects = &too_long;
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_VALUE,
                          modlet_read_device_id_response_encode(&response, buf, sizeof(buf), &len));
    response.objects = &null_value;
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_read_device_id_response_encode(&response, buf, sizeof(buf), &len));
    response.objects = &basic_out_of_range;
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_VALUE,
                          modlet_read_device_id_response_encode(&response, buf, sizeof(buf), &len));
    response.read_code = MODLET_DEVID_REGULAR;
    response.objects = &regular_reserved;
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_VALUE,
                          modlet_read_device_id_response_encode(&response, buf, sizeof(buf), &len));
    response.read_code = MODLET_DEVID_EXTENDED;
    response.objects = &regular_reserved;
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_VALUE,
                          modlet_read_device_id_response_encode(&response, buf, sizeof(buf), &len));
    response.read_code = MODLET_DEVID_SPECIFIC;
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_VALUE,
                          modlet_read_device_id_response_encode(&response, buf, sizeof(buf), &len));
    response.read_code = MODLET_DEVID_REGULAR;
    response.count = 2u;
    response.objects = unsorted;
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_VALUE,
                          modlet_read_device_id_response_encode(&response, buf, sizeof(buf), &len));
    response.objects = duplicate;
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_VALUE,
                          modlet_read_device_id_response_encode(&response, buf, sizeof(buf), &len));
}

static void test_response_rejects_pdu_overflow(void) {
    uint8_t value[MODLET_MAX_DEVICE_ID_OBJECT_LENGTH] = {0};
    const modlet_device_id_object_t objects[2] = {
        {0x00u, MODLET_MAX_DEVICE_ID_OBJECT_LENGTH, value},
        {0x80u, MODLET_MAX_DEVICE_ID_OBJECT_LENGTH, value}};
    const modlet_read_device_id_response_t response = {
        MODLET_FC_READ_DEVICE_IDENTIFICATION,
        MODLET_MEI_READ_DEVICE_IDENTIFICATION,
        MODLET_DEVID_EXTENDED,
        (uint8_t)(MODLET_DEVID_INDIVIDUAL_ACCESS | MODLET_DEVID_EXTENDED),
        0u,
        0u,
        2u,
        objects};
    uint8_t buf[MODLET_MAX_PDU];
    size_t len;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_MALFORMED,
                          modlet_read_device_id_response_encode(&response, buf, sizeof(buf), &len));
}

static void test_response_encode_rejects_small_buffer(void) {
    const modlet_read_device_id_response_t response = {
        MODLET_FC_READ_DEVICE_IDENTIFICATION,
        MODLET_MEI_READ_DEVICE_IDENTIFICATION,
        MODLET_DEVID_BASIC,
        (uint8_t)(MODLET_DEVID_INDIVIDUAL_ACCESS | MODLET_DEVID_BASIC),
        0u,
        0u,
        3u,
        basic_objects};
    uint8_t buf[21] = {0};
    size_t len = 99;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_BUFFER_TOO_SMALL,
                          modlet_read_device_id_response_encode(&response, buf, 20u, &len));
    TEST_ASSERT_EQUAL_INT(99, (int)len);
    TEST_ASSERT_EQUAL_HEX8(0, buf[0]);
}

static void test_response_decode_rejects_header_errors(void) {
    const uint8_t no_objects[] = {0x2B, 0x0E, 0x01, 0x81, 0x00, 0x00, 0x00};
    const uint8_t bad_read_code[] = {0x2B, 0x0E, 0x05, 0x83, 0x00, 0x00, 0x01, 0x00, 0x01, 'x'};
    const uint8_t bad_conformity[] = {0x2B, 0x0E, 0x01, 0x80, 0x00, 0x00, 0x01, 0x00, 0x01, 'x'};
    const uint8_t bad_more[] = {0x2B, 0x0E, 0x01, 0x83, 0x01, 0x01, 0x01, 0x00, 0x01, 'x'};
    const uint8_t bad_next[] = {0x2B, 0x0E, 0x01, 0x83, 0x00, 0x01, 0x01, 0x00, 0x01, 'x'};
    const uint8_t specific_two[] = {0x2B, 0x0E, 0x04, 0x83, 0x00, 0x00, 0x02,
                                    0x00, 0x01, 'x',  0x01, 0x01, 'y'};
    modlet_read_device_id_response_t response;
    modlet_device_id_object_t objects[3];

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_VALUE,
                          modlet_read_device_id_response_decode(no_objects, sizeof(no_objects),
                                                                &response, objects, 3u));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_VALUE,
                          modlet_read_device_id_response_decode(
                              bad_read_code, sizeof(bad_read_code), &response, objects, 3u));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_VALUE,
                          modlet_read_device_id_response_decode(
                              bad_conformity, sizeof(bad_conformity), &response, objects, 3u));
    TEST_ASSERT_EQUAL_INT(
        MODLET_ERR_VALUE,
        modlet_read_device_id_response_decode(bad_more, sizeof(bad_more), &response, objects, 3u));
    TEST_ASSERT_EQUAL_INT(
        MODLET_ERR_VALUE,
        modlet_read_device_id_response_decode(bad_next, sizeof(bad_next), &response, objects, 3u));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_VALUE,
                          modlet_read_device_id_response_decode(specific_two, sizeof(specific_two),
                                                                &response, objects, 3u));
}

static void test_response_decode_rejects_object_errors(void) {
    const uint8_t zero_length[] = {0x2B, 0x0E, 0x01, 0x83, 0x00, 0x00, 0x01, 0x00, 0x00};
    const uint8_t oversized_length[] = {
        0x2B, 0x0E, 0x01, 0x83, 0x00, 0x00, 0x01, 0x00, MODLET_MAX_DEVICE_ID_OBJECT_LENGTH + 1u};
    const uint8_t short_value[] = {0x2B, 0x0E, 0x01, 0x83, 0x00, 0x00, 0x01, 0x00, 0x02, 'x'};
    const uint8_t trailing[] = {0x2B, 0x0E, 0x01, 0x83, 0x00, 0x00, 0x01, 0x00, 0x01, 'x', 0xAA};
    const uint8_t out_of_range[] = {0x2B, 0x0E, 0x01, 0x83, 0x00, 0x00, 0x01, 0x03, 0x01, 'x'};
    const uint8_t reserved[] = {0x2B, 0x0E, 0x03, 0x83, 0x00, 0x00, 0x01, 0x07, 0x01, 'x'};
    const uint8_t unsorted[] = {0x2B, 0x0E, 0x02, 0x83, 0x00, 0x00, 0x02,
                                0x01, 0x01, 'x',  0x00, 0x01, 'y'};
    const uint8_t duplicate[] = {0x2B, 0x0E, 0x02, 0x83, 0x00, 0x00, 0x02,
                                 0x01, 0x01, 'x',  0x01, 0x01, 'y'};
    modlet_read_device_id_response_t response;
    modlet_device_id_object_t objects[3];

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_VALUE,
                          modlet_read_device_id_response_decode(zero_length, sizeof(zero_length),
                                                                &response, objects, 3u));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_VALUE,
                          modlet_read_device_id_response_decode(
                              oversized_length, sizeof(oversized_length), &response, objects, 3u));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_TRUNCATED,
                          modlet_read_device_id_response_decode(short_value, sizeof(short_value),
                                                                &response, objects, 3u));
    TEST_ASSERT_EQUAL_INT(
        MODLET_ERR_MALFORMED,
        modlet_read_device_id_response_decode(trailing, sizeof(trailing), &response, objects, 3u));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_VALUE,
                          modlet_read_device_id_response_decode(out_of_range, sizeof(out_of_range),
                                                                &response, objects, 3u));
    TEST_ASSERT_EQUAL_INT(
        MODLET_ERR_VALUE,
        modlet_read_device_id_response_decode(reserved, sizeof(reserved), &response, objects, 3u));
    TEST_ASSERT_EQUAL_INT(
        MODLET_ERR_VALUE,
        modlet_read_device_id_response_decode(unsorted, sizeof(unsorted), &response, objects, 3u));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_VALUE,
                          modlet_read_device_id_response_decode(duplicate, sizeof(duplicate),
                                                                &response, objects, 3u));
}

static void test_response_rejects_each_truncated_prefix(void) {
    const uint8_t pdu[] = {0x2B, 0x0E, 0x01, 0x81, 0x00, 0x00, 0x01, 0x00, 0x02, 'x', 'y'};
    modlet_read_device_id_response_t response;
    modlet_device_id_object_t objects[1];
    size_t len;

    for (len = 0u; len < sizeof(pdu); len++) {
        TEST_ASSERT_EQUAL_INT(MODLET_ERR_TRUNCATED, modlet_read_device_id_response_decode(
                                                        pdu, len, &response, objects, 1u));
    }
}

static void test_response_decode_rejects_small_output_or_input(void) {
    const uint8_t pdu[] = {0x2B, 0x0E, 0x01, 0x83, 0x00, 0x00, 0x03, 0x00,
                           0x01, 'a',  0x01, 0x01, 'b',  0x02, 0x01, 'c'};
    const uint8_t oversized[MODLET_MAX_PDU + 1u] = {0};
    modlet_read_device_id_response_t response;
    modlet_device_id_object_t objects[3] = {
        {0xEEu, 0xEEu, NULL}, {0xEEu, 0xEEu, NULL}, {0xEEu, 0xEEu, NULL}};

    TEST_ASSERT_EQUAL_INT(
        MODLET_ERR_BUFFER_TOO_SMALL,
        modlet_read_device_id_response_decode(pdu, sizeof(pdu), &response, objects, 2u));
    TEST_ASSERT_EQUAL_HEX8(0xEE, objects[0].id);
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_MALFORMED,
                          modlet_read_device_id_response_decode(oversized, sizeof(oversized),
                                                                &response, objects, 3u));
}

static void test_response_rejects_null_arguments(void) {
    const modlet_read_device_id_response_t response = {
        MODLET_FC_READ_DEVICE_IDENTIFICATION,
        MODLET_MEI_READ_DEVICE_IDENTIFICATION,
        MODLET_DEVID_BASIC,
        (uint8_t)(MODLET_DEVID_INDIVIDUAL_ACCESS | MODLET_DEVID_BASIC),
        0u,
        0u,
        3u,
        basic_objects};
    const uint8_t pdu[] = {0x2B, 0x0E, 0x01, 0x81, 0x00, 0x00, 0x01, 0x00, 0x01, 'x'};
    modlet_read_device_id_response_t decoded;
    uint8_t buf[32];
    modlet_device_id_object_t objects[1];
    size_t len;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_read_device_id_response_encode(NULL, buf, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER, modlet_read_device_id_response_encode(
                                                       &response, NULL, sizeof(buf), &len));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_read_device_id_response_encode(&response, buf, sizeof(buf), NULL));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER, modlet_read_device_id_response_decode(
                                                       pdu, sizeof(pdu), NULL, objects, 1u));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER, modlet_read_device_id_response_decode(
                                                       NULL, sizeof(pdu), &decoded, objects, 1u));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER, modlet_read_device_id_response_decode(
                                                       pdu, sizeof(pdu), &decoded, NULL, 1u));
}

static void test_response_decode_rejects_unsupported_function(void) {
    const uint8_t wrong_function[] = {0x03, 0x0E, 0x01, 0x81, 0x00, 0x00, 0x01, 0x00, 0x01, 'x'};
    const uint8_t wrong_mei[] = {0x2B, 0x0D, 0x01, 0x81, 0x00, 0x00, 0x01, 0x00, 0x01, 'x'};
    modlet_read_device_id_response_t response;
    modlet_device_id_object_t objects[1];

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_UNSUPPORTED_FUNCTION,
                          modlet_read_device_id_response_decode(
                              wrong_function, sizeof(wrong_function), &response, objects, 1u));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_UNSUPPORTED_FUNCTION,
                          modlet_read_device_id_response_decode(wrong_mei, sizeof(wrong_mei),
                                                                &response, objects, 1u));
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_encode_request);
    RUN_TEST(test_decode_request);
    RUN_TEST(test_request_rejects_invalid_read_code);
    RUN_TEST(test_request_accepts_each_read_code);
    RUN_TEST(test_request_rejects_unsupported_function_or_mei);
    RUN_TEST(test_request_rejects_short_or_long_pdu);
    RUN_TEST(test_request_rejects_each_truncated_prefix);
    RUN_TEST(test_request_encode_rejects_small_buffer);
    RUN_TEST(test_request_rejects_null_arguments);
    RUN_TEST(test_encode_response);
    RUN_TEST(test_decode_response);
    RUN_TEST(test_response_maximum_object);
    RUN_TEST(test_response_more_follows);
    RUN_TEST(test_specific_response_accepts_private_id_maximum);
    RUN_TEST(test_response_accepts_each_conformity_level_boundary);
    RUN_TEST(test_response_rejects_invalid_continuation);
    RUN_TEST(test_response_rejects_objects_above_conformity);
    RUN_TEST(test_response_requires_valid_header_fields);
    RUN_TEST(test_response_rejects_invalid_objects);
    RUN_TEST(test_response_rejects_pdu_overflow);
    RUN_TEST(test_response_encode_rejects_small_buffer);
    RUN_TEST(test_response_decode_rejects_header_errors);
    RUN_TEST(test_response_decode_rejects_object_errors);
    RUN_TEST(test_response_rejects_each_truncated_prefix);
    RUN_TEST(test_response_decode_rejects_small_output_or_input);
    RUN_TEST(test_response_rejects_null_arguments);
    RUN_TEST(test_response_decode_rejects_unsupported_function);
    return UNITY_END();
}
