#include "modlet/modlet.h"
#include "unity.h"

void setUp(void) {}
void tearDown(void) {}

static void assert_crc(u16 expected, const u8 *data, usize len) {
    TEST_ASSERT_EQUAL_HEX16(expected, modlet_crc16(data, len));
}

static void test_empty_input(void) {
    assert_crc(0xFFFFu, NULL, 0);
}

static void test_read_holding_registers_request(void) {
    const u8 frame[] = {0x01, 0x03, 0x00, 0x00, 0x00, 0x01};

    assert_crc(0x0A84u, frame, sizeof(frame));
}

static void test_spec_serial_line_example(void) {
    const u8 frame[] = {0x11, 0x03, 0x00, 0x6B, 0x00, 0x03};

    assert_crc(0x8776u, frame, sizeof(frame));
}

static void test_read_ten_registers_request(void) {
    const u8 frame[] = {0x01, 0x03, 0x00, 0x00, 0x00, 0x0A};

    assert_crc(0xCDC5u, frame, sizeof(frame));
}

static void test_write_single_register_request(void) {
    const u8 frame[] = {0x01, 0x06, 0x00, 0x01, 0x00, 0x03};

    assert_crc(0x0B98u, frame, sizeof(frame));
}

static void test_all_ones(void) {
    const u8 frame[] = {0xFF, 0xFF, 0xFF, 0xFF};

    assert_crc(0xB001u, frame, sizeof(frame));
}

static void test_only_first_len_bytes_are_covered(void) {
    const u8 frame[] = {0x01, 0x03, 0x00, 0x00, 0x00, 0x01, 0xDE, 0xAD};

    assert_crc(0x0A84u, frame, 6);
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_empty_input);
    RUN_TEST(test_read_holding_registers_request);
    RUN_TEST(test_spec_serial_line_example);
    RUN_TEST(test_read_ten_registers_request);
    RUN_TEST(test_write_single_register_request);
    RUN_TEST(test_all_ones);
    RUN_TEST(test_only_first_len_bytes_are_covered);
    return UNITY_END();
}
