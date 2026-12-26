#include "bytes.h"
#include "unity.h"

void setUp(void) {}
void tearDown(void) {}

static void test_load_known_encodings(void) {
    const uint8_t zero[] = {0x00, 0x00};
    const uint8_t one[] = {0x00, 0x01};
    const uint8_t low[] = {0x00, 0xFF};
    const uint8_t high[] = {0xFF, 0x00};
    const uint8_t middle[] = {0x12, 0x34};
    const uint8_t full[] = {0xFF, 0xFF};

    TEST_ASSERT_EQUAL_HEX16(0x0000, modlet_be16_get(zero));
    TEST_ASSERT_EQUAL_HEX16(0x0001, modlet_be16_get(one));
    TEST_ASSERT_EQUAL_HEX16(0x00FF, modlet_be16_get(low));
    TEST_ASSERT_EQUAL_HEX16(0xFF00, modlet_be16_get(high));
    TEST_ASSERT_EQUAL_HEX16(0x1234, modlet_be16_get(middle));
    TEST_ASSERT_EQUAL_HEX16(0xFFFF, modlet_be16_get(full));
}

static void test_store_known_encodings(void) {
    uint8_t buf[2];

    modlet_be16_put(buf, 0x0000);
    TEST_ASSERT_EQUAL_HEX8(0x00, buf[0]);
    TEST_ASSERT_EQUAL_HEX8(0x00, buf[1]);

    modlet_be16_put(buf, 0x1234);
    TEST_ASSERT_EQUAL_HEX8(0x12, buf[0]);
    TEST_ASSERT_EQUAL_HEX8(0x34, buf[1]);

    modlet_be16_put(buf, 0xFF00);
    TEST_ASSERT_EQUAL_HEX8(0xFF, buf[0]);
    TEST_ASSERT_EQUAL_HEX8(0x00, buf[1]);

    modlet_be16_put(buf, 0x00FF);
    TEST_ASSERT_EQUAL_HEX8(0x00, buf[0]);
    TEST_ASSERT_EQUAL_HEX8(0xFF, buf[1]);
}

static void test_round_trip_all_values(void) {
    uint8_t buf[2];
    uint32_t value;

    for (value = 0; value <= 0xFFFFu; value++) {
        modlet_be16_put(buf, (uint16_t)value);
        TEST_ASSERT_EQUAL_HEX16((uint16_t)value, modlet_be16_get(buf));
    }
}

static void test_store_leaves_neighbors_untouched(void) {
    uint8_t buf[4] = {0xAA, 0x00, 0x00, 0xBB};

    modlet_be16_put(&buf[1], 0x1234);
    TEST_ASSERT_EQUAL_HEX8(0xAA, buf[0]);
    TEST_ASSERT_EQUAL_HEX8(0xBB, buf[3]);
}

static void test_load_does_not_modify_input(void) {
    uint8_t buf[2] = {0x12, 0x34};

    TEST_ASSERT_EQUAL_HEX16(0x1234, modlet_be16_get(buf));
    TEST_ASSERT_EQUAL_HEX8(0x12, buf[0]);
    TEST_ASSERT_EQUAL_HEX8(0x34, buf[1]);
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_load_known_encodings);
    RUN_TEST(test_store_known_encodings);
    RUN_TEST(test_round_trip_all_values);
    RUN_TEST(test_store_leaves_neighbors_untouched);
    RUN_TEST(test_load_does_not_modify_input);
    return UNITY_END();
}
