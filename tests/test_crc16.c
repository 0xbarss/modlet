#include "modlet/modlet.h"
#include "unity.h"

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

void setUp(void) {}
void tearDown(void) {}

static void assert_crc(uint16_t expected, const uint8_t *data, size_t len) {
    TEST_ASSERT_EQUAL_HEX16(expected, modlet_crc16(data, len));
}

static void assert_crc_all(uint16_t expected, const uint8_t *data, size_t len) {
    TEST_ASSERT_EQUAL_HEX16(expected, modlet_crc16_bitwise(data, len));
    TEST_ASSERT_EQUAL_HEX16(expected, modlet_crc16_nibble(data, len));
    TEST_ASSERT_EQUAL_HEX16(expected, modlet_crc16_table(data, len));
}

static void assert_crc_match(const uint8_t *data, size_t len) {
    TEST_ASSERT_EQUAL_HEX16(modlet_crc16_bitwise(data, len), modlet_crc16_nibble(data, len));
    TEST_ASSERT_EQUAL_HEX16(modlet_crc16_bitwise(data, len), modlet_crc16_table(data, len));
    TEST_ASSERT_EQUAL_HEX16(modlet_crc16_nibble(data, len), modlet_crc16_table(data, len));
}

static void test_empty_input(void) {
    assert_crc(0xFFFFu, NULL, 0);
}

static void test_read_holding_registers_request(void) {
    const uint8_t frame[] = {0x01, 0x03, 0x00, 0x00, 0x00, 0x01};

    assert_crc_all(0x0A84u, frame, sizeof(frame));
}

static void test_spec_serial_line_example(void) {
    const uint8_t frame[] = {0x11, 0x03, 0x00, 0x6B, 0x00, 0x03};

    assert_crc_all(0x8776u, frame, sizeof(frame));
}

static void test_read_ten_registers_request(void) {
    const uint8_t frame[] = {0x01, 0x03, 0x00, 0x00, 0x00, 0x0A};

    assert_crc_all(0xCDC5u, frame, sizeof(frame));
}

static void test_write_single_register_request(void) {
    const uint8_t frame[] = {0x01, 0x06, 0x00, 0x01, 0x00, 0x03};

    assert_crc_all(0x0B98u, frame, sizeof(frame));
}

static void test_all_ones(void) {
    const uint8_t frame[] = {0xFF, 0xFF, 0xFF, 0xFF};

    assert_crc_all(0xB001u, frame, sizeof(frame));
}

static void test_only_first_len_bytes_are_covered(void) {
    const uint8_t frame[] = {0x01, 0x03, 0x00, 0x00, 0x00, 0x01, 0xDE, 0xAD};

    assert_crc_all(0x0A84u, frame, 6);
}

static void test_modbus_spec_123456789(void) {
    const uint8_t data[] = "123456789";

    assert_crc_all(0x4B37u, data, sizeof(data) - 1u);
}

static void test_all_three_modes_match_on_random_buffers(void) {
    /* Deterministic PRNG so the test is reproducible. */
    uint32_t seed = 0x12345678u;
    uint8_t buf[256];
    size_t i;
    size_t trial;

    for (trial = 0; trial < 100u; trial++) {
        size_t len = (size_t)((seed % 255u) + 1u);
        seed = seed * 1103515245u + 12345u;

        for (i = 0; i < len; i++) {
            seed = seed * 1103515245u + 12345u;
            buf[i] = (uint8_t)(seed >> 16);
        }

        assert_crc_match(buf, len);
    }
}

static void test_all_three_modes_match_on_boundary_lengths(void) {
    const uint8_t data[] = {0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08,
                            0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F, 0x10};
    size_t len;

    /* Test all lengths from 0 through sizeof(data). */
    for (len = 0u; len <= sizeof(data); len++) {
        assert_crc_match(data, len);
    }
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
    RUN_TEST(test_modbus_spec_123456789);
    RUN_TEST(test_all_three_modes_match_on_random_buffers);
    RUN_TEST(test_all_three_modes_match_on_boundary_lengths);
    return UNITY_END();
}
