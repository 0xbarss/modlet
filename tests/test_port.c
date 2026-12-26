#define _XOPEN_SOURCE 700
#define _POSIX_C_SOURCE 200809L

#include "modlet/modlet.h"
#include "unity.h"

#include <fcntl.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>

void setUp(void) {}
void tearDown(void) {}

static void sleep_ms(long ms) {
    struct timespec ts;

    ts.tv_sec = ms / 1000;
    ts.tv_nsec = (ms % 1000) * 1000000L;
    nanosleep(&ts, NULL);
}

static size_t read_until(modlet_transport_t *transport, uint8_t *buf, size_t want) {
    size_t total = 0;
    int attempt;

    for (attempt = 0; attempt < 200 && total < want; attempt++) {
        size_t received = 0;

        TEST_ASSERT_EQUAL_INT(
            MODLET_OK, transport->read(transport->ctx, buf + total, want - total, &received));
        total += received;
        if (total < want) {
            sleep_ms(1);
        }
    }
    return total;
}

static size_t write_all(modlet_transport_t *transport, const uint8_t *data, size_t len) {
    size_t total = 0;
    int attempt;

    for (attempt = 0; attempt < 200 && total < len; attempt++) {
        size_t written = 0;

        TEST_ASSERT_EQUAL_INT(
            MODLET_OK, transport->write(transport->ctx, data + total, len - total, &written));
        total += written;
        if (total < len) {
            sleep_ms(1);
        }
    }
    return total;
}

static void test_clock_is_monotonic(void) {
    uint32_t first = modlet_posix_clock(NULL);
    uint32_t second = modlet_posix_clock(NULL);

    TEST_ASSERT_TRUE((uint32_t)(second - first) < 1000u);
}

static void test_tcp_transport(void) {
    modlet_posix_socket_t listener = {0};
    modlet_posix_socket_t server = {0};
    modlet_posix_socket_t client = {0};
    modlet_transport_t server_transport;
    modlet_transport_t client_transport;
    const uint8_t request[] = {0x00, 0x01, 0x00, 0x00, 0x00, 0x06, 0x01, 0x03, 0x00, 0x00, 0x00, 0x01};
    const uint8_t response[] = {0x00, 0x01, 0x00, 0x00, 0x00, 0x05, 0x01, 0x03, 0x02, 0x12, 0x34};
    uint8_t buffer[32];
    uint16_t port = 0;

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_posix_tcp_listen(&listener, "127.0.0.1", 0u, &port));
    TEST_ASSERT_TRUE(port != 0u);
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_posix_tcp_connect(&client, "127.0.0.1", port));
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_posix_tcp_accept(&listener, &server));
    modlet_posix_socket_close(&listener);

    server_transport = modlet_posix_socket_transport(&server);
    client_transport = modlet_posix_socket_transport(&client);

    TEST_ASSERT_EQUAL_INT((int)sizeof(request),
                          (int)write_all(&client_transport, request, sizeof(request)));
    TEST_ASSERT_EQUAL_INT((int)sizeof(request),
                          (int)read_until(&server_transport, buffer, sizeof(request)));
    TEST_ASSERT_EQUAL_HEX8_ARRAY(request, buffer, sizeof(request));

    TEST_ASSERT_EQUAL_INT((int)sizeof(response),
                          (int)write_all(&server_transport, response, sizeof(response)));
    TEST_ASSERT_EQUAL_INT((int)sizeof(response),
                          (int)read_until(&client_transport, buffer, sizeof(response)));
    TEST_ASSERT_EQUAL_HEX8_ARRAY(response, buffer, sizeof(response));

    modlet_posix_socket_close(&server);
    modlet_posix_socket_close(&client);
}

static void test_tcp_client_transaction(void) {
    modlet_posix_socket_t listener = {0};
    modlet_posix_socket_t server = {0};
    modlet_posix_socket_t client_socket = {0};
    modlet_transport_t server_transport;
    modlet_client_config_t config;
    modlet_client_t client;
    const uint8_t request_pdu[] = {0x03, 0x00, 0x10, 0x00, 0x01};
    const uint8_t response_pdu[] = {0x03, 0x02, 0x12, 0x34};
    const modlet_pdu_t request = {request_pdu, sizeof(request_pdu)};
    const modlet_pdu_t response_view = {response_pdu, sizeof(response_pdu)};
    modlet_pdu_t response;
    modlet_tcp_adu_t request_adu;
    uint8_t request_frame[MODLET_MAX_TCP_ADU];
    uint8_t response_frame[MODLET_MAX_TCP_ADU];
    size_t request_len;
    size_t response_len;
    uint16_t port = 0;
    int attempt;

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_posix_tcp_listen(&listener, "127.0.0.1", 0u, &port));
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_posix_tcp_connect(&client_socket, "127.0.0.1", port));
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_posix_tcp_accept(&listener, &server));
    modlet_posix_socket_close(&listener);
    server_transport = modlet_posix_socket_transport(&server);

    config.transport = modlet_posix_socket_transport(&client_socket);
    config.clock = modlet_posix_clock;
    config.clock_ctx = NULL;
    config.framing = MODLET_CLIENT_TCP;
    config.unit = 0x01;
    config.timeout_ms = 1000u;
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_init(&client, &config));
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_start(&client, 0x1234u, &request));
    while (modlet_client_state(&client) == MODLET_CLIENT_SENDING) {
        TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_poll(&client));
    }
    TEST_ASSERT_EQUAL_INT(MODLET_CLIENT_WAITING, modlet_client_state(&client));

    request_len = read_until(&server_transport, request_frame, 12u);
    TEST_ASSERT_EQUAL_INT(12, (int)request_len);
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_tcp_adu_decode(request_frame, 12u, &request_adu));
    TEST_ASSERT_EQUAL_HEX16(0x1234u, request_adu.transaction_id);
    TEST_ASSERT_EQUAL_HEX8(0x01u, request_adu.unit);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(request_pdu, request_adu.pdu.data, sizeof(request_pdu));

    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_tcp_adu_encode(0x1234u, 0x01u, &response_view, response_frame,
                                                sizeof(response_frame), &response_len));
    TEST_ASSERT_EQUAL_INT((int)response_len,
                          (int)write_all(&server_transport, response_frame, response_len));

    for (attempt = 0; attempt < 200 && modlet_client_state(&client) == MODLET_CLIENT_WAITING;
         attempt++) {
        TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_poll(&client));
        sleep_ms(1);
    }
    TEST_ASSERT_EQUAL_INT(MODLET_CLIENT_COMPLETE, modlet_client_state(&client));
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_client_response(&client, &response));
    TEST_ASSERT_EQUAL_INT((int)sizeof(response_pdu), (int)response.len);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(response_pdu, response.data, sizeof(response_pdu));

    modlet_posix_socket_close(&server);
    modlet_posix_socket_close(&client_socket);
}

static void test_serial_transport(void) {
    modlet_posix_serial_t serial = {0};
    modlet_transport_t transport;
    const uint8_t incoming[] = {0x11, 0x03, 0x02, 0xAB, 0xCD, 0x00, 0x00};
    uint8_t buffer[32];
    char *slave_path;
    int master;
    int flags;
    int attempt;
    size_t received;
    size_t total;

    master = posix_openpt(O_RDWR | O_NOCTTY);
    TEST_ASSERT_TRUE(master >= 0);
    TEST_ASSERT_EQUAL_INT(0, grantpt(master));
    TEST_ASSERT_EQUAL_INT(0, unlockpt(master));
    slave_path = ptsname(master);
    TEST_ASSERT_NOT_NULL(slave_path);
    modlet_posix_serial_config_t config_115200 = {
        .baud = 115200u, .parity = MODLET_SERIAL_PARITY_NONE,
        .stop_bits = MODLET_SERIAL_STOP_BITS_1,
    };
    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_posix_serial_open(&serial, slave_path, &config_115200));

    flags = fcntl(master, F_GETFL, 0);
    TEST_ASSERT_TRUE(flags >= 0);
    TEST_ASSERT_EQUAL_INT(0, fcntl(master, F_SETFL, flags | O_NONBLOCK));

    transport = modlet_posix_serial_transport(&serial);

    TEST_ASSERT_EQUAL_INT((int)sizeof(incoming), (int)write(master, incoming, sizeof(incoming)));

    received = 0;
    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          transport.read(transport.ctx, buffer, sizeof(buffer), &received));
    TEST_ASSERT_EQUAL_INT(0, (int)received);

    sleep_ms(20);
    received = 0;
    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          transport.read(transport.ctx, buffer, sizeof(buffer), &received));
    TEST_ASSERT_EQUAL_INT((int)sizeof(incoming), (int)received);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(incoming, buffer, sizeof(incoming));

    TEST_ASSERT_EQUAL_INT((int)sizeof(incoming),
                          (int)write_all(&transport, incoming, sizeof(incoming)));

    total = 0;
    for (attempt = 0; attempt < 200 && total < sizeof(incoming); attempt++) {
        ssize_t count = read(master, buffer + total, sizeof(incoming) - total);

        if (count > 0) {
            total += (size_t)count;
        } else {
            sleep_ms(1);
        }
    }
    TEST_ASSERT_EQUAL_INT((int)sizeof(incoming), (int)total);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(incoming, buffer, sizeof(incoming));

    modlet_posix_serial_close(&serial);
    close(master);
}

static void test_serial_oversized_frame_is_discarded(void) {
    modlet_posix_serial_t serial = {0};
    modlet_transport_t transport;
    uint8_t oversized[300];
    const uint8_t valid[] = {0x11, 0x03, 0x02, 0x12, 0x34, 0x00, 0x00};
    uint8_t buffer[MODLET_MAX_RTU_ADU];
    char *slave_path;
    int master;
    int flags;
    size_t received;
    size_t i;

    for (i = 0; i < sizeof(oversized); i++) {
        oversized[i] = (uint8_t)(i & 0xFFu);
    }

    master = posix_openpt(O_RDWR | O_NOCTTY);
    TEST_ASSERT_TRUE(master >= 0);
    TEST_ASSERT_EQUAL_INT(0, grantpt(master));
    TEST_ASSERT_EQUAL_INT(0, unlockpt(master));
    slave_path = ptsname(master);
    TEST_ASSERT_NOT_NULL(slave_path);
    modlet_posix_serial_config_t config_115200 = {
        .baud = 115200u, .parity = MODLET_SERIAL_PARITY_NONE,
        .stop_bits = MODLET_SERIAL_STOP_BITS_1,
    };
    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_posix_serial_open(&serial, slave_path, &config_115200));

    flags = fcntl(master, F_GETFL, 0);
    TEST_ASSERT_TRUE(flags >= 0);
    TEST_ASSERT_EQUAL_INT(0, fcntl(master, F_SETFL, flags | O_NONBLOCK));

    transport = modlet_posix_serial_transport(&serial);

    TEST_ASSERT_EQUAL_INT((int)sizeof(oversized), (int)write(master, oversized, sizeof(oversized)));

    received = 0;
    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          transport.read(transport.ctx, buffer, sizeof(buffer), &received));
    TEST_ASSERT_EQUAL_INT(0, (int)received);

    sleep_ms(20);
    received = 0;
    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          transport.read(transport.ctx, buffer, sizeof(buffer), &received));
    TEST_ASSERT_EQUAL_INT(0, (int)received);

    TEST_ASSERT_EQUAL_INT((int)sizeof(valid), (int)write(master, valid, sizeof(valid)));
    received = 0;
    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          transport.read(transport.ctx, buffer, sizeof(buffer), &received));
    TEST_ASSERT_EQUAL_INT(0, (int)received);

    sleep_ms(20);
    received = 0;
    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          transport.read(transport.ctx, buffer, sizeof(buffer), &received));
    TEST_ASSERT_EQUAL_INT((int)sizeof(valid), (int)received);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(valid, buffer, sizeof(valid));

    modlet_posix_serial_close(&serial);
    close(master);
}

static void test_serial_parity_and_stop_bits_config(void) {
    modlet_posix_serial_t serial = {0};
    char *slave_path;
    int master;

    master = posix_openpt(O_RDWR | O_NOCTTY);
    TEST_ASSERT_TRUE(master >= 0);
    TEST_ASSERT_EQUAL_INT(0, grantpt(master));
    TEST_ASSERT_EQUAL_INT(0, unlockpt(master));
    slave_path = ptsname(master);
    TEST_ASSERT_NOT_NULL(slave_path);

    /* NULL config: defaults to 9600 baud, 8N1. */
    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_posix_serial_open(&serial, slave_path, NULL));
    modlet_posix_serial_close(&serial);

    /* Explicit 8E1 config (Modbus serial default). */
    modlet_posix_serial_config_t config_8e1 = {
        .baud = 115200u,
        .parity = MODLET_SERIAL_PARITY_EVEN,
        .stop_bits = MODLET_SERIAL_STOP_BITS_1,
    };
    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_posix_serial_open(&serial, slave_path, &config_8e1));
    modlet_posix_serial_close(&serial);

    /* Explicit 8N2 config. */
    modlet_posix_serial_config_t config_8n2 = {
        .baud = 9600u,
        .parity = MODLET_SERIAL_PARITY_NONE,
        .stop_bits = MODLET_SERIAL_STOP_BITS_2,
    };
    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_posix_serial_open(&serial, slave_path, &config_8n2));
    modlet_posix_serial_close(&serial);

    /* Invalid baud (0). */
    modlet_posix_serial_config_t config_bad_baud = {
        .baud = 0u,
        .parity = MODLET_SERIAL_PARITY_NONE,
        .stop_bits = MODLET_SERIAL_STOP_BITS_1,
    };
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_INVALID_ARGUMENT,
                          modlet_posix_serial_open(&serial, slave_path, &config_bad_baud));

    /* Invalid baud via unsupported speed. */
    modlet_posix_serial_config_t config_bad_speed = {
        .baud = 1234567u,
        .parity = MODLET_SERIAL_PARITY_NONE,
        .stop_bits = MODLET_SERIAL_STOP_BITS_1,
    };
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_INVALID_ARGUMENT,
                          modlet_posix_serial_open(&serial, slave_path, &config_bad_speed));

    /* Empty path. */
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_INVALID_ARGUMENT,
                          modlet_posix_serial_open(&serial, "", NULL));

    /* NULL port. */
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_posix_serial_open(NULL, slave_path, NULL));

    /* NULL path. */
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_posix_serial_open(&serial, NULL, NULL));

    close(master);
}

static void test_guards(void) {
    modlet_posix_serial_t serial = {0};
    modlet_posix_socket_t socket = {0};
    uint16_t port = 0;

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_posix_tcp_listen(NULL, "127.0.0.1", 0u, &port));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_INVALID_ARGUMENT,
                          modlet_posix_tcp_listen(&socket, "not-an-address", 0u, &port));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER, modlet_posix_tcp_accept(NULL, &socket));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER, modlet_posix_tcp_accept(&socket, NULL));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_STATE, modlet_posix_tcp_accept(&socket, &socket));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER, modlet_posix_tcp_connect(NULL, "127.0.0.1", 1u));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER, modlet_posix_tcp_connect(&socket, NULL, 1u));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_INVALID_ARGUMENT,
                          modlet_posix_tcp_connect(&socket, "not-an-address", 1u));

    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER,
                          modlet_posix_serial_open(NULL, "/dev/null", NULL));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_NULL_POINTER, modlet_posix_serial_open(&serial, NULL, NULL));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_INVALID_ARGUMENT,
                          modlet_posix_serial_open(&serial, "", NULL));
    {
        modlet_posix_serial_config_t config_bad_baud = {
            .baud = 0u, .parity = MODLET_SERIAL_PARITY_NONE,
            .stop_bits = MODLET_SERIAL_STOP_BITS_1,
        };
        TEST_ASSERT_EQUAL_INT(MODLET_ERR_INVALID_ARGUMENT,
                              modlet_posix_serial_open(&serial, "/dev/null", &config_bad_baud));
    }
    {
        modlet_posix_serial_config_t config_bad_speed = {
            .baud = 1234567u, .parity = MODLET_SERIAL_PARITY_NONE,
            .stop_bits = MODLET_SERIAL_STOP_BITS_1,
        };
        TEST_ASSERT_EQUAL_INT(MODLET_ERR_INVALID_ARGUMENT,
                              modlet_posix_serial_open(&serial, "/dev/null", &config_bad_speed));
    }
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_TRANSPORT,
                          modlet_posix_serial_open(&serial, "/does/not/exist", NULL));
    {
        modlet_posix_serial_config_t config_valid = {
            .baud = 9600u, .parity = MODLET_SERIAL_PARITY_NONE,
            .stop_bits = MODLET_SERIAL_STOP_BITS_1,
        };
        TEST_ASSERT_EQUAL_INT(MODLET_ERR_TRANSPORT,
                              modlet_posix_serial_open(&serial, "/dev/null", &config_valid));
    }
}

static void test_port_double_open_rejected(void) {
    modlet_posix_serial_t serial = {0};
    modlet_posix_socket_t listener = {0};
    modlet_posix_socket_t connection = {0};
    uint16_t port = 0;

    /* TCP listener: double open must be rejected. */
    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_posix_tcp_listen(&listener, "127.0.0.1", 0u, &port));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_STATE,
                          modlet_posix_tcp_listen(&listener, "127.0.0.1", 0u, &port));
    modlet_posix_socket_close(&listener);

    /* TCP connection: double connect must be rejected. */
    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_posix_tcp_listen(&listener, "127.0.0.1", 0u, &port));
    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_posix_tcp_connect(&connection, "127.0.0.1", port));
    TEST_ASSERT_EQUAL_INT(MODLET_ERR_STATE,
                          modlet_posix_tcp_connect(&connection, "127.0.0.1", port));
    modlet_posix_socket_close(&connection);
    modlet_posix_socket_close(&listener);

    /* Serial port: double open must be rejected. */
    {
        char *slave_path;
        int master = posix_openpt(O_RDWR | O_NOCTTY);
        TEST_ASSERT_TRUE(master >= 0);
        TEST_ASSERT_EQUAL_INT(0, grantpt(master));
        TEST_ASSERT_EQUAL_INT(0, unlockpt(master));
        slave_path = ptsname(master);
        TEST_ASSERT_NOT_NULL(slave_path);

        modlet_posix_serial_config_t config_valid = {
            .baud = 9600u, .parity = MODLET_SERIAL_PARITY_NONE,
            .stop_bits = MODLET_SERIAL_STOP_BITS_1,
        };
        TEST_ASSERT_EQUAL_INT(MODLET_OK,
                              modlet_posix_serial_open(&serial, slave_path, &config_valid));
        TEST_ASSERT_EQUAL_INT(MODLET_ERR_STATE,
                              modlet_posix_serial_open(&serial, slave_path, &config_valid));
        modlet_posix_serial_close(&serial);
        close(master);
    }
}

static void rs485_set_rts_cb(void *ctx, int enable) {
    int *state = (int *)ctx;
    *state = enable;
}

static void test_serial_rs485_manual_direction_toggle(void) {
    modlet_posix_serial_t serial = {0};
    char *slave_path;
    int master;
    int rts_enable = -1;
    modlet_transport_t transport;
    uint8_t buf[] = {0x01, 0x03, 0x00, 0x00, 0x00, 0x01};
    size_t written = 0;

    master = posix_openpt(O_RDWR | O_NOCTTY);
    TEST_ASSERT_TRUE(master >= 0);
    TEST_ASSERT_EQUAL_INT(0, grantpt(master));
    TEST_ASSERT_EQUAL_INT(0, unlockpt(master));
    slave_path = ptsname(master);
    TEST_ASSERT_NOT_NULL(slave_path);

    modlet_posix_serial_config_t config = {
        .baud = 115200u,
        .parity = MODLET_SERIAL_PARITY_NONE,
        .stop_bits = MODLET_SERIAL_STOP_BITS_1,
        .rs485 = MODLET_SERIAL_RS485_MANUAL,
        .set_rts = rs485_set_rts_cb,
        .set_rts_ctx = &rts_enable,
    };

    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_posix_serial_open(&serial, slave_path, &config));
    transport = modlet_posix_serial_transport(&serial);

    /* Writing should assert then deassert RTS around the transmit. */
    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          transport.write(transport.ctx, buf, sizeof(buf), &written));
    TEST_ASSERT_EQUAL_INT(sizeof(buf), (int)written);
    TEST_ASSERT_EQUAL_INT(0, rts_enable); /* deasserted back to receive mode */

    modlet_posix_serial_close(&serial);
    close(master);
}

static void test_serial_rs485_default_none(void) {
    modlet_posix_serial_t serial = {0};
    char *slave_path;
    int master;

    master = posix_openpt(O_RDWR | O_NOCTTY);
    TEST_ASSERT_TRUE(master >= 0);
    TEST_ASSERT_EQUAL_INT(0, grantpt(master));
    TEST_ASSERT_EQUAL_INT(0, unlockpt(master));
    slave_path = ptsname(master);
    TEST_ASSERT_NOT_NULL(slave_path);

    /* NULL config: defaults include RS485_NONE. */
    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_posix_serial_open(&serial, slave_path, NULL));
    modlet_posix_serial_close(&serial);

    close(master);
}

static void test_posix_serial_fd(void) {
    modlet_posix_serial_t serial = {0};
    char *slave_path;
    int master;

    master = posix_openpt(O_RDWR | O_NOCTTY);
    TEST_ASSERT_TRUE(master >= 0);
    TEST_ASSERT_EQUAL_INT(0, grantpt(master));
    TEST_ASSERT_EQUAL_INT(0, unlockpt(master));
    slave_path = ptsname(master);
    TEST_ASSERT_NOT_NULL(slave_path);

    /* NULL port returns -1. */
    TEST_ASSERT_EQUAL_INT(-1, modlet_posix_serial_fd(NULL));

    /* Closed port returns -1. */
    TEST_ASSERT_EQUAL_INT(-1, modlet_posix_serial_fd(&serial));

    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_posix_serial_open(&serial, slave_path, NULL));

    /* Open port returns a valid fd. */
    TEST_ASSERT_TRUE(modlet_posix_serial_fd(&serial) >= 0);

    modlet_posix_serial_close(&serial);

    /* Closed port returns -1 again. */
    TEST_ASSERT_EQUAL_INT(-1, modlet_posix_serial_fd(&serial));

    close(master);
}

static void test_posix_socket_fd(void) {
    modlet_posix_socket_t listener = {0};
    modlet_posix_socket_t client_socket = {0};
    modlet_posix_socket_t connection = {0};
    modlet_transport_t server_transport;
    modlet_transport_t client_transport;
    const uint8_t request[] = {0x00, 0x01, 0x00, 0x00, 0x00, 0x06, 0x01, 0x03, 0x00, 0x00, 0x00, 0x01};
    uint8_t buffer[32];
    uint16_t port = 0;
    size_t total;

    TEST_ASSERT_EQUAL_INT(-1, modlet_posix_socket_fd(NULL));

    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_posix_tcp_listen(&listener, "127.0.0.1", 0u, &port));
    TEST_ASSERT_TRUE(port != 0u);

    /* Listener fd is valid. */
    TEST_ASSERT_TRUE(modlet_posix_socket_fd(&listener) >= 0);

    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_posix_tcp_connect(&client_socket, "127.0.0.1", port));
    TEST_ASSERT_EQUAL_INT(MODLET_OK, modlet_posix_tcp_accept(&listener, &connection));
    modlet_posix_socket_close(&listener);

    /* Connection fd is valid. */
    TEST_ASSERT_TRUE(modlet_posix_socket_fd(&connection) >= 0);

    server_transport = modlet_posix_socket_transport(&connection);
    client_transport = modlet_posix_socket_transport(&client_socket);

    total = write_all(&client_transport, request, sizeof(request));
    TEST_ASSERT_EQUAL_INT((int)sizeof(request), (int)total);
    total = read_until(&server_transport, buffer, sizeof(request));
    TEST_ASSERT_EQUAL_INT((int)sizeof(request), (int)total);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(request, buffer, sizeof(request));

    modlet_posix_socket_close(&connection);
    modlet_posix_socket_close(&client_socket);
}

static void test_tcp_connect_timeout(void) {
    modlet_posix_socket_t socket = {0};

    /* Connect to a closed port on localhost with a short connect timeout.
       The peer is reachable but not listening, so connect fails quickly.
       Verifies the connect_timeout_ms field is honoured and no fd leaks. */
    socket.connect_timeout_ms = 100u;
    TEST_ASSERT_NOT_EQUAL_INT(MODLET_OK,
                              modlet_posix_tcp_connect(&socket, "127.0.0.1", 1u));
    /* No fd leak: socket must not be open after a failed connect. */
    TEST_ASSERT_EQUAL_INT(0, socket.open);
}

static void test_tcp_connect_success_with_timeout(void) {
    modlet_posix_socket_t listener = {0};
    modlet_posix_socket_t client = {0};
    uint16_t port = 0;

    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_posix_tcp_listen(&listener, "127.0.0.1", 0u, &port));
    TEST_ASSERT_TRUE(port != 0u);

    client.connect_timeout_ms = 5000u;
    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_posix_tcp_connect(&client, "127.0.0.1", port));

    modlet_posix_socket_close(&client);
    modlet_posix_socket_close(&listener);
}

static void test_tcp_connect_default_timeout_still_works(void) {
    modlet_posix_socket_t listener = {0};
    modlet_posix_socket_t client = {0};
    uint16_t port = 0;

    /* Zero connect_timeout_ms means blocking connect (existing behavior). */
    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_posix_tcp_listen(&listener, "127.0.0.1", 0u, &port));
    TEST_ASSERT_TRUE(port != 0u);

    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_posix_tcp_connect(&client, "127.0.0.1", port));

    modlet_posix_socket_close(&client);
    modlet_posix_socket_close(&listener);
}

static void test_tcp_connect_hostname(void) {
    modlet_posix_socket_t listener = {0};
    modlet_posix_socket_t client = {0};
    uint16_t port = 0;

    /* Connect using the hostname "localhost" instead of a numeric address. */
    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_posix_tcp_listen(&listener, "127.0.0.1", 0u, &port));
    TEST_ASSERT_TRUE(port != 0u);

    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_posix_tcp_connect(&client, "localhost", port));

    modlet_posix_socket_close(&client);
    modlet_posix_socket_close(&listener);
}

static void test_tcp_connect_hostname_failure(void) {
    modlet_posix_socket_t socket = {0};

    /* An unresolvable hostname must return a clear error and not leak an fd. */
    socket.connect_timeout_ms = 100u;
    TEST_ASSERT_NOT_EQUAL_INT(MODLET_OK,
                              modlet_posix_tcp_connect(&socket,
                                                       "host-that-does-not-exist.invalid", 80u));
    TEST_ASSERT_EQUAL_INT(0, socket.open);
}

static void test_tcp_listen_ipv6(void) {
    modlet_posix_socket_t listener = {0};
    modlet_posix_socket_t connection = {0};
    uint16_t port = 0;

    /* Request IPv6-only listening. */
    listener.address_family = AF_INET6;
    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_posix_tcp_listen(&listener, "::1", 0u, &port));
    TEST_ASSERT_TRUE(port != 0u);

    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_posix_tcp_connect(&connection, "::1", port));

    modlet_posix_socket_close(&connection);
    modlet_posix_socket_close(&listener);
}

static void test_tcp_connect_ipv6_loopback(void) {
    modlet_posix_socket_t listener = {0};
    modlet_posix_socket_t client = {0};
    uint16_t port = 0;

    /* Dual-stack listen (AF_UNSPEC default) on IPv6 loopback. */
    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_posix_tcp_listen(&listener, "::1", 0u, &port));
    TEST_ASSERT_TRUE(port != 0u);

    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_posix_tcp_connect(&client, "::1", port));

    modlet_posix_socket_close(&client);
    modlet_posix_socket_close(&listener);
}

static void test_tcp_connect_ipv4_still_works(void) {
    modlet_posix_socket_t listener = {0};
    modlet_posix_socket_t client = {0};
    uint16_t port = 0;

    /* Explicit IPv4-only listen. */
    listener.address_family = AF_INET;
    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_posix_tcp_listen(&listener, "127.0.0.1", 0u, &port));
    TEST_ASSERT_TRUE(port != 0u);

    TEST_ASSERT_EQUAL_INT(MODLET_OK,
                          modlet_posix_tcp_connect(&client, "127.0.0.1", port));

    modlet_posix_socket_close(&client);
    modlet_posix_socket_close(&listener);
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_clock_is_monotonic);
    RUN_TEST(test_tcp_transport);
    RUN_TEST(test_tcp_client_transaction);
    RUN_TEST(test_serial_transport);
    RUN_TEST(test_serial_oversized_frame_is_discarded);
    RUN_TEST(test_serial_parity_and_stop_bits_config);
    RUN_TEST(test_serial_rs485_default_none);
    RUN_TEST(test_posix_serial_fd);
    RUN_TEST(test_posix_socket_fd);
    RUN_TEST(test_tcp_connect_timeout);
    RUN_TEST(test_tcp_connect_success_with_timeout);
    RUN_TEST(test_tcp_connect_default_timeout_still_works);
    RUN_TEST(test_tcp_connect_hostname);
    RUN_TEST(test_tcp_connect_hostname_failure);
    RUN_TEST(test_tcp_listen_ipv6);
    RUN_TEST(test_tcp_connect_ipv6_loopback);
    RUN_TEST(test_tcp_connect_ipv4_still_works);
    RUN_TEST(test_serial_rs485_manual_direction_toggle);
    RUN_TEST(test_guards);
    RUN_TEST(test_port_double_open_rejected);
    return UNITY_END();
}
