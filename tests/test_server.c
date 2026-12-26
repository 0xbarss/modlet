#include "modlet/modlet.h"
#include "unity.h"

void setUp(void) {}
void tearDown(void) {}

typedef struct app {
    modlet_err_t status;
    uint16_t registers[2];
    uint8_t bits[2];
    uint16_t seen_start;
    uint16_t seen_quantity;
    uint16_t seen_address;
    uint16_t seen_value;
    uint16_t seen_registers[2];
    uint8_t seen_bits[2];
} app_t;

static modlet_err_t read_registers_cb(void *ctx, uint16_t start, uint16_t quantity,
                                      uint16_t *registers) {
    app_t *app = (app_t *)ctx;
    uint16_t i;

    if (app->status != MODLET_OK) {
        return app->status;
    }
    app->seen_start = start;
    app->seen_quantity = quantity;
    for (i = 0; i < quantity; i++) {
        registers[i] = app->registers[i];
    }
    return MODLET_OK;
}

static modlet_err_t read_bits_cb(void *ctx, uint16_t start, uint16_t quantity, uint8_t *bits) {
    app_t *app = (app_t *)ctx;
    size_t bytes = ((size_t)quantity + 7u) / 8u;
    size_t i;

    if (app->status != MODLET_OK) {
        return app->status;
    }
    app->seen_start = start;
    app->seen_quantity = quantity;
    for (i = 0; i < bytes; i++) {
        bits[i] = app->bits[i];
    }
    return MODLET_OK;
}

static modlet_err_t write_single_cb(void *ctx, uint16_t address, uint16_t value) {
    app_t *app = (app_t *)ctx;

    if (app->status != MODLET_OK) {
        return app->status;
    }
    app->seen_address = address;
    app->seen_value = value;
    return MODLET_OK;
}

static modlet_err_t write_coils_cb(void *ctx, uint16_t start, uint16_t quantity,
                                   const uint8_t *values) {
    app_t *app = (app_t *)ctx;
    size_t bytes = ((size_t)quantity + 7u) / 8u;
    size_t i;

    if (app->status != MODLET_OK) {
        return app->status;
    }
    app->seen_start = start;
    app->seen_quantity = quantity;
    /* Cap the copy at sizeof(seen_bits) so GCC cannot warn about a potential
       stringop-overflow when quantity exceeds the buffer size. */
    {
        size_t limit = bytes < sizeof(app->seen_bits) ? bytes : sizeof(app->seen_bits);
        for (i = 0; i < limit; i++) {
            app->seen_bits[i] = values[i];
        }
    }
    return MODLET_OK;
}

static modlet_err_t write_registers_cb(void *ctx, uint16_t start, uint16_t quantity,
                                       const uint16_t *values) {
    app_t *app = (app_t *)ctx;
    uint16_t i;

    if (app->status != MODLET_OK) {
        return app->status;
    }
    app->seen_start = start;
    app->seen_quantity = quantity;
    for (i = 0; i < quantity; i++) {
        app->seen_registers[i] = values[i];
    }
    return MODLET_OK;
}

typedef struct file_record_app {
    uint16_t read_files[MODLET_MAX_FC14_SUBREQUESTS];
    uint16_t read_records[MODLET_MAX_FC14_SUBREQUESTS];
    uint16_t read_lengths[MODLET_MAX_FC14_SUBREQUESTS];
    uint16_t write_files[MODLET_MAX_FC15_SUBREQUESTS];
    uint16_t write_records[MODLET_MAX_FC15_SUBREQUESTS];
    uint16_t write_lengths[MODLET_MAX_FC15_SUBREQUESTS];
    uint16_t written[MODLET_MAX_FC15_SUBREQUESTS][MODLET_MAX_FC15_RECORDS];
    uint16_t written_count[MODLET_MAX_FC15_SUBREQUESTS];
    int read_count;
    int write_count;
    int fail_write_call;
    modlet_err_t read_status;
    modlet_err_t write_status;
} file_record_app_t;

static modlet_err_t read_file_record_cb(void *ctx, uint16_t file_number, uint16_t record_number,
                                        uint16_t record_length, uint16_t *registers) {
    file_record_app_t *app = (file_record_app_t *)ctx;
    int call = app->read_count++;
    uint16_t i;

    app->read_files[call] = file_number;
    app->read_records[call] = record_number;
    app->read_lengths[call] = record_length;
    if (app->read_status != MODLET_OK) {
        return app->read_status;
    }
    for (i = 0u; i < record_length; i++) {
        registers[i] = (uint16_t)(file_number + record_number + i);
    }
    return MODLET_OK;
}

static modlet_err_t write_file_record_cb(void *ctx, uint16_t file_number, uint16_t record_number,
                                         uint16_t record_length, const uint16_t *registers) {
    file_record_app_t *app = (file_record_app_t *)ctx;
    int call = app->write_count++;
    uint16_t i;

    app->write_files[call] = file_number;
    app->write_records[call] = record_number;
    app->write_lengths[call] = record_length;
    app->written_count[call] = record_length;
    for (i = 0u; i < record_length; i++) {
        app->written[call][i] = registers[i];
    }
    if (app->fail_write_call != 0 && call + 1 == app->fail_write_call) {
        return app->write_status;
    }
    return MODLET_OK;
}

static modlet_err_t fill_bits_cb(void *ctx, uint16_t start, uint16_t quantity, uint8_t *bits) {
    size_t i;

    (void)ctx;
    (void)start;
    (void)quantity;
    for (i = 0; i < MODLET_MAX_READ_COILS / 8u; i++) {
        bits[i] = (uint8_t)i;
    }
    return MODLET_OK;
}

typedef struct rw_app {
    uint16_t registers[2];
    uint16_t written[2];
    int write_count;
    int read_count;
    int write_before_read;
    modlet_err_t read_status;
    modlet_err_t write_status;
} rw_app_t;
static modlet_err_t rw_read_registers_cb(void *ctx, uint16_t start, uint16_t quantity,
                                         uint16_t *registers) {
    rw_app_t *app = (rw_app_t *)ctx;
    uint16_t i;

    (void)start;
    if (app->read_status != MODLET_OK) {
        return app->read_status;
    }
    app->read_count++;
    if (app->write_count > 0) {
        app->write_before_read = 1;
    }
    for (i = 0; i < quantity; i++) {
        registers[i] = app->registers[i];
    }
    return MODLET_OK;
}

static modlet_err_t rw_write_registers_cb(void *ctx, uint16_t start, uint16_t quantity,
                                          const uint16_t *values) {
    rw_app_t *app = (rw_app_t *)ctx;
    uint16_t i;

    (void)start;
    if (app->write_status != MODLET_OK) {
        return app->write_status;
    }
    app->write_count++;
    for (i = 0; i < quantity; i++) {
        app->registers[i] = values[i];
        app->written[i] = values[i];
    }
    return MODLET_OK;
}

typedef struct mask_app {
    uint16_t value;
    uint16_t seen_address;
    uint16_t written_value;
    modlet_err_t read_status;
    modlet_err_t write_status;
    int read_count;
    int write_count;
    int write_after_read;
} mask_app_t;

static modlet_err_t mask_read_registers_cb(void *ctx, uint16_t start, uint16_t quantity,
                                           uint16_t *registers) {
    mask_app_t *app = (mask_app_t *)ctx;

    app->read_count++;
    app->seen_address = start;
    if (app->read_status != MODLET_OK) {
        return app->read_status;
    }
    if (quantity != 1u) {
        return MODLET_ERR_QUANTITY;
    }
    registers[0] = app->value;
    return MODLET_OK;
}

static modlet_err_t mask_write_register_cb(void *ctx, uint16_t address, uint16_t value) {
    mask_app_t *app = (mask_app_t *)ctx;

    app->write_count++;
    app->write_after_read = app->read_count == 1;
    app->seen_address = address;
    app->written_value = value;
    if (app->write_status != MODLET_OK) {
        return app->write_status;
    }
    app->value = value;
    return MODLET_OK;
}

static void expect_response(modlet_server_t *server, const uint8_t *pdu, size_t pdu_len,
                            const uint8_t *expected, size_t expected_len) {
    modlet_pdu_t request;
    uint8_t output[MODLET_MAX_PDU];
    size_t len = 0;

    request.data = pdu;
    request.len = pdu_len;
    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_server_process(server, &request, output, sizeof(output), &len));
    TEST_ASSERT_EQUAL_INT((int)expected_len, (int)len);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, output, expected_len);
}

static void test_read_dispatch(void) {
    app_t app = {0};
    modlet_server_callbacks_t callbacks = {0};
    modlet_server_t server;
    const uint8_t read_holding[] = {0x03, 0x00, 0x00, 0x00, 0x02};
    const uint8_t read_input[] = {0x04, 0x00, 0x00, 0x00, 0x02};
    const uint8_t read_coils[] = {0x01, 0x00, 0x00, 0x00, 0x0A};
    const uint8_t read_discrete[] = {0x02, 0x00, 0x00, 0x00, 0x0A};
    const uint8_t holding_response[] = {0x03, 0x04, 0x12, 0x34, 0xAB, 0xCD};
    const uint8_t input_response[] = {0x04, 0x04, 0x12, 0x34, 0xAB, 0xCD};
    const uint8_t bits_response[] = {0x01, 0x02, 0x05, 0x03};
    const uint8_t discrete_response[] = {0x02, 0x02, 0x05, 0x03};

    app.registers[0] = 0x1234;
    app.registers[1] = 0xABCD;
    app.bits[0] = 0x05;
    app.bits[1] = 0x03;
    callbacks.ctx = &app;
    callbacks.read_coils = read_bits_cb;
    callbacks.read_discrete_inputs = read_bits_cb;
    callbacks.read_holding_registers = read_registers_cb;
    callbacks.read_input_registers = read_registers_cb;

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_server_init(&server, &callbacks));
    expect_response(&server, read_holding, sizeof(read_holding), holding_response,
                    sizeof(holding_response));
    TEST_ASSERT_EQUAL_HEX16(0x0000, app.seen_start);
    TEST_ASSERT_EQUAL_HEX16(2, app.seen_quantity);
    expect_response(&server, read_input, sizeof(read_input), input_response,
                    sizeof(input_response));
    expect_response(&server, read_coils, sizeof(read_coils), bits_response, sizeof(bits_response));
    expect_response(&server, read_discrete, sizeof(read_discrete), discrete_response,
                    sizeof(discrete_response));
}

static void test_write_single_dispatch(void) {
    app_t app = {0};
    modlet_server_callbacks_t callbacks = {0};
    modlet_server_t server;
    const uint8_t coil[] = {0x05, 0x00, 0x10, 0xFF, 0x00};
    const uint8_t coil_response[] = {0x05, 0x00, 0x10, 0xFF, 0x00};
    const uint8_t reg[] = {0x06, 0x00, 0x20, 0x12, 0x34};
    const uint8_t reg_response[] = {0x06, 0x00, 0x20, 0x12, 0x34};

    callbacks.ctx = &app;
    callbacks.write_single_coil = write_single_cb;
    callbacks.write_single_register = write_single_cb;

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_server_init(&server, &callbacks));
    expect_response(&server, coil, sizeof(coil), coil_response, sizeof(coil_response));
    TEST_ASSERT_EQUAL_HEX16(0x0010, app.seen_address);
    TEST_ASSERT_EQUAL_HEX16(MODLET_COIL_ON, app.seen_value);
    expect_response(&server, reg, sizeof(reg), reg_response, sizeof(reg_response));
    TEST_ASSERT_EQUAL_HEX16(0x0020, app.seen_address);
    TEST_ASSERT_EQUAL_HEX16(0x1234, app.seen_value);
}

static void test_write_multiple_dispatch(void) {
    app_t app = {0};
    modlet_server_callbacks_t callbacks = {0};
    modlet_server_t server;
    const uint8_t coils[] = {0x0F, 0x00, 0x13, 0x00, 0x0A, 0x02, 0xCD, 0x01};
    const uint8_t coils_response[] = {0x0F, 0x00, 0x13, 0x00, 0x0A};
    const uint8_t registers[] = {0x10, 0x00, 0x00, 0x00, 0x02, 0x04, 0x12, 0x34, 0xAB, 0xCD};
    const uint8_t registers_response[] = {0x10, 0x00, 0x00, 0x00, 0x02};

    callbacks.ctx = &app;
    callbacks.write_multiple_coils = write_coils_cb;
    callbacks.write_multiple_registers = write_registers_cb;

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_server_init(&server, &callbacks));
    expect_response(&server, coils, sizeof(coils), coils_response, sizeof(coils_response));
    TEST_ASSERT_EQUAL_HEX16(0x0013, app.seen_start);
    TEST_ASSERT_EQUAL_HEX16(10, app.seen_quantity);
    TEST_ASSERT_EQUAL_HEX8(0xCD, app.seen_bits[0]);
    TEST_ASSERT_EQUAL_HEX8(0x01, app.seen_bits[1]);
    expect_response(&server, registers, sizeof(registers), registers_response,
                    sizeof(registers_response));
    TEST_ASSERT_EQUAL_HEX16(2, app.seen_quantity);
    TEST_ASSERT_EQUAL_HEX16(0x1234, app.seen_registers[0]);
    TEST_ASSERT_EQUAL_HEX16(0xABCD, app.seen_registers[1]);
}

static void test_missing_callback_is_illegal_function(void) {
    modlet_server_callbacks_t callbacks = {0};
    modlet_server_t server;
    const uint8_t read_holding[] = {0x03, 0x00, 0x00, 0x00, 0x01};
    const uint8_t read_holding_response[] = {0x83, MODLET_EXC_ILLEGAL_FUNCTION};
    const uint8_t unsupported[] = {0x11};
    const uint8_t unsupported_response[] = {0x91, MODLET_EXC_ILLEGAL_FUNCTION};

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_server_init(&server, &callbacks));
    expect_response(&server, read_holding, sizeof(read_holding), read_holding_response,
                    sizeof(read_holding_response));
    expect_response(&server, unsupported, sizeof(unsupported), unsupported_response,
                    sizeof(unsupported_response));
}

static void test_request_errors_map_to_exceptions(void) {
    modlet_server_callbacks_t callbacks = {0};
    modlet_server_t server;
    const uint8_t quantity[] = {0x03, 0x00, 0x00, 0x00, 0x00};
    const uint8_t quantity_response[] = {0x83, MODLET_EXC_ILLEGAL_DATA_VALUE};
    const uint8_t range[] = {0x03, 0xFF, 0xFF, 0x00, 0x02};
    const uint8_t range_response[] = {0x83, MODLET_EXC_ILLEGAL_DATA_ADDRESS};
    const uint8_t coil_value[] = {0x05, 0x00, 0x00, 0x12, 0x34};
    const uint8_t coil_value_response[] = {0x85, MODLET_EXC_ILLEGAL_DATA_VALUE};
    const uint8_t truncated[] = {0x03, 0x00};
    const uint8_t truncated_response[] = {0x83, MODLET_EXC_ILLEGAL_DATA_VALUE};
    const uint8_t trailing[] = {0x03, 0x00, 0x00, 0x00, 0x01, 0x00};
    const uint8_t trailing_response[] = {0x83, MODLET_EXC_ILLEGAL_DATA_VALUE};
    const uint8_t byte_count[] = {0x0F, 0x00, 0x00, 0x00, 0x0A, 0x03, 0x00, 0x00, 0x00};
    const uint8_t byte_count_response[] = {0x8F, MODLET_EXC_ILLEGAL_DATA_VALUE};

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_server_init(&server, &callbacks));
    expect_response(&server, quantity, sizeof(quantity), quantity_response,
                    sizeof(quantity_response));
    expect_response(&server, range, sizeof(range), range_response, sizeof(range_response));
    expect_response(&server, coil_value, sizeof(coil_value), coil_value_response,
                    sizeof(coil_value_response));
    expect_response(&server, truncated, sizeof(truncated), truncated_response,
                    sizeof(truncated_response));
    expect_response(&server, trailing, sizeof(trailing), trailing_response,
                    sizeof(trailing_response));
    expect_response(&server, byte_count, sizeof(byte_count), byte_count_response,
                    sizeof(byte_count_response));
}

static void test_callback_errors_map_to_exceptions(void) {
    app_t app = {0};
    modlet_server_callbacks_t callbacks = {0};
    modlet_server_t server;
    const uint8_t request[] = {0x03, 0x00, 0x00, 0x00, 0x01};
    const uint8_t address_response[] = {0x83, MODLET_EXC_ILLEGAL_DATA_ADDRESS};
    const uint8_t value_response[] = {0x83, MODLET_EXC_ILLEGAL_DATA_VALUE};
    const uint8_t failure_response[] = {0x83, MODLET_EXC_SERVER_DEVICE_FAILURE};

    callbacks.ctx = &app;
    callbacks.read_holding_registers = read_registers_cb;
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_server_init(&server, &callbacks));

    app.status = MODLET_ERR_ADDRESS;
    expect_response(&server, request, sizeof(request), address_response, sizeof(address_response));
    app.status = MODLET_ERR_VALUE;
    expect_response(&server, request, sizeof(request), value_response, sizeof(value_response));
    app.status = MODLET_ERR_TRANSPORT;
    expect_response(&server, request, sizeof(request), failure_response, sizeof(failure_response));
}

static void test_instance_isolation(void) {
    app_t first = {0};
    app_t second = {0};
    modlet_server_callbacks_t callbacks = {0};
    modlet_server_t first_server;
    modlet_server_t second_server;
    const uint8_t first_request[] = {0x03, 0x00, 0x00, 0x00, 0x02};
    const uint8_t second_request[] = {0x03, 0x01, 0x00, 0x00, 0x02};
    const uint8_t first_response[] = {0x03, 0x04, 0x11, 0x11, 0x22, 0x22};
    const uint8_t second_response[] = {0x03, 0x04, 0x33, 0x33, 0x44, 0x44};

    first.registers[0] = 0x1111;
    first.registers[1] = 0x2222;
    second.registers[0] = 0x3333;
    second.registers[1] = 0x4444;
    callbacks.read_holding_registers = read_registers_cb;
    callbacks.ctx = &first;
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_server_init(&first_server, &callbacks));
    callbacks.ctx = &second;
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_server_init(&second_server, &callbacks));

    expect_response(&first_server, first_request, sizeof(first_request), first_response,
                    sizeof(first_response));
    expect_response(&second_server, second_request, sizeof(second_request), second_response,
                    sizeof(second_response));
    TEST_ASSERT_EQUAL_HEX16(0x0000, first.seen_start);
    TEST_ASSERT_EQUAL_HEX16(0x0100, second.seen_start);
}

static void test_max_read_coils_response(void) {
    modlet_server_callbacks_t callbacks = {0};
    modlet_server_t server;
    modlet_pdu_t request;
    const uint8_t pdu[] = {0x01, 0x00, 0x00, 0x07, 0xD0};
    uint8_t output[MODLET_MAX_PDU];
    size_t len = 0;

    callbacks.read_coils = fill_bits_cb;
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_server_init(&server, &callbacks));
    request.data = pdu;
    request.len = sizeof(pdu);
    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_server_process(&server, &request, output, sizeof(output), &len));
    TEST_ASSERT_EQUAL_INT(252, (int)len);
    TEST_ASSERT_EQUAL_HEX8(0xFA, output[1]);
    TEST_ASSERT_EQUAL_HEX8(0x00, output[2]);
    TEST_ASSERT_EQUAL_HEX8(0xF9, output[251]);
}

static void test_read_response_buffer_capacity(void) {
    app_t app = {0};
    modlet_server_callbacks_t callbacks = {0};
    modlet_server_t server;
    modlet_pdu_t request;
    const uint8_t read_one_coil[] = {0x01, 0x00, 0x00, 0x00, 0x01};
    const uint8_t read_nine_coils[] = {0x01, 0x00, 0x00, 0x00, 0x09};
    const uint8_t read_one_register[] = {0x03, 0x00, 0x00, 0x00, 0x01};
    const uint8_t read_two_registers[] = {0x03, 0x00, 0x00, 0x00, 0x02};
    uint8_t output[6] = {0};
    size_t len = 0;

    app.bits[0] = 0x01u;
    app.registers[0] = 0x1234u;
    app.registers[1] = 0x5678u;
    callbacks.ctx = &app;
    callbacks.read_coils = read_bits_cb;
    callbacks.read_holding_registers = read_registers_cb;
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_server_init(&server, &callbacks));

    request.data = read_one_coil;
    request.len = sizeof(read_one_coil);
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_server_process(&server, &request, output, 3u, &len));
    TEST_ASSERT_EQUAL_UINT(3u, len);

    request.data = read_one_register;
    request.len = sizeof(read_one_register);
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_server_process(&server, &request, output, 4u, &len));
    TEST_ASSERT_EQUAL_UINT(4u, len);

    app.seen_start = 0xFFFFu;
    app.seen_quantity = 0xFFFFu;
    request.data = read_nine_coils;
    request.len = sizeof(read_nine_coils);
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_BUFFER_TOO_SMALL,
                          modlet_server_process(&server, &request, output, 3u, &len));
    TEST_ASSERT_EQUAL_HEX16(0xFFFFu, app.seen_start);
    TEST_ASSERT_EQUAL_HEX16(0xFFFFu, app.seen_quantity);

    request.data = read_two_registers;
    request.len = sizeof(read_two_registers);
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_BUFFER_TOO_SMALL,
                          modlet_server_process(&server, &request, output, 5u, &len));
    TEST_ASSERT_EQUAL_HEX16(0xFFFFu, app.seen_start);
    TEST_ASSERT_EQUAL_HEX16(0xFFFFu, app.seen_quantity);

    request.data = read_nine_coils;
    request.len = sizeof(read_nine_coils);
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_server_process(&server, &request, output, 4u, &len));
    TEST_ASSERT_EQUAL_UINT(4u, len);

    request.data = read_two_registers;
    request.len = sizeof(read_two_registers);
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_server_process(&server, &request, output, 6u, &len));
    TEST_ASSERT_EQUAL_UINT(6u, len);
}

static void test_write_small_buffer_skips_callback(void) {
    app_t app = {0};
    modlet_server_callbacks_t callbacks = {0};
    modlet_server_t server;
    modlet_pdu_t request;
    uint8_t output[4] = {0};
    size_t len = 0;
    const uint8_t write_coil[] = {0x05, 0x00, 0x01, 0xFF, 0x00};
    const uint8_t write_reg[] = {0x06, 0x00, 0x02, 0x12, 0x34};
    const uint8_t write_coils[] = {0x0F, 0x00, 0x03, 0x00, 0x02, 0x01, 0x03};
    const uint8_t write_regs[] = {0x10, 0x00, 0x04, 0x00, 0x01, 0x02, 0xAA, 0xBB};

    callbacks.ctx = &app;
    callbacks.write_single_coil = write_single_cb;
    callbacks.write_single_register = write_single_cb;
    callbacks.write_multiple_coils = write_coils_cb;
    callbacks.write_multiple_registers = write_registers_cb;
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_server_init(&server, &callbacks));

    app.seen_address = 0xFFFFu;
    app.seen_value = 0xFFFFu;
    app.seen_start = 0xFFFFu;
    app.seen_quantity = 0xFFFFu;

    request.data = write_coil;
    request.len = sizeof(write_coil);
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_BUFFER_TOO_SMALL,
                          modlet_server_process(&server, &request, output, sizeof(output), &len));
    TEST_ASSERT_EQUAL_HEX16(0xFFFFu, app.seen_address);
    TEST_ASSERT_EQUAL_HEX16(0xFFFFu, app.seen_value);

    request.data = write_reg;
    request.len = sizeof(write_reg);
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_BUFFER_TOO_SMALL,
                          modlet_server_process(&server, &request, output, sizeof(output), &len));
    TEST_ASSERT_EQUAL_HEX16(0xFFFFu, app.seen_address);
    TEST_ASSERT_EQUAL_HEX16(0xFFFFu, app.seen_value);

    request.data = write_coils;
    request.len = sizeof(write_coils);
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_BUFFER_TOO_SMALL,
                          modlet_server_process(&server, &request, output, sizeof(output), &len));
    TEST_ASSERT_EQUAL_HEX16(0xFFFFu, app.seen_start);
    TEST_ASSERT_EQUAL_HEX16(0xFFFFu, app.seen_quantity);

    request.data = write_regs;
    request.len = sizeof(write_regs);
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_BUFFER_TOO_SMALL,
                          modlet_server_process(&server, &request, output, sizeof(output), &len));
    TEST_ASSERT_EQUAL_HEX16(0xFFFFu, app.seen_start);
    TEST_ASSERT_EQUAL_HEX16(0xFFFFu, app.seen_quantity);
}

static void test_read_write_registers_dispatch(void) {
    rw_app_t app = {0};
    modlet_server_callbacks_t callbacks = {0};
    modlet_server_t server;
    const uint8_t request[] = {0x17, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00,
                               0x00, 0x02, 0x04, 0xAA, 0xAA, 0xBB, 0xBB};
    const uint8_t response[] = {0x17, 0x04, 0xAA, 0xAA, 0xBB, 0xBB};

    callbacks.ctx = &app;
    callbacks.read_holding_registers = rw_read_registers_cb;
    callbacks.write_multiple_registers = rw_write_registers_cb;

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_server_init(&server, &callbacks));
    expect_response(&server, request, sizeof(request), response, sizeof(response));
    TEST_ASSERT_EQUAL_INT(1, app.write_count);
    TEST_ASSERT_EQUAL_INT(1, app.read_count);
    TEST_ASSERT_EQUAL_INT(1, app.write_before_read);
    TEST_ASSERT_EQUAL_HEX16(0xAAAA, app.written[0]);
    TEST_ASSERT_EQUAL_HEX16(0xBBBB, app.written[1]);
}

static void test_read_write_registers_missing_callback(void) {
    modlet_server_callbacks_t callbacks = {0};
    modlet_server_t server;
    const uint8_t request[] = {0x17, 0x00, 0x00, 0x00, 0x01, 0x00,
                               0x00, 0x00, 0x01, 0x02, 0x12, 0x34};
    const uint8_t response[] = {0x97, MODLET_EXC_ILLEGAL_FUNCTION};

    callbacks.read_holding_registers = rw_read_registers_cb;
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_server_init(&server, &callbacks));
    expect_response(&server, request, sizeof(request), response, sizeof(response));

    callbacks.read_holding_registers = NULL;
    callbacks.write_multiple_registers = rw_write_registers_cb;
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_server_init(&server, &callbacks));
    expect_response(&server, request, sizeof(request), response, sizeof(response));
}

static void test_read_write_registers_small_buffer_skips_callbacks(void) {
    rw_app_t app = {0};
    modlet_server_callbacks_t callbacks = {0};
    modlet_server_t server;
    modlet_pdu_t request;
    const uint8_t pdu[] = {0x17, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00,
                           0x00, 0x02, 0x04, 0xAA, 0xAA, 0xBB, 0xBB};
    uint8_t output[5] = {0};
    size_t len = 0;

    app.registers[0] = 0x1111u;
    app.registers[1] = 0x2222u;
    callbacks.ctx = &app;
    callbacks.read_holding_registers = rw_read_registers_cb;
    callbacks.write_multiple_registers = rw_write_registers_cb;

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_server_init(&server, &callbacks));
    request.data = pdu;
    request.len = sizeof(pdu);
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_BUFFER_TOO_SMALL,
                          modlet_server_process(&server, &request, output, sizeof(output), &len));
    TEST_ASSERT_EQUAL_INT(0, app.write_count);
    TEST_ASSERT_EQUAL_INT(0, app.read_count);
    TEST_ASSERT_EQUAL_HEX16(0x1111, app.registers[0]);
    TEST_ASSERT_EQUAL_HEX16(0x2222, app.registers[1]);
}

static void test_read_write_registers_callback_errors(void) {
    rw_app_t app = {0};
    modlet_server_callbacks_t callbacks = {0};
    modlet_server_t server;
    const uint8_t request[] = {0x17, 0x00, 0x00, 0x00, 0x01, 0x00,
                               0x00, 0x00, 0x01, 0x02, 0x12, 0x34};
    const uint8_t address_response[] = {0x97, MODLET_EXC_ILLEGAL_DATA_ADDRESS};
    const uint8_t value_response[] = {0x97, MODLET_EXC_ILLEGAL_DATA_VALUE};

    callbacks.ctx = &app;
    callbacks.read_holding_registers = rw_read_registers_cb;
    callbacks.write_multiple_registers = rw_write_registers_cb;

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_server_init(&server, &callbacks));
    app.write_status = MODLET_ERR_ADDRESS;
    expect_response(&server, request, sizeof(request), address_response, sizeof(address_response));
    TEST_ASSERT_EQUAL_INT(0, app.read_count);

    app.write_status = MODLET_OK;
    app.read_status = MODLET_ERR_VALUE;
    expect_response(&server, request, sizeof(request), value_response, sizeof(value_response));
}

static void test_read_write_registers_request_errors(void) {
    rw_app_t app = {0};
    modlet_server_callbacks_t callbacks = {0};
    modlet_server_t server;
    const uint8_t byte_count[] = {0x17, 0x00, 0x00, 0x00, 0x01, 0x00,
                                  0x00, 0x00, 0x02, 0x02, 0x12, 0x34};
    const uint8_t byte_count_response[] = {0x97, MODLET_EXC_ILLEGAL_DATA_VALUE};
    const uint8_t range[] = {0x17, 0x00, 0x00, 0x00, 0x01, 0xFF, 0xFF,
                             0x00, 0x02, 0x04, 0x12, 0x34, 0x56, 0x78};
    const uint8_t range_response[] = {0x97, MODLET_EXC_ILLEGAL_DATA_ADDRESS};

    callbacks.ctx = &app;
    callbacks.read_holding_registers = rw_read_registers_cb;
    callbacks.write_multiple_registers = rw_write_registers_cb;

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_server_init(&server, &callbacks));
    expect_response(&server, byte_count, sizeof(byte_count), byte_count_response,
                    sizeof(byte_count_response));
    expect_response(&server, range, sizeof(range), range_response, sizeof(range_response));
    TEST_ASSERT_EQUAL_INT(0, app.write_count);
}

#if MODLET_ENABLE_FILE_RECORDS
static void test_read_file_record_dispatch(void) {
    file_record_app_t app = {0};
    modlet_server_callbacks_t callbacks = {0};
    modlet_server_t server;
    const uint8_t request[] = {0x14, 0x0E, 0x06, 0x00, 0x02, 0x00, 0x0A, 0x00,
                               0x02, 0x06, 0x00, 0x03, 0x00, 0x04, 0x00, 0x01};
    const uint8_t response[] = {0x14, 0x0A, 0x05, 0x06, 0x00, 0x0C,
                                0x00, 0x0D, 0x03, 0x06, 0x00, 0x07};

    callbacks.ctx = &app;
    callbacks.read_file_record = read_file_record_cb;
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_server_init(&server, &callbacks));
    expect_response(&server, request, sizeof(request), response, sizeof(response));
    TEST_ASSERT_EQUAL_INT(2, app.read_count);
    TEST_ASSERT_EQUAL_UINT16(2u, app.read_files[0]);
    TEST_ASSERT_EQUAL_UINT16(10u, app.read_records[0]);
    TEST_ASSERT_EQUAL_UINT16(2u, app.read_lengths[0]);
    TEST_ASSERT_EQUAL_UINT16(3u, app.read_files[1]);
    TEST_ASSERT_EQUAL_UINT16(4u, app.read_records[1]);
    TEST_ASSERT_EQUAL_UINT16(1u, app.read_lengths[1]);
}
#endif

#if MODLET_ENABLE_FILE_RECORDS
static void test_read_file_record_rejects_oversized_aggregate(void) {
    file_record_app_t app = {0};
    modlet_server_callbacks_t callbacks = {0};
    modlet_server_t server;
    const uint8_t request[] = {
        0x14, 0x15, 0x06, 0x00, 0x01, 0x00, 0x00, 0x00, 0x7D, 0x06, 0x00, 0x02,
        0x00, 0x00, 0x00, 0x7D, 0x06, 0x00, 0x03, 0x00, 0x00, 0x00, 0x7D,
    };
    const uint8_t response[] = {0x94, MODLET_EXC_ILLEGAL_DATA_VALUE};

    callbacks.ctx = &app;
    callbacks.read_file_record = read_file_record_cb;
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_server_init(&server, &callbacks));
    expect_response(&server, request, sizeof(request), response, sizeof(response));
    TEST_ASSERT_EQUAL_INT(0, app.read_count);
}
#endif

#if MODLET_ENABLE_FILE_RECORDS
static void test_read_file_record_missing_callback_and_small_buffer(void) {
    file_record_app_t app = {0};
    modlet_server_callbacks_t callbacks = {0};
    modlet_server_t server;
    modlet_pdu_t request;
    const uint8_t pdu[] = {0x14, 0x07, 0x06, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01};
    const uint8_t unsupported[] = {0x94, MODLET_EXC_ILLEGAL_FUNCTION};
    uint8_t output[5] = {0};
    size_t len = 0u;

    callbacks.ctx = &app;
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_server_init(&server, &callbacks));
    expect_response(&server, pdu, sizeof(pdu), unsupported, sizeof(unsupported));
    callbacks.read_file_record = read_file_record_cb;
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_server_init(&server, &callbacks));
    request.data = pdu;
    request.len = sizeof(pdu);
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_BUFFER_TOO_SMALL,
                          modlet_server_process(&server, &request, output, sizeof(output), &len));
    TEST_ASSERT_EQUAL_INT(0, app.read_count);
}
#endif

#if MODLET_ENABLE_FILE_RECORDS
static void test_write_file_record_dispatch(void) {
    file_record_app_t app = {0};
    modlet_server_callbacks_t callbacks = {0};
    modlet_server_t server;
    const uint8_t request[] = {0x15, 0x14, 0x06, 0x12, 0x34, 0x00, 0x10, 0x00, 0x02, 0x12, 0x34,
                               0x56, 0x78, 0x06, 0xAB, 0xCD, 0x01, 0x02, 0x00, 0x01, 0xAB, 0xCD};
    const uint8_t response[] = {0x15, 0x14, 0x06, 0x12, 0x34, 0x00, 0x10, 0x00, 0x02, 0x12, 0x34,
                                0x56, 0x78, 0x06, 0xAB, 0xCD, 0x01, 0x02, 0x00, 0x01, 0xAB, 0xCD};

    callbacks.ctx = &app;
    callbacks.write_file_record = write_file_record_cb;
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_server_init(&server, &callbacks));
    expect_response(&server, request, sizeof(request), response, sizeof(response));
    TEST_ASSERT_EQUAL_INT(2, app.write_count);
    TEST_ASSERT_EQUAL_UINT16(0x1234u, app.write_files[0]);
    TEST_ASSERT_EQUAL_UINT16(0x0010u, app.write_records[0]);
    TEST_ASSERT_EQUAL_UINT16(2u, app.write_lengths[0]);
    TEST_ASSERT_EQUAL_UINT16(0x1234u, app.written[0][0]);
    TEST_ASSERT_EQUAL_UINT16(0x5678u, app.written[0][1]);
    TEST_ASSERT_EQUAL_UINT16(0xABCDu, app.written[1][0]);
}
#endif

#if MODLET_ENABLE_FILE_RECORDS
static void test_write_file_record_prevalidation_and_callback_errors(void) {
    file_record_app_t app = {0};
    modlet_server_callbacks_t callbacks = {0};
    modlet_server_t server;
    modlet_pdu_t request;
    const uint8_t pdu[] = {0x15, 0x14, 0x06, 0x12, 0x34, 0x00, 0x10, 0x00, 0x02, 0x12, 0x34,
                           0x56, 0x78, 0x06, 0xAB, 0xCD, 0x01, 0x02, 0x00, 0x01, 0xAB, 0xCD};
    const uint8_t failure[] = {0x95, MODLET_EXC_ILLEGAL_DATA_VALUE};
    uint8_t output[15] = {0};
    size_t len = 0u;

    callbacks.ctx = &app;
    callbacks.write_file_record = write_file_record_cb;
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_server_init(&server, &callbacks));
    request.data = pdu;
    request.len = sizeof(pdu);
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_BUFFER_TOO_SMALL,
                          modlet_server_process(&server, &request, output, sizeof(output), &len));
    TEST_ASSERT_EQUAL_INT(0, app.write_count);

    app.fail_write_call = 2;
    app.write_status = MODLET_ERR_VALUE;
    expect_response(&server, pdu, sizeof(pdu), failure, sizeof(failure));
    TEST_ASSERT_EQUAL_INT(2, app.write_count);
}
#endif

static void test_mask_write_register_dispatch(void) {
    mask_app_t app = {0};
    modlet_server_callbacks_t callbacks = {0};
    modlet_server_t server;
    const uint8_t request[] = {0x16, 0x00, 0x04, 0xF0, 0xF0, 0x0F, 0xF0};
    const uint8_t response[] = {0x16, 0x00, 0x04, 0xF0, 0xF0, 0x0F, 0xF0};

    app.value = 0x1234u;
    callbacks.ctx = &app;
    callbacks.read_holding_registers = mask_read_registers_cb;
    callbacks.write_single_register = mask_write_register_cb;

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_server_init(&server, &callbacks));
    expect_response(&server, request, sizeof(request), response, sizeof(response));
    TEST_ASSERT_EQUAL_INT(1, app.read_count);
    TEST_ASSERT_EQUAL_INT(1, app.write_count);
    TEST_ASSERT_EQUAL_INT(1, app.write_after_read);
    TEST_ASSERT_EQUAL_HEX16(0x0004u, app.seen_address);
    TEST_ASSERT_EQUAL_HEX16(0x1F30u, app.written_value);
    TEST_ASSERT_EQUAL_HEX16(0x1F30u, app.value);
}

static void test_mask_write_register_requires_both_callbacks(void) {
    mask_app_t app = {0};
    modlet_server_callbacks_t callbacks = {0};
    modlet_server_t server;
    const uint8_t request[] = {0x16, 0x00, 0x04, 0xFF, 0x00, 0x00, 0x56};
    const uint8_t response[] = {0x96, MODLET_EXC_ILLEGAL_FUNCTION};

    callbacks.ctx = &app;
    callbacks.read_holding_registers = mask_read_registers_cb;
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_server_init(&server, &callbacks));
    expect_response(&server, request, sizeof(request), response, sizeof(response));
    TEST_ASSERT_EQUAL_INT(0, app.read_count);

    callbacks.read_holding_registers = NULL;
    callbacks.write_single_register = mask_write_register_cb;
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_server_init(&server, &callbacks));
    expect_response(&server, request, sizeof(request), response, sizeof(response));
    TEST_ASSERT_EQUAL_INT(0, app.read_count);
    TEST_ASSERT_EQUAL_INT(0, app.write_count);
}

static void test_mask_write_register_small_buffer_skips_callbacks(void) {
    mask_app_t app = {0};
    modlet_server_callbacks_t callbacks = {0};
    modlet_server_t server;
    modlet_pdu_t request;
    const uint8_t pdu[] = {0x16, 0x00, 0x04, 0xFF, 0x00, 0x00, 0x56};
    uint8_t output[6] = {0};
    size_t len = 0;

    app.value = 0x1234u;
    callbacks.ctx = &app;
    callbacks.read_holding_registers = mask_read_registers_cb;
    callbacks.write_single_register = mask_write_register_cb;
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_server_init(&server, &callbacks));
    request.data = pdu;
    request.len = sizeof(pdu);

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_BUFFER_TOO_SMALL,
                          modlet_server_process(&server, &request, output, sizeof(output), &len));
    TEST_ASSERT_EQUAL_INT(0, app.read_count);
    TEST_ASSERT_EQUAL_INT(0, app.write_count);
    TEST_ASSERT_EQUAL_HEX16(0x1234u, app.value);
}

static void test_mask_write_register_callback_errors(void) {
    mask_app_t app = {0};
    modlet_server_callbacks_t callbacks = {0};
    modlet_server_t server;
    const uint8_t request[] = {0x16, 0x00, 0x04, 0xFF, 0x00, 0x00, 0x56};
    const uint8_t address_response[] = {0x96, MODLET_EXC_ILLEGAL_DATA_ADDRESS};
    const uint8_t value_response[] = {0x96, MODLET_EXC_ILLEGAL_DATA_VALUE};

    app.value = 0x1234u;
    callbacks.ctx = &app;
    callbacks.read_holding_registers = mask_read_registers_cb;
    callbacks.write_single_register = mask_write_register_cb;
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_server_init(&server, &callbacks));

    app.read_status = MODLET_ERR_ADDRESS;
    expect_response(&server, request, sizeof(request), address_response, sizeof(address_response));
    TEST_ASSERT_EQUAL_INT(1, app.read_count);
    TEST_ASSERT_EQUAL_INT(0, app.write_count);

    app.read_status = MODLET_OK;
    app.write_status = MODLET_ERR_VALUE;
    expect_response(&server, request, sizeof(request), value_response, sizeof(value_response));
    TEST_ASSERT_EQUAL_INT(2, app.read_count);
    TEST_ASSERT_EQUAL_INT(1, app.write_count);
    TEST_ASSERT_EQUAL_HEX16(0x1234u, app.value);
}

#if MODLET_ENABLE_DEVICE_ID
static const uint8_t dev_vendor[] = {'m', 'o', 'd', 'l', 'e', 't'};
static const uint8_t dev_product[] = {'m', 'o', 'd', 'l', 'e', 't', '-', 'i', 'o'};
static const uint8_t dev_revision[] = {'0', '.', '2', '.', '0'};
static const uint8_t dev_url[] = {'u', 'r', 'l'};
static const uint8_t dev_name[] = {'n', 'a', 'm', 'e'};
static const uint8_t dev_custom[] = {'c', 'u', 's', 't', 'o', 'm'};
static const modlet_device_id_object_t dev_objects[] = {
    {MODLET_DEVID_VENDOR_NAME, 6u, dev_vendor},
    {MODLET_DEVID_PRODUCT_CODE, 9u, dev_product},
    {MODLET_DEVID_MAJOR_MINOR_REVISION, 5u, dev_revision},
    {MODLET_DEVID_VENDOR_URL, 3u, dev_url},
    {MODLET_DEVID_PRODUCT_NAME, 4u, dev_name},
    {0x80u, 6u, dev_custom},
};
static const modlet_device_id_t dev_id = {dev_objects, 6u, MODLET_DEVID_EXTENDED};

static void process_device_id(modlet_server_t *server, const uint8_t *pdu, size_t pdu_len,
                              uint8_t *output, size_t cap, size_t *len) {
    modlet_pdu_t request;

    request.data = pdu;
    request.len = pdu_len;
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_server_process(server, &request, output, cap, len));
}

static void assert_device_id_response(const uint8_t *pdu, size_t len, uint8_t read_code,
                                      uint8_t count, uint8_t more_follows, uint8_t next_object_id,
                                      const uint8_t *expected_ids) {
    modlet_read_device_id_response_t response;
    modlet_device_id_object_t objects[8];
    uint8_t i;

    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_read_device_id_response_decode(pdu, len, &response, objects, 8u));
    TEST_ASSERT_EQUAL_HEX8(MODLET_FC_READ_DEVICE_IDENTIFICATION, response.function);
    TEST_ASSERT_EQUAL_HEX8(MODLET_MEI_READ_DEVICE_IDENTIFICATION, response.mei);
    TEST_ASSERT_EQUAL_HEX8(read_code, response.read_code);
    TEST_ASSERT_EQUAL_HEX8(MODLET_DEVID_INDIVIDUAL_ACCESS | MODLET_DEVID_EXTENDED,
                           response.conformity);
    TEST_ASSERT_EQUAL_HEX8(more_follows, response.more_follows);
    TEST_ASSERT_EQUAL_HEX8(next_object_id, response.next_object_id);
    TEST_ASSERT_EQUAL_HEX8(count, response.count);
    for (i = 0; i < count; i++) {
        TEST_ASSERT_EQUAL_HEX8(expected_ids[i], objects[i].id);
        TEST_ASSERT_EQUAL_HEX8(dev_objects[objects[i].id == 0x80u ? 5u : objects[i].id].length,
                               objects[i].length);
        TEST_ASSERT_EQUAL_HEX8_ARRAY(dev_objects[objects[i].id == 0x80u ? 5u : objects[i].id].value,
                                     objects[i].value, objects[i].length);
    }
}

static void test_read_device_id_basic(void) {
    modlet_server_callbacks_t callbacks = {0};
    modlet_server_t server;
    const uint8_t request[] = {0x2B, 0x0E, 0x01, 0x00};
    const uint8_t expected_ids[] = {0u, 1u, 2u};
    uint8_t output[MODLET_MAX_PDU];
    size_t len = 0;

    callbacks.device_id = &dev_id;
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_server_init(&server, &callbacks));
    process_device_id(&server, request, sizeof(request), output, sizeof(output), &len);
    assert_device_id_response(output, len, MODLET_DEVID_BASIC, 3u, 0u, 0u, expected_ids);
}

static void test_read_device_id_regular_and_extended(void) {
    modlet_server_callbacks_t callbacks = {0};
    modlet_server_t server;
    const uint8_t regular[] = {0x2B, 0x0E, 0x02, 0x00};
    const uint8_t extended[] = {0x2B, 0x0E, 0x03, 0x00};
    const uint8_t extended_start[] = {0x2B, 0x0E, 0x03, 0x03};
    const uint8_t regular_ids[] = {0u, 1u, 2u, 3u, 4u};
    const uint8_t extended_ids[] = {0u, 1u, 2u, 3u, 4u, 0x80u};
    const uint8_t extended_start_ids[] = {3u, 4u, 0x80u};
    uint8_t output[MODLET_MAX_PDU];
    size_t len = 0;

    callbacks.device_id = &dev_id;
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_server_init(&server, &callbacks));

    process_device_id(&server, regular, sizeof(regular), output, sizeof(output), &len);
    assert_device_id_response(output, len, MODLET_DEVID_REGULAR, 5u, 0u, 0u, regular_ids);

    process_device_id(&server, extended, sizeof(extended), output, sizeof(output), &len);
    assert_device_id_response(output, len, MODLET_DEVID_EXTENDED, 6u, 0u, 0u, extended_ids);

    process_device_id(&server, extended_start, sizeof(extended_start), output, sizeof(output),
                      &len);
    assert_device_id_response(output, len, MODLET_DEVID_EXTENDED, 3u, 0u, 0u, extended_start_ids);
}

static void test_read_device_id_specific(void) {
    modlet_server_callbacks_t callbacks = {0};
    modlet_server_t server;
    const uint8_t request[] = {0x2B, 0x0E, 0x04, 0x04};
    const uint8_t expected_ids[] = {4u};
    uint8_t output[MODLET_MAX_PDU];
    size_t len = 0;

    callbacks.device_id = &dev_id;
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_server_init(&server, &callbacks));
    process_device_id(&server, request, sizeof(request), output, sizeof(output), &len);
    assert_device_id_response(output, len, MODLET_DEVID_SPECIFIC, 1u, 0u, 0u, expected_ids);
}

static void test_read_device_id_continuation(void) {
    modlet_server_callbacks_t callbacks = {0};
    modlet_server_t server;
    const uint8_t first_request[] = {0x2B, 0x0E, 0x01, 0x00};
    const uint8_t second_request[] = {0x2B, 0x0E, 0x01, 0x01};
    const uint8_t first_ids[] = {0u};
    const uint8_t second_ids[] = {1u, 2u};
    uint8_t output[MODLET_MAX_PDU];
    size_t len = 0;

    callbacks.device_id = &dev_id;
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_server_init(&server, &callbacks));

    /* Seven-byte header plus the first six-byte object exactly fills 15. */
    process_device_id(&server, first_request, sizeof(first_request), output, 15u, &len);
    TEST_ASSERT_EQUAL_INT(15, (int)len);
    assert_device_id_response(output, len, MODLET_DEVID_BASIC, 1u, 0xFFu, 1u, first_ids);

    process_device_id(&server, second_request, sizeof(second_request), output, sizeof(output),
                      &len);
    assert_device_id_response(output, len, MODLET_DEVID_BASIC, 2u, 0u, 0u, second_ids);
}

static void test_read_device_id_continues_at_maximum_pdu_size(void) {
    static const uint8_t final_value[] = {'x'};
    uint8_t large_value[MODLET_MAX_DEVICE_ID_OBJECT_LENGTH] = {0};
    const modlet_device_id_object_t objects[] = {
        {MODLET_DEVID_VENDOR_NAME, MODLET_MAX_DEVICE_ID_OBJECT_LENGTH, large_value},
        {MODLET_DEVID_PRODUCT_CODE, 1u, final_value},
    };
    const modlet_device_id_t device_id = {objects, 2u, MODLET_DEVID_EXTENDED};
    modlet_server_callbacks_t callbacks = {0};
    modlet_server_t server;
    modlet_read_device_id_response_t response;
    modlet_device_id_object_t decoded_objects[2];
    const uint8_t request[] = {0x2B, 0x0E, MODLET_DEVID_EXTENDED, MODLET_DEVID_VENDOR_NAME};
    uint8_t output[MODLET_MAX_PDU];
    size_t len = 0;

    callbacks.device_id = &device_id;
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_server_init(&server, &callbacks));
    process_device_id(&server, request, sizeof(request), output, sizeof(output), &len);

    TEST_ASSERT_EQUAL_INT((int)MODLET_MAX_PDU, (int)len);
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_read_device_id_response_decode(output, len, &response,
                                                                           decoded_objects, 2u));
    TEST_ASSERT_EQUAL_HEX8(1u, response.count);
    TEST_ASSERT_EQUAL_HEX8(0xFFu, response.more_follows);
    TEST_ASSERT_EQUAL_HEX8(MODLET_DEVID_PRODUCT_CODE, response.next_object_id);
}

static void test_read_device_id_missing_or_reserved(void) {
    modlet_server_callbacks_t callbacks = {0};
    modlet_server_t server;
    const uint8_t basic_out_of_range[] = {0x2B, 0x0E, 0x01, 0x03};
    const uint8_t reserved[] = {0x2B, 0x0E, 0x04, 0x07};
    const uint8_t address_response[] = {0xAB, MODLET_EXC_ILLEGAL_DATA_ADDRESS};

    callbacks.device_id = &dev_id;
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_server_init(&server, &callbacks));
    expect_response(&server, basic_out_of_range, sizeof(basic_out_of_range), address_response,
                    sizeof(address_response));
    expect_response(&server, reserved, sizeof(reserved), address_response,
                    sizeof(address_response));
}

static void test_read_device_id_missing_stream_restarts_from_zero(void) {
    modlet_server_callbacks_t callbacks = {0};
    modlet_server_t server;
    const uint8_t missing[] = {0x2B, 0x0E, 0x03, 0x81};
    const uint8_t expected_ids[] = {0u, 1u, 2u, 3u, 4u, 0x80u};
    uint8_t output[MODLET_MAX_PDU];
    size_t len = 0;

    callbacks.device_id = &dev_id;
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_server_init(&server, &callbacks));
    process_device_id(&server, missing, sizeof(missing), output, sizeof(output), &len);
    assert_device_id_response(output, len, MODLET_DEVID_EXTENDED, 6u, 0u, 0u, expected_ids);
}

static void test_read_device_id_missing_stream_no_zero_object(void) {
    modlet_server_callbacks_t callbacks = {0};
    modlet_server_t server;
    const uint8_t no_zero[] = {0x2B, 0x0E, 0x03, 0x05};
    const uint8_t address_response[] = {0xAB, MODLET_EXC_ILLEGAL_DATA_ADDRESS};
    const modlet_device_id_object_t no_zero_objects[] = {
        {MODLET_DEVID_PRODUCT_CODE, 9u, dev_product},
        {MODLET_DEVID_PRODUCT_NAME, 4u, dev_name},
    };
    const modlet_device_id_t no_zero_id = {no_zero_objects, 2u, MODLET_DEVID_EXTENDED};

    callbacks.device_id = &no_zero_id;
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_server_init(&server, &callbacks));
    expect_response(&server, no_zero, sizeof(no_zero), address_response, sizeof(address_response));
}

static void test_read_device_id_missing_table(void) {
    modlet_server_callbacks_t callbacks = {0};
    modlet_server_t server;
    const uint8_t request[] = {0x2B, 0x0E, 0x01, 0x00};
    const uint8_t function_response[] = {0xAB, MODLET_EXC_ILLEGAL_FUNCTION};
    const modlet_device_id_t empty = {NULL, 0u, MODLET_DEVID_BASIC};

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_server_init(&server, &callbacks));
    expect_response(&server, request, sizeof(request), function_response,
                    sizeof(function_response));

    callbacks.device_id = &empty;
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_server_init(&server, &callbacks));
    expect_response(&server, request, sizeof(request), function_response,
                    sizeof(function_response));
}

static void test_read_device_id_invalid_table(void) {
    const modlet_device_id_object_t zero_length = {0u, 0u, dev_vendor};
    const modlet_device_id_object_t too_long = {0u, MODLET_MAX_DEVICE_ID_OBJECT_LENGTH + 1u,
                                                dev_vendor};
    const modlet_device_id_object_t null_value = {0u, 1u, NULL};
    const modlet_device_id_object_t unsorted[] = {{1u, 1u, dev_vendor}, {0u, 1u, dev_vendor}};
    const modlet_device_id_object_t duplicate[] = {{0u, 1u, dev_vendor}, {0u, 1u, dev_vendor}};
    const modlet_device_id_object_t reserved = {0x07u, 1u, dev_vendor};
    const modlet_device_id_object_t above_basic = {MODLET_DEVID_VENDOR_URL, 1u, dev_vendor};
    const modlet_device_id_t zero_length_id = {&zero_length, 1u, MODLET_DEVID_BASIC};
    const modlet_device_id_t too_long_id = {&too_long, 1u, MODLET_DEVID_BASIC};
    const modlet_device_id_t null_value_id = {&null_value, 1u, MODLET_DEVID_BASIC};
    const modlet_device_id_t unsorted_id = {unsorted, 2u, MODLET_DEVID_BASIC};
    const modlet_device_id_t duplicate_id = {duplicate, 2u, MODLET_DEVID_BASIC};
    const modlet_device_id_t reserved_id = {&reserved, 1u, MODLET_DEVID_BASIC};
    const modlet_device_id_t above_basic_id = {&above_basic, 1u, MODLET_DEVID_BASIC};
    const modlet_device_id_t bad_conformity = {dev_objects, 6u, 0u};
    const modlet_device_id_t flagged_conformity = {
        dev_objects, 6u, MODLET_DEVID_INDIVIDUAL_ACCESS | MODLET_DEVID_BASIC};
    modlet_server_callbacks_t callbacks = {0};
    modlet_server_t server;
    const uint8_t request[] = {0x2B, 0x0E, 0x01, 0x00};
    const uint8_t failure_response[] = {0xAB, MODLET_EXC_SERVER_DEVICE_FAILURE};

    callbacks.device_id = &zero_length_id;
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_server_init(&server, &callbacks));
    expect_response(&server, request, sizeof(request), failure_response, sizeof(failure_response));

    callbacks.device_id = &too_long_id;
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_server_init(&server, &callbacks));
    expect_response(&server, request, sizeof(request), failure_response, sizeof(failure_response));

    callbacks.device_id = &null_value_id;
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_server_init(&server, &callbacks));
    expect_response(&server, request, sizeof(request), failure_response, sizeof(failure_response));

    callbacks.device_id = &bad_conformity;
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_server_init(&server, &callbacks));
    expect_response(&server, request, sizeof(request), failure_response, sizeof(failure_response));

    callbacks.device_id = &unsorted_id;
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_server_init(&server, &callbacks));
    expect_response(&server, request, sizeof(request), failure_response, sizeof(failure_response));

    callbacks.device_id = &duplicate_id;
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_server_init(&server, &callbacks));
    expect_response(&server, request, sizeof(request), failure_response, sizeof(failure_response));

    callbacks.device_id = &reserved_id;
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_server_init(&server, &callbacks));
    expect_response(&server, request, sizeof(request), failure_response, sizeof(failure_response));

    callbacks.device_id = &flagged_conformity;
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_server_init(&server, &callbacks));
    expect_response(&server, request, sizeof(request), failure_response, sizeof(failure_response));

    callbacks.device_id = &above_basic_id;
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_server_init(&server, &callbacks));
    expect_response(&server, request, sizeof(request), failure_response, sizeof(failure_response));
}

static void test_read_device_id_request_errors(void) {
    modlet_server_callbacks_t callbacks = {0};
    modlet_server_t server;
    const uint8_t wrong_mei[] = {0x2B, 0x0D, 0x01, 0x00};
    const uint8_t bad_read_code[] = {0x2B, 0x0E, 0x00, 0x00};
    const uint8_t truncated[] = {0x2B, 0x0E, 0x01};
    const uint8_t trailing[] = {0x2B, 0x0E, 0x01, 0x00, 0xAA};
    const uint8_t function_response[] = {0xAB, MODLET_EXC_ILLEGAL_FUNCTION};
    const uint8_t value_response[] = {0xAB, MODLET_EXC_ILLEGAL_DATA_VALUE};

    callbacks.device_id = &dev_id;
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_server_init(&server, &callbacks));
    expect_response(&server, wrong_mei, sizeof(wrong_mei), function_response,
                    sizeof(function_response));
    expect_response(&server, bad_read_code, sizeof(bad_read_code), value_response,
                    sizeof(value_response));
    expect_response(&server, truncated, sizeof(truncated), value_response, sizeof(value_response));
    expect_response(&server, trailing, sizeof(trailing), value_response, sizeof(value_response));
}

static void test_read_device_id_small_buffer(void) {
    modlet_server_callbacks_t callbacks = {0};
    modlet_server_t server;
    modlet_pdu_t request;
    const uint8_t pdu[] = {0x2B, 0x0E, 0x01, 0x00};
    uint8_t output[16] = {0};
    size_t len = 0;

    callbacks.device_id = &dev_id;
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_server_init(&server, &callbacks));
    request.data = pdu;
    request.len = sizeof(pdu);

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_BUFFER_TOO_SMALL,
                          modlet_server_process(&server, &request, output, 6u, &len));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_BUFFER_TOO_SMALL,
                          modlet_server_process(&server, &request, output, 14u, &len));
    TEST_ASSERT_EQUAL_HEX8(0, output[0]);
}
#endif

#if MODLET_ENABLE_RTU
static void test_server_process_rtu_adu_normal(void) {
    app_t app = {0};
    modlet_server_callbacks_t callbacks = {0};
    modlet_server_t server;
    modlet_rtu_adu_t adu;
    const uint8_t pdu[] = {0x05, 0x00, 0x10, 0xFF, 0x00};
    uint8_t frame[MODLET_MAX_RTU_ADU];
    size_t frame_len = 0;
    modlet_err_t err;

    callbacks.ctx = &app;
    callbacks.write_single_coil = write_single_cb;
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_server_init(&server, &callbacks));

    adu.unit = 1u;
    adu.pdu.data = pdu;
    adu.pdu.len = sizeof(pdu);

    err = modlet_server_process_rtu_adu(&server, 1u, &adu, frame, sizeof(frame), &frame_len);
    TEST_ASSERT_EQUAL_INT(MODLET_OK, err);
    TEST_ASSERT_GREATER_THAN(0, (int)frame_len);
    TEST_ASSERT_EQUAL_HEX8(1u, frame[0]);    /* unit */
    TEST_ASSERT_EQUAL_HEX8(0x05u, frame[1]); /* function */
    TEST_ASSERT_EQUAL_HEX16(0x0010, app.seen_address);
    TEST_ASSERT_EQUAL_HEX16(MODLET_COIL_ON, app.seen_value);
}

static void test_server_process_rtu_adu_wrong_unit(void) {
    app_t app = {0};
    modlet_server_callbacks_t callbacks = {0};
    modlet_server_t server;
    modlet_rtu_adu_t adu;
    const uint8_t pdu[] = {0x05, 0x00, 0x10, 0xFF, 0x00};
    uint8_t frame[MODLET_MAX_RTU_ADU];
    size_t frame_len = 0;
    modlet_err_t err;

    callbacks.ctx = &app;
    callbacks.write_single_coil = write_single_cb;
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_server_init(&server, &callbacks));

    adu.unit = 2u;
    adu.pdu.data = pdu;
    adu.pdu.len = sizeof(pdu);

    err = modlet_server_process_rtu_adu(&server, 1u, &adu, frame, sizeof(frame), &frame_len);
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_UNIT_ID, err);
    TEST_ASSERT_EQUAL_INT(0, (int)frame_len);
    TEST_ASSERT_EQUAL_HEX16(0u, app.seen_address); /* callback not invoked */
}

static void test_server_process_rtu_adu_broadcast_write(void) {
    app_t app = {0};
    modlet_server_callbacks_t callbacks = {0};
    modlet_server_t server;
    modlet_rtu_adu_t adu;
    const uint8_t pdu[] = {0x05, 0x00, 0x10, 0xFF, 0x00};
    uint8_t frame[MODLET_MAX_RTU_ADU];
    size_t frame_len = 0;
    modlet_err_t err;

    callbacks.ctx = &app;
    callbacks.write_single_coil = write_single_cb;
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_server_init(&server, &callbacks));

    adu.unit = 0u;
    adu.pdu.data = pdu;
    adu.pdu.len = sizeof(pdu);

    err = modlet_server_process_rtu_adu(&server, 1u, &adu, frame, sizeof(frame), &frame_len);
    TEST_ASSERT_EQUAL_INT(MODLET_OK, err);
    TEST_ASSERT_EQUAL_INT(0, (int)frame_len);          /* no reply for broadcast */
    TEST_ASSERT_EQUAL_HEX16(0x0010, app.seen_address); /* callback was invoked */
}

static void test_server_process_rtu_adu_broadcast_read_rejected(void) {
    app_t app = {0};
    modlet_server_callbacks_t callbacks = {0};
    modlet_server_t server;
    modlet_rtu_adu_t adu;
    const uint8_t pdu[] = {0x03, 0x00, 0x00, 0x00, 0x02}; /* FC 03 read holding registers */
    uint8_t frame[MODLET_MAX_RTU_ADU];
    size_t frame_len = 0;
    modlet_err_t err;

    callbacks.ctx = &app;
    callbacks.read_holding_registers = read_registers_cb;
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_server_init(&server, &callbacks));

    adu.unit = 0u;
    adu.pdu.data = pdu;
    adu.pdu.len = sizeof(pdu);

    err = modlet_server_process_rtu_adu(&server, 1u, &adu, frame, sizeof(frame), &frame_len);
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_INVALID_ARGUMENT, err);
    TEST_ASSERT_EQUAL_INT(0, (int)frame_len);
}
#endif

#if MODLET_ENABLE_TCP
static void test_server_process_tcp_adu_normal(void) {
    app_t app = {0};
    modlet_server_callbacks_t callbacks = {0};
    modlet_server_t server;
    modlet_tcp_adu_t adu;
    const uint8_t pdu[] = {0x05, 0x00, 0x10, 0xFF, 0x00};
    uint8_t frame[MODLET_MAX_TCP_ADU];
    size_t frame_len = 0;
    modlet_err_t err;

    callbacks.ctx = &app;
    callbacks.write_single_coil = write_single_cb;
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_server_init(&server, &callbacks));

    adu.transaction_id = 1u;
    adu.unit = 1u;
    adu.pdu.data = pdu;
    adu.pdu.len = sizeof(pdu);

    err = modlet_server_process_tcp_adu(&server, 1u, &adu, frame, sizeof(frame), &frame_len);
    TEST_ASSERT_EQUAL_INT(MODLET_OK, err);
    TEST_ASSERT_GREATER_THAN(0, (int)frame_len);
    TEST_ASSERT_EQUAL_HEX8(0x00u, frame[0]); /* transaction ID hi */
    TEST_ASSERT_EQUAL_HEX8(0x01u, frame[1]); /* transaction ID lo */
    TEST_ASSERT_EQUAL_HEX8(0x00u, frame[2]); /* protocol ID hi */
    TEST_ASSERT_EQUAL_HEX8(0x00u, frame[3]); /* protocol ID lo */
    TEST_ASSERT_EQUAL_HEX8(0x00u, frame[4]); /* length hi */
    TEST_ASSERT_EQUAL_HEX8(0x06u, frame[5]); /* length lo = 1 (unit) + 5 (PDU) */
    TEST_ASSERT_EQUAL_HEX8(1u, frame[6]);    /* unit */
    TEST_ASSERT_EQUAL_HEX8(0x05u, frame[7]); /* function */
    TEST_ASSERT_EQUAL_HEX16(0x0010, app.seen_address);
}

static void test_server_process_tcp_adu_wrong_unit(void) {
    app_t app = {0};
    modlet_server_callbacks_t callbacks = {0};
    modlet_server_t server;
    modlet_tcp_adu_t adu;
    const uint8_t pdu[] = {0x05, 0x00, 0x10, 0xFF, 0x00};
    uint8_t frame[MODLET_MAX_TCP_ADU];
    size_t frame_len = 0;
    modlet_err_t err;

    callbacks.ctx = &app;
    callbacks.write_single_coil = write_single_cb;
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_server_init(&server, &callbacks));

    adu.transaction_id = 1u;
    adu.unit = 2u;
    adu.pdu.data = pdu;
    adu.pdu.len = sizeof(pdu);

    err = modlet_server_process_tcp_adu(&server, 1u, &adu, frame, sizeof(frame), &frame_len);
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_UNIT_ID, err);
    TEST_ASSERT_EQUAL_INT(0, (int)frame_len);
    TEST_ASSERT_EQUAL_HEX16(0u, app.seen_address); /* callback not invoked */
}
#endif

static void test_guards(void) {
    modlet_server_callbacks_t callbacks = {0};
    modlet_server_t server;
    modlet_pdu_t request = {0};
    const uint8_t flagged[] = {0x83, 0x02};
    const uint8_t valid[] = {0x03, 0x00, 0x00, 0x00, 0x01};
    uint8_t output[8] = {0};
    uint8_t oversized[MODLET_MAX_PDU + 1u] = {0};
    size_t len = 0;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER, modlet_server_init(NULL, &callbacks));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER, modlet_server_init(&server, NULL));
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_server_init(&server, &callbacks));

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_server_process(NULL, &request, output, sizeof(output), &len));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_server_process(&server, NULL, output, sizeof(output), &len));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_server_process(&server, &request, NULL, sizeof(output), &len));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_server_process(&server, &request, output, sizeof(output), NULL));

    request.data = NULL;
    request.len = 1;
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_server_process(&server, &request, output, sizeof(output), &len));
    request.data = valid;
    request.len = 0;
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_TRUNCATED,
                          modlet_server_process(&server, &request, output, sizeof(output), &len));
    request.data = flagged;
    request.len = sizeof(flagged);
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_MALFORMED,
                          modlet_server_process(&server, &request, output, sizeof(output), &len));
    request.data = valid;
    request.len = sizeof(valid);
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_BUFFER_TOO_SMALL,
                          modlet_server_process(&server, &request, output, 1, &len));
    request.data = oversized;
    request.len = sizeof(oversized);
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_MALFORMED,
                          modlet_server_process(&server, &request, output, sizeof(output), &len));
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_read_dispatch);
    RUN_TEST(test_write_single_dispatch);
    RUN_TEST(test_write_multiple_dispatch);
    RUN_TEST(test_missing_callback_is_illegal_function);
    RUN_TEST(test_request_errors_map_to_exceptions);
    RUN_TEST(test_callback_errors_map_to_exceptions);
    RUN_TEST(test_instance_isolation);
    RUN_TEST(test_max_read_coils_response);
    RUN_TEST(test_read_response_buffer_capacity);
    RUN_TEST(test_write_small_buffer_skips_callback);
    RUN_TEST(test_read_write_registers_dispatch);
    RUN_TEST(test_read_write_registers_missing_callback);
    RUN_TEST(test_read_write_registers_small_buffer_skips_callbacks);
    RUN_TEST(test_read_write_registers_callback_errors);
    RUN_TEST(test_read_write_registers_request_errors);
#if MODLET_ENABLE_FILE_RECORDS
    RUN_TEST(test_read_file_record_dispatch);
    RUN_TEST(test_read_file_record_rejects_oversized_aggregate);
    RUN_TEST(test_read_file_record_missing_callback_and_small_buffer);
    RUN_TEST(test_write_file_record_dispatch);
    RUN_TEST(test_write_file_record_prevalidation_and_callback_errors);
#endif
    RUN_TEST(test_mask_write_register_dispatch);
    RUN_TEST(test_mask_write_register_requires_both_callbacks);
    RUN_TEST(test_mask_write_register_small_buffer_skips_callbacks);
    RUN_TEST(test_mask_write_register_callback_errors);
#if MODLET_ENABLE_DEVICE_ID
    RUN_TEST(test_read_device_id_basic);
    RUN_TEST(test_read_device_id_regular_and_extended);
    RUN_TEST(test_read_device_id_specific);
    RUN_TEST(test_read_device_id_continuation);
    RUN_TEST(test_read_device_id_continues_at_maximum_pdu_size);
    RUN_TEST(test_read_device_id_missing_or_reserved);
    RUN_TEST(test_read_device_id_missing_stream_restarts_from_zero);
    RUN_TEST(test_read_device_id_missing_stream_no_zero_object);
    RUN_TEST(test_read_device_id_missing_table);
    RUN_TEST(test_read_device_id_invalid_table);
    RUN_TEST(test_read_device_id_request_errors);
    RUN_TEST(test_read_device_id_small_buffer);
#endif
#if MODLET_ENABLE_RTU
    RUN_TEST(test_server_process_rtu_adu_normal);
    RUN_TEST(test_server_process_rtu_adu_wrong_unit);
    RUN_TEST(test_server_process_rtu_adu_broadcast_write);
    RUN_TEST(test_server_process_rtu_adu_broadcast_read_rejected);
#endif
#if MODLET_ENABLE_TCP
    RUN_TEST(test_server_process_tcp_adu_normal);
    RUN_TEST(test_server_process_tcp_adu_wrong_unit);
#endif
    RUN_TEST(test_guards);
    return UNITY_END();
}
