#include "server_broadcast.h"
#include "server_units.h"
#include "unity.h"

void setUp(void) {}
void tearDown(void) {}

typedef struct broadcast_app {
    uint16_t value;
    unsigned reads;
    unsigned writes;
} broadcast_app_t;

static modlet_err_t read_holding_registers(void *ctx, uint16_t start, uint16_t quantity,
                                           uint16_t *registers) {
    broadcast_app_t *app = (broadcast_app_t *)ctx;

    if (start != 4u || quantity != 1u) {
        return MODLET_ERR_ADDRESS;
    }
    app->reads++;
    registers[0] = app->value;
    return MODLET_OK;
}

static modlet_err_t write_single_register(void *ctx, uint16_t address, uint16_t value) {
    broadcast_app_t *app = (broadcast_app_t *)ctx;

    if (address != 4u) {
        return MODLET_ERR_ADDRESS;
    }
    app->writes++;
    app->value = value;
    return MODLET_OK;
}

static void test_supported_broadcast_writes(void) {
    const uint8_t function_codes[] = {MODLET_FC_WRITE_SINGLE_COIL, MODLET_FC_WRITE_SINGLE_REGISTER,
                                      MODLET_FC_WRITE_MULTIPLE_COILS,
                                      MODLET_FC_WRITE_MULTIPLE_REGISTERS,
                                      MODLET_FC_MASK_WRITE_REGISTER};
    size_t i;

    for (i = 0; i < sizeof(function_codes); i++) {
        const modlet_pdu_t pdu = {&function_codes[i], 1u};
        TEST_ASSERT_TRUE(modlet_example_is_broadcast_write(&pdu));
    }
}

static void test_tcp_unit_filtering(void) {
    TEST_ASSERT_TRUE(modlet_example_should_process_tcp_unit(1u, 1u));
    TEST_ASSERT_FALSE(modlet_example_should_process_tcp_unit(0u, 1u));
    TEST_ASSERT_FALSE(modlet_example_should_process_tcp_unit(2u, 1u));
    TEST_ASSERT_FALSE(modlet_example_should_process_tcp_unit(247u, 1u));
    TEST_ASSERT_FALSE(modlet_example_should_process_tcp_unit(248u, 1u));
    TEST_ASSERT_FALSE(modlet_example_should_process_tcp_unit(255u, 1u));
}

static void test_serial_unit_filtering(void) {
    TEST_ASSERT_TRUE(modlet_example_should_process_serial_unit(1u, 1u));
    TEST_ASSERT_TRUE(modlet_example_should_process_serial_unit(0u, 1u));
    TEST_ASSERT_FALSE(modlet_example_should_process_serial_unit(2u, 1u));
    TEST_ASSERT_FALSE(modlet_example_should_process_serial_unit(247u, 1u));
    TEST_ASSERT_FALSE(modlet_example_should_process_serial_unit(248u, 1u));
    TEST_ASSERT_FALSE(modlet_example_should_process_serial_unit(255u, 1u));
}

static void test_mask_write_broadcast_is_processed_without_response(void) {
    broadcast_app_t app = {0x1234u, 0u, 0u};
    modlet_server_callbacks_t callbacks = {0};
    modlet_server_t server;
    const uint8_t request[] = {MODLET_FC_MASK_WRITE_REGISTER, 0x00, 0x04, 0xFF, 0x00, 0x00, 0x56};
    const modlet_rtu_adu_t adu = {0u, {request, sizeof(request)}};
    uint8_t response[MODLET_MAX_PDU];
    size_t response_len = sizeof(response);

    callbacks.ctx = &app;
    callbacks.read_holding_registers = read_holding_registers;
    callbacks.write_single_register = write_single_register;
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_server_init(&server, &callbacks));

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_example_process_serial_adu(
                                         &server, &adu, response, sizeof(response), &response_len));
    TEST_ASSERT_EQUAL_INT(1, (int)app.reads);
    TEST_ASSERT_EQUAL_INT(1, (int)app.writes);
    TEST_ASSERT_EQUAL_HEX16(0x1256u, app.value);
    TEST_ASSERT_EQUAL_INT(0, (int)response_len);
}

static void test_non_write_and_invalid_pdus_are_not_broadcast_writes(void) {
    const uint8_t read_fc = MODLET_FC_READ_HOLDING_REGISTERS;
    const uint8_t combined_read_write_fc = MODLET_FC_READ_WRITE_MULTIPLE_REGISTERS;
    const modlet_pdu_t read_pdu = {&read_fc, 1u};
    const modlet_pdu_t combined_read_write_pdu = {&combined_read_write_fc, 1u};
    const modlet_pdu_t empty_pdu = {&read_fc, 0u};
    const modlet_pdu_t missing_data_pdu = {NULL, 1u};

    TEST_ASSERT_FALSE(modlet_example_is_broadcast_write(&read_pdu));
    TEST_ASSERT_FALSE(modlet_example_is_broadcast_write(&combined_read_write_pdu));
    TEST_ASSERT_FALSE(modlet_example_is_broadcast_write(&empty_pdu));
    TEST_ASSERT_FALSE(modlet_example_is_broadcast_write(&missing_data_pdu));
    TEST_ASSERT_FALSE(modlet_example_is_broadcast_write(NULL));
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_supported_broadcast_writes);
    RUN_TEST(test_tcp_unit_filtering);
    RUN_TEST(test_serial_unit_filtering);
    RUN_TEST(test_mask_write_broadcast_is_processed_without_response);
    RUN_TEST(test_non_write_and_invalid_pdus_are_not_broadcast_writes);
    return UNITY_END();
}
