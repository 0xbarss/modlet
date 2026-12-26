#include "cursor.h"
#include "unity.h"

void setUp(void) {}
void tearDown(void) {}

static void test_reader_reads_big_endian_fields(void) {
    const uint8_t frame[] = {0x12, 0x34, 0x56, 0x78};
    modlet_reader_t reader;

    modlet_reader_init(&reader, frame, sizeof(frame));
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_reader_status(&reader));
    TEST_ASSERT_EQUAL_INT(4, (int)modlet_reader_remaining(&reader));

    TEST_ASSERT_EQUAL_HEX16(0x1234, modlet_reader_get_u16(&reader));
    TEST_ASSERT_EQUAL_INT(2, (int)modlet_reader_remaining(&reader));
    TEST_ASSERT_EQUAL_HEX16(0x5678, modlet_reader_get_u16(&reader));
    TEST_ASSERT_EQUAL_INT(0, (int)modlet_reader_remaining(&reader));
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_reader_status(&reader));
}

static void test_reader_takes_bytes_sequentially(void) {
    const uint8_t frame[] = {0x01, 0x02, 0x03};
    modlet_reader_t reader;
    const uint8_t *view;

    modlet_reader_init(&reader, frame, sizeof(frame));

    view = modlet_reader_take(&reader, 2);
    TEST_ASSERT_NOT_NULL(view);
    TEST_ASSERT_EQUAL_HEX8(0x01, view[0]);
    TEST_ASSERT_EQUAL_HEX8(0x02, view[1]);
    TEST_ASSERT_EQUAL_INT(1, (int)modlet_reader_remaining(&reader));
    TEST_ASSERT_EQUAL_HEX8(0x03, modlet_reader_get_u8(&reader));
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_reader_status(&reader));
}

static void test_reader_rejects_truncated_field(void) {
    const uint8_t frame[] = {0x12};
    modlet_reader_t reader;

    modlet_reader_init(&reader, frame, sizeof(frame));

    TEST_ASSERT_EQUAL_HEX16(0x0000, modlet_reader_get_u16(&reader));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_TRUNCATED, modlet_reader_status(&reader));
    TEST_ASSERT_EQUAL_INT(1, (int)modlet_reader_remaining(&reader));

    TEST_ASSERT_EQUAL_HEX8(0x00, modlet_reader_get_u8(&reader));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_TRUNCATED, modlet_reader_status(&reader));
    TEST_ASSERT_EQUAL_INT(1, (int)modlet_reader_remaining(&reader));
}

static void test_reader_rejects_truncated_take(void) {
    const uint8_t frame[] = {0x01, 0x02};
    modlet_reader_t reader;

    modlet_reader_init(&reader, frame, sizeof(frame));

    TEST_ASSERT_NULL(modlet_reader_take(&reader, 3));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_TRUNCATED, modlet_reader_status(&reader));
    TEST_ASSERT_EQUAL_INT(2, (int)modlet_reader_remaining(&reader));
}

static void test_reader_accepts_empty_input(void) {
    modlet_reader_t reader;

    modlet_reader_init(&reader, NULL, 0);
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_reader_status(&reader));
    TEST_ASSERT_EQUAL_INT(0, (int)modlet_reader_remaining(&reader));

    TEST_ASSERT_EQUAL_HEX8(0x00, modlet_reader_get_u8(&reader));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_TRUNCATED, modlet_reader_status(&reader));
}

static void test_reader_rejects_null_data_with_length(void) {
    modlet_reader_t reader;

    modlet_reader_init(&reader, NULL, 4);
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER, modlet_reader_status(&reader));
    TEST_ASSERT_EQUAL_INT(4, (int)modlet_reader_remaining(&reader));

    TEST_ASSERT_NULL(modlet_reader_take(&reader, 1));
    TEST_ASSERT_EQUAL_HEX8(0x00, modlet_reader_get_u8(&reader));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER, modlet_reader_status(&reader));
}

static void test_reader_fail_keeps_first_error(void) {
    const uint8_t frame[] = {0x01};
    modlet_reader_t reader;

    modlet_reader_init(&reader, frame, sizeof(frame));

    modlet_reader_fail(&reader, MODLET_ERR_MALFORMED);
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_MALFORMED, modlet_reader_status(&reader));

    modlet_reader_fail(&reader, MODLET_ERR_CRC);
    modlet_reader_fail(&reader, MODLET_OK);
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_MALFORMED, modlet_reader_status(&reader));
    TEST_ASSERT_NULL(modlet_reader_take(&reader, 1));
}

static void test_writer_writes_big_endian_fields(void) {
    const uint8_t tail[] = {0xAA, 0xBB};
    uint8_t buf[8] = {0};
    modlet_writer_t writer;

    modlet_writer_init(&writer, buf, sizeof(buf));

    modlet_writer_put_u8(&writer, 0x01);
    modlet_writer_put_u16(&writer, 0x1234);
    modlet_writer_put(&writer, tail, sizeof(tail));

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_writer_status(&writer));
    TEST_ASSERT_EQUAL_INT(5, (int)modlet_writer_size(&writer));

    TEST_ASSERT_EQUAL_HEX8(0x01, buf[0]);
    TEST_ASSERT_EQUAL_HEX8(0x12, buf[1]);
    TEST_ASSERT_EQUAL_HEX8(0x34, buf[2]);
    TEST_ASSERT_EQUAL_HEX8(0xAA, buf[3]);
    TEST_ASSERT_EQUAL_HEX8(0xBB, buf[4]);
    TEST_ASSERT_EQUAL_HEX8(0x00, buf[5]);
}

static void test_writer_accepts_exact_capacity(void) {
    uint8_t buf[3] = {0};
    modlet_writer_t writer;

    modlet_writer_init(&writer, buf, sizeof(buf));

    modlet_writer_put_u8(&writer, 0x01);
    modlet_writer_put_u16(&writer, 0x0203);

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_writer_status(&writer));
    TEST_ASSERT_EQUAL_INT(3, (int)modlet_writer_size(&writer));
    TEST_ASSERT_EQUAL_HEX8(0x01, buf[0]);
    TEST_ASSERT_EQUAL_HEX8(0x02, buf[1]);
    TEST_ASSERT_EQUAL_HEX8(0x03, buf[2]);
}

static void test_writer_overflow_leaves_buffer_untouched(void) {
    uint8_t buf[3] = {0xEE, 0xEE, 0xEE};
    modlet_writer_t writer;

    modlet_writer_init(&writer, buf, sizeof(buf));

    modlet_writer_put_u16(&writer, 0x1234);
    modlet_writer_put_u16(&writer, 0x5678);

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_BUFFER_TOO_SMALL, modlet_writer_status(&writer));
    TEST_ASSERT_EQUAL_INT(2, (int)modlet_writer_size(&writer));
    TEST_ASSERT_EQUAL_HEX8(0x12, buf[0]);
    TEST_ASSERT_EQUAL_HEX8(0x34, buf[1]);
    TEST_ASSERT_EQUAL_HEX8(0xEE, buf[2]);

    modlet_writer_put_u8(&writer, 0x99);
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_BUFFER_TOO_SMALL, modlet_writer_status(&writer));
    TEST_ASSERT_EQUAL_INT(2, (int)modlet_writer_size(&writer));
    TEST_ASSERT_EQUAL_HEX8(0xEE, buf[2]);
}

static void test_writer_accepts_empty_buffer(void) {
    modlet_writer_t writer;

    modlet_writer_init(&writer, NULL, 0);
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_writer_status(&writer));

    modlet_writer_put_u8(&writer, 0x01);
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_BUFFER_TOO_SMALL, modlet_writer_status(&writer));
    TEST_ASSERT_EQUAL_INT(0, (int)modlet_writer_size(&writer));
}

static void test_writer_rejects_null_buffer_with_capacity(void) {
    modlet_writer_t writer;

    modlet_writer_init(&writer, NULL, 4);
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER, modlet_writer_status(&writer));

    modlet_writer_put_u8(&writer, 0x01);
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER, modlet_writer_status(&writer));
    TEST_ASSERT_EQUAL_INT(0, (int)modlet_writer_size(&writer));
}

static void test_writer_rejects_null_source(void) {
    uint8_t buf[4] = {0};
    modlet_writer_t writer;

    modlet_writer_init(&writer, buf, sizeof(buf));

    modlet_writer_put(&writer, NULL, 1);
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER, modlet_writer_status(&writer));
    TEST_ASSERT_EQUAL_INT(0, (int)modlet_writer_size(&writer));
}

static void test_writer_fail_keeps_first_error(void) {
    uint8_t buf[4] = {0};
    modlet_writer_t writer;

    modlet_writer_init(&writer, buf, sizeof(buf));

    modlet_writer_fail(&writer, MODLET_ERR_QUANTITY);
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_QUANTITY, modlet_writer_status(&writer));

    modlet_writer_fail(&writer, MODLET_ERR_MALFORMED);
    modlet_writer_fail(&writer, MODLET_OK);
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_QUANTITY, modlet_writer_status(&writer));

    modlet_writer_put_u8(&writer, 0x01);
    TEST_ASSERT_EQUAL_INT(0, (int)modlet_writer_size(&writer));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_QUANTITY, modlet_writer_status(&writer));
}

static void test_null_context_is_rejected(void) {
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER, modlet_reader_status(NULL));
    TEST_ASSERT_EQUAL_INT(0, (int)modlet_reader_remaining(NULL));
    TEST_ASSERT_EQUAL_HEX8(0x00, modlet_reader_get_u8(NULL));
    TEST_ASSERT_EQUAL_HEX16(0x0000, modlet_reader_get_u16(NULL));
    TEST_ASSERT_NULL(modlet_reader_take(NULL, 1));

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER, modlet_writer_status(NULL));
    TEST_ASSERT_EQUAL_INT(0, (int)modlet_writer_size(NULL));

    modlet_writer_put_u8(NULL, 0x01);
    modlet_writer_put_u16(NULL, 0x0102);
    modlet_writer_put(NULL, NULL, 1);
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER, modlet_writer_status(NULL));
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_reader_reads_big_endian_fields);
    RUN_TEST(test_reader_takes_bytes_sequentially);
    RUN_TEST(test_reader_rejects_truncated_field);
    RUN_TEST(test_reader_rejects_truncated_take);
    RUN_TEST(test_reader_accepts_empty_input);
    RUN_TEST(test_reader_rejects_null_data_with_length);
    RUN_TEST(test_reader_fail_keeps_first_error);
    RUN_TEST(test_writer_writes_big_endian_fields);
    RUN_TEST(test_writer_accepts_exact_capacity);
    RUN_TEST(test_writer_overflow_leaves_buffer_untouched);
    RUN_TEST(test_writer_accepts_empty_buffer);
    RUN_TEST(test_writer_rejects_null_buffer_with_capacity);
    RUN_TEST(test_writer_rejects_null_source);
    RUN_TEST(test_writer_fail_keeps_first_error);
    RUN_TEST(test_null_context_is_rejected);
    return UNITY_END();
}
