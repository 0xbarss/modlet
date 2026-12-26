#define _POSIX_C_SOURCE 200809L

#include "modlet/modlet.h"

#if MODLET_ENABLE_CLIENT || (MODLET_ENABLE_SERVER && (MODLET_ENABLE_RTU || MODLET_ENABLE_TCP))
#include <time.h>
#endif

#if defined(__unix__) && MODLET_ENABLE_RTU && (MODLET_ENABLE_CLIENT || MODLET_ENABLE_SERVER)
#define MODLET_POSIX_RTU 1
#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <termios.h>
#include <unistd.h>
#endif

#if defined(__linux__) && MODLET_ENABLE_RTU && (MODLET_ENABLE_CLIENT || MODLET_ENABLE_SERVER)
#include <linux/serial.h>
#include <sys/ioctl.h>
#endif

#if defined(__unix__) && MODLET_ENABLE_TCP && (MODLET_ENABLE_CLIENT || MODLET_ENABLE_SERVER)
#define MODLET_POSIX_TCP 1
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>
#endif

#if defined(MODLET_POSIX_RTU) || defined(MODLET_POSIX_TCP)
#include <sys/types.h>
#endif

#if defined(__unix__) &&                                                                           \
    (MODLET_ENABLE_CLIENT || (MODLET_ENABLE_SERVER && (MODLET_ENABLE_RTU || MODLET_ENABLE_TCP)))
uint32_t modlet_posix_clock(void *ctx) {
    struct timespec ts;

    (void)ctx;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) {
        return 0u;
    }
    return (uint32_t)((unsigned long)ts.tv_sec * 1000u) +
           (uint32_t)((unsigned long)ts.tv_nsec / 1000000u);
}
#endif

#if defined(MODLET_POSIX_RTU)
/* 3.5 characters at 11 bits per character, rounded up. */
#define MODLET_POSIX_RTU_BITS 38500u

static uint32_t rtu_gap_ms(uint32_t baud) {
    uint32_t gap = (MODLET_POSIX_RTU_BITS + baud - 1u) / baud;

    return gap < 2u ? 2u : gap;
}

static speed_t serial_speed(uint32_t baud, int *valid) {
    *valid = 1;
    switch (baud) {
    case 1200u:
        return B1200;
    case 2400u:
        return B2400;
    case 4800u:
        return B4800;
    case 9600u:
        return B9600;
    case 19200u:
        return B19200;
    case 38400u:
        return B38400;
#ifdef B57600
    case 57600u:
        return B57600;
#endif
#ifdef B115200
    case 115200u:
        return B115200;
#endif
#ifdef B230400
    case 230400u:
        return B230400;
#endif
    default:
        *valid = 0;
        return B9600;
    }
}

modlet_err_t modlet_posix_serial_open(modlet_posix_serial_t *port, const char *path,
                                      const modlet_posix_serial_config_t *config) {
    struct termios attr;
    speed_t speed;
    int valid;
    int fd;
    uint32_t baud;
    modlet_serial_parity_t parity;
    modlet_serial_stop_bits_t stop_bits;

    if (port == NULL || path == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    if (path[0] == '\0') {
        return MODLET_ERR_INVALID_ARGUMENT;
    }
    if (port->open) {
        return MODLET_ERR_STATE;
    }

    if (config != NULL) {
        baud = config->baud;
        parity = config->parity;
        stop_bits = config->stop_bits;
    } else {
        baud = 9600u;
        parity = MODLET_SERIAL_PARITY_NONE;
        stop_bits = MODLET_SERIAL_STOP_BITS_1;
    }
    if (baud == 0u) {
        return MODLET_ERR_INVALID_ARGUMENT;
    }
    speed = serial_speed(baud, &valid);
    if (!valid) {
        return MODLET_ERR_INVALID_ARGUMENT;
    }

    fd = open(path, O_RDWR | O_NOCTTY | O_NONBLOCK);
    if (fd < 0) {
        return MODLET_ERR_TRANSPORT;
    }
    if (tcgetattr(fd, &attr) != 0) {
        close(fd);
        return MODLET_ERR_TRANSPORT;
    }
    attr.c_iflag &=
        ~(IGNBRK | BRKINT | PARMRK | ISTRIP | INLCR | IGNCR | ICRNL | IXON | IXOFF | INPCK);
    attr.c_oflag &= ~OPOST;
    attr.c_lflag &= ~(ECHO | ECHONL | ICANON | ISIG | IEXTEN);
    attr.c_cflag &= ~(CSIZE | PARENB | PARODD | CSTOPB);
#ifdef CRTSCTS
    attr.c_cflag &= ~CRTSCTS;
#endif
    attr.c_cflag |= (CS8 | CREAD | CLOCAL);

    /* Parity. Default (NONE) leaves PARENB/PARODD clear. */
    if (parity == MODLET_SERIAL_PARITY_EVEN) {
        attr.c_cflag |= PARENB;
    } else if (parity == MODLET_SERIAL_PARITY_ODD) {
        attr.c_cflag |= (PARENB | PARODD);
    }

    /* Stop bits. Default (1) leaves CSTOPB clear. */
    if (stop_bits == MODLET_SERIAL_STOP_BITS_2) {
        attr.c_cflag |= CSTOPB;
    }

    attr.c_cc[VMIN] = 0;
    attr.c_cc[VTIME] = 0;
    if (cfsetispeed(&attr, speed) != 0 || cfsetospeed(&attr, speed) != 0 ||
        tcsetattr(fd, TCSANOW, &attr) != 0) {
        close(fd);
        return MODLET_ERR_TRANSPORT;
    }

    port->fd = fd;
    port->open = 1;
    port->overflow = 0;
    port->gap_ms = rtu_gap_ms(baud);
    port->last_ms = 0;
    port->len = 0;
    if (config != NULL) {
        port->rs485 = config->rs485;
        port->set_rts = config->set_rts;
        port->set_rts_ctx = config->set_rts_ctx;
#if defined(__linux__) && defined(TIOCSRS485)
        if (port->rs485 == MODLET_SERIAL_RS485_AUTO) {
            struct serial_rs485 rs485_conf;

            memset(&rs485_conf, 0, sizeof(rs485_conf));
            rs485_conf.flags = SER_RS485_ENABLED | SER_RS485_RX_DURING_TX;
            if (ioctl(fd, TIOCSRS485, &rs485_conf) != 0) {
                close(fd);
                return MODLET_ERR_TRANSPORT;
            }
        }
#endif
    }
    return MODLET_OK;
}

void modlet_posix_serial_close(modlet_posix_serial_t *port) {
    if (port == NULL) {
        return;
    }
    if (port->open) {
        close(port->fd);
    }
    port->fd = -1;
    port->open = 0;
    port->overflow = 0;
    port->len = 0;
}

static modlet_err_t serial_write(void *ctx, const uint8_t *data, size_t len, size_t *written) {
    modlet_posix_serial_t *port = (modlet_posix_serial_t *)ctx;
    ssize_t count;

    if (port == NULL || data == NULL || written == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    *written = 0;
    if (!port->open) {
        return MODLET_ERR_STATE;
    }
    if (len == 0u) {
        return MODLET_OK;
    }

    /* Assert driver-enable for RS-485 transmit mode (manual control). */
    if (port->rs485 == MODLET_SERIAL_RS485_MANUAL && port->set_rts != NULL) {
        port->set_rts(port->set_rts_ctx, 1);
    }

    count = write(port->fd, data, len);
    if (count < 0) {
        if (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK) {
            if (port->rs485 == MODLET_SERIAL_RS485_MANUAL && port->set_rts != NULL) {
                port->set_rts(port->set_rts_ctx, 0);
            }
            return MODLET_OK;
        }
        if (port->rs485 == MODLET_SERIAL_RS485_MANUAL && port->set_rts != NULL) {
            port->set_rts(port->set_rts_ctx, 0);
        }
        return MODLET_ERR_TRANSPORT;
    }
    *written = (size_t)count;

    /* Wait for all bits to be transmitted before returning to receive mode. */
    if (tcdrain(port->fd) != 0) {
        if (port->rs485 == MODLET_SERIAL_RS485_MANUAL && port->set_rts != NULL) {
            port->set_rts(port->set_rts_ctx, 0);
        }
        return MODLET_ERR_TRANSPORT;
    }

    /* Deassert driver-enable, return to RS-485 receive mode. */
    if (port->rs485 == MODLET_SERIAL_RS485_MANUAL && port->set_rts != NULL) {
        port->set_rts(port->set_rts_ctx, 0);
    }
    return MODLET_OK;
}

static modlet_err_t drain_serial(modlet_posix_serial_t *port, uint32_t now) {
    uint8_t discard[MODLET_MAX_RTU_ADU];
    ssize_t count;

    for (;;) {
        count = read(port->fd, discard, sizeof(discard));
        if (count < 0) {
            if (errno == EINTR) {
                continue;
            }
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                return MODLET_OK;
            }
            return MODLET_ERR_TRANSPORT;
        }
        if (count == 0) {
            return MODLET_OK;
        }
        port->last_ms = now;
    }
}

static modlet_err_t serial_read(void *ctx, uint8_t *data, size_t cap, size_t *received) {
    modlet_posix_serial_t *port = (modlet_posix_serial_t *)ctx;
    uint32_t now;
    size_t space;
    ssize_t count;

    if (port == NULL || data == NULL || received == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    *received = 0;
    if (!port->open) {
        return MODLET_ERR_STATE;
    }

    now = modlet_posix_clock(NULL);
    if (port->overflow) {
        if ((uint32_t)(now - port->last_ms) >= port->gap_ms) {
            port->overflow = 0;
            port->len = 0;
        }
    } else if (port->len > 0u && (uint32_t)(now - port->last_ms) >= port->gap_ms) {
        if (port->len > cap) {
            return MODLET_ERR_BUFFER_TOO_SMALL;
        }
        memcpy(data, port->buffer, port->len);
        *received = port->len;
        port->len = 0;
        return MODLET_OK;
    }

    if (port->overflow) {
        modlet_err_t status = drain_serial(port, now);

        if (status != MODLET_OK) {
            return status;
        }
        now = modlet_posix_clock(NULL);
        if ((uint32_t)(now - port->last_ms) >= port->gap_ms) {
            port->overflow = 0;
            port->len = 0;
        }
        return MODLET_OK;
    }

    space = sizeof(port->buffer) - port->len;
    if (space > 0u) {
        count = read(port->fd, port->buffer + port->len, space);
        if (count < 0) {
            if (errno != EINTR && errno != EAGAIN && errno != EWOULDBLOCK) {
                return MODLET_ERR_TRANSPORT;
            }
        } else if (count > 0) {
            port->len += (size_t)count;
            port->last_ms = now;
        }
    }

    if (port->len == sizeof(port->buffer)) {
        uint8_t extra;

        count = read(port->fd, &extra, 1u);
        if (count < 0) {
            if (errno != EINTR && errno != EAGAIN && errno != EWOULDBLOCK) {
                return MODLET_ERR_TRANSPORT;
            }
        } else if (count > 0) {
            port->overflow = 1;
            port->len = 0;
            port->last_ms = now;
            return drain_serial(port, now);
        }
    }

    now = modlet_posix_clock(NULL);
    if (port->len > 0u && (uint32_t)(now - port->last_ms) >= port->gap_ms) {
        if (port->len > cap) {
            return MODLET_ERR_BUFFER_TOO_SMALL;
        }
        memcpy(data, port->buffer, port->len);
        *received = port->len;
        port->len = 0;
    }
    return MODLET_OK;
}

modlet_transport_t modlet_posix_serial_transport(modlet_posix_serial_t *port) {
    modlet_transport_t transport;

    transport.ctx = port;
    transport.write = serial_write;
    transport.read = serial_read;
    return transport;
}

int modlet_posix_serial_fd(modlet_posix_serial_t *port) {
    if (port == NULL) {
        return -1;
    }
    return port->open ? port->fd : -1;
}
#endif

#if defined(MODLET_POSIX_TCP)
static modlet_err_t set_nonblocking(int fd) {
    int flags = fcntl(fd, F_GETFL, 0);

    if (flags < 0) {
        return MODLET_ERR_TRANSPORT;
    }
    if (fcntl(fd, F_SETFL, flags | O_NONBLOCK) < 0) {
        return MODLET_ERR_TRANSPORT;
    }
    return MODLET_OK;
}

static modlet_err_t set_tcp_nodelay(int fd) {
    int one = 1;

    if (setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one)) != 0) {
        return MODLET_ERR_TRANSPORT;
    }
    return MODLET_OK;
}

modlet_err_t modlet_posix_tcp_listen(modlet_posix_socket_t *listener, const char *host,
                                     uint16_t port, uint16_t *bound_port) {
    struct addrinfo hints;
    struct addrinfo *res = NULL;
    struct addrinfo *rp;
    char port_str[6];
    int fd = -1;
    int reuse = 1;
    int v6only = 0;

    if (listener == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    if (listener->open) {
        return MODLET_ERR_STATE;
    }

    memset(&hints, 0, sizeof(hints));
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_protocol = IPPROTO_TCP;
    hints.ai_flags = AI_PASSIVE;
    hints.ai_family = listener->address_family;

    snprintf(port_str, sizeof(port_str), "%u", (unsigned)port);

    if (getaddrinfo(host, port_str, &hints, &res) != 0) {
        return MODLET_ERR_INVALID_ARGUMENT;
    }

    for (rp = res; rp != NULL; rp = rp->ai_next) {
        fd = socket(rp->ai_family, rp->ai_socktype, rp->ai_protocol);
        if (fd < 0) {
            continue;
        }

        /* Dual-stack: when address_family is AF_UNSPEC and we bound an IPv6
           socket, allow IPv4 connections too (IPV6_V6ONLY = 0). */
        if (rp->ai_family == AF_INET6 && listener->address_family == AF_UNSPEC) {
            if (setsockopt(fd, IPPROTO_IPV6, IPV6_V6ONLY, &v6only, sizeof(v6only)) != 0) {
                close(fd);
                fd = -1;
                continue;
            }
        }

        if (set_tcp_nodelay(fd) != MODLET_OK ||
            setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse)) != 0 ||
            bind(fd, rp->ai_addr, rp->ai_addrlen) != 0 || listen(fd, 8) != 0) {
            close(fd);
            fd = -1;
            continue;
        }

        if (bound_port != NULL) {
            struct sockaddr_storage actual;
            socklen_t actual_len = sizeof(actual);

            if (getsockname(fd, (struct sockaddr *)&actual, &actual_len) != 0) {
                close(fd);
                fd = -1;
                continue;
            }
            if (actual.ss_family == AF_INET) {
                *bound_port = ntohs(((struct sockaddr_in *)&actual)->sin_port);
            } else if (actual.ss_family == AF_INET6) {
                *bound_port = ntohs(((struct sockaddr_in6 *)&actual)->sin6_port);
            }
        }

        break;
    }

    freeaddrinfo(res);

    if (fd < 0) {
        return MODLET_ERR_TRANSPORT;
    }

    listener->fd = fd;
    listener->open = 1;
    return MODLET_OK;
}

modlet_err_t modlet_posix_tcp_accept(modlet_posix_socket_t *listener,
                                     modlet_posix_socket_t *connection) {
    int fd;

    if (listener == NULL || connection == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    if (!listener->open) {
        return MODLET_ERR_STATE;
    }
    if (connection->open) {
        return MODLET_ERR_STATE;
    }

    do {
        fd = accept(listener->fd, NULL, NULL);
    } while (fd < 0 && errno == EINTR);
    if (fd < 0) {
        return MODLET_ERR_TRANSPORT;
    }
    if (set_nonblocking(fd) != MODLET_OK) {
        close(fd);
        return MODLET_ERR_TRANSPORT;
    }
    if (set_tcp_nodelay(fd) != MODLET_OK) {
        close(fd);
        return MODLET_ERR_TRANSPORT;
    }

    connection->fd = fd;
    connection->open = 1;
    return MODLET_OK;
}

modlet_err_t modlet_posix_tcp_connect(modlet_posix_socket_t *connection, const char *host,
                                      uint16_t port) {
    struct addrinfo hints;
    struct addrinfo *res = NULL;
    struct addrinfo *rp;
    char port_str[6];
    int fd = -1;
    int result;

    if (connection == NULL || host == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    if (connection->open) {
        return MODLET_ERR_STATE;
    }

    memset(&hints, 0, sizeof(hints));
    hints.ai_family = connection->address_family;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_protocol = IPPROTO_TCP;

    snprintf(port_str, sizeof(port_str), "%u", (unsigned)port);

    if (getaddrinfo(host, port_str, &hints, &res) != 0) {
        return MODLET_ERR_INVALID_ARGUMENT;
    }

    for (rp = res; rp != NULL; rp = rp->ai_next) {
        fd = socket(rp->ai_family, rp->ai_socktype, rp->ai_protocol);
        if (fd < 0) {
            continue;
        }

        if (connection->connect_timeout_ms > 0u) {
            /* Non-blocking connect with an application-level timeout. Set the
               socket non-blocking first so connect() returns EINPROGRESS instead
               of blocking for the OS default timeout. Then poll() with POLLOUT
               until the connection completes or the configured deadline expires. */
            if (set_nonblocking(fd) != MODLET_OK) {
                close(fd);
                fd = -1;
                continue;
            }
            do {
                result = connect(fd, rp->ai_addr, rp->ai_addrlen);
            } while (result != 0 && errno == EINTR);
            if (result != 0 && errno != EINPROGRESS) {
                close(fd);
                fd = -1;
                continue;
            }

            if (result != 0) {
                /* Connection in progress; wait for it to complete. */
                struct pollfd pfd;
                uint32_t deadline;
                uint32_t now;
                int err;
                socklen_t errlen = sizeof(err);

                memset(&pfd, 0, sizeof(pfd));
                pfd.fd = fd;
                pfd.events = POLLOUT;

                deadline = modlet_posix_clock(NULL) + connection->connect_timeout_ms;

                for (;;) {
                    now = modlet_posix_clock(NULL);
                    if ((uint32_t)(deadline - now) == 0u) {
                        close(fd);
                        fd = -1;
                        break;
                    }
                    {
                        int timeout_ms = (int)(deadline - now);
                        if (timeout_ms > 1000) {
                            timeout_ms = 1000;
                        }
                        result = poll(&pfd, 1, timeout_ms);
                    }
                    if (result < 0) {
                        if (errno == EINTR) {
                            continue;
                        }
                        close(fd);
                        fd = -1;
                        break;
                    }
                    if (result == 0) {
                        close(fd);
                        fd = -1;
                        break;
                    }

                    /* Socket is writable: connect completed. Check SO_ERROR to
                       distinguish success from failure (e.g. ECONNREFUSED). */
                    if (getsockopt(fd, SOL_SOCKET, SO_ERROR, &err, &errlen) != 0 || err != 0) {
                        close(fd);
                        fd = -1;
                        break;
                    }
                    break;
                }
                if (fd < 0) {
                    continue;
                }
            }
        } else {
            /* Blocking connect (default, zero timeout). */
            do {
                result = connect(fd, rp->ai_addr, rp->ai_addrlen);
            } while (result != 0 && errno == EINTR);
            if (result != 0) {
                close(fd);
                fd = -1;
                continue;
            }
            if (set_nonblocking(fd) != MODLET_OK) {
                close(fd);
                fd = -1;
                continue;
            }
        }

        if (set_tcp_nodelay(fd) != MODLET_OK) {
            close(fd);
            fd = -1;
            continue;
        }
        break;
    }

    freeaddrinfo(res);

    if (fd < 0) {
        return MODLET_ERR_TRANSPORT;
    }

    connection->fd = fd;
    connection->open = 1;
    return MODLET_OK;
}

void modlet_posix_socket_close(modlet_posix_socket_t *socket) {
    if (socket == NULL) {
        return;
    }
    if (socket->open) {
        close(socket->fd);
    }
    socket->fd = -1;
    socket->open = 0;
}

static modlet_err_t socket_write(void *ctx, const uint8_t *data, size_t len, size_t *written) {
    modlet_posix_socket_t *socket = (modlet_posix_socket_t *)ctx;
    ssize_t count;

    if (socket == NULL || data == NULL || written == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    *written = 0;
    if (!socket->open) {
        return MODLET_ERR_STATE;
    }
    if (len == 0u) {
        return MODLET_OK;
    }

#ifdef MSG_NOSIGNAL
    count = send(socket->fd, data, len, MSG_NOSIGNAL);
#else
    count = send(socket->fd, data, len, 0);
#endif
    if (count < 0) {
        if (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK) {
            return MODLET_OK;
        }
        return MODLET_ERR_TRANSPORT;
    }
    *written = (size_t)count;
    return MODLET_OK;
}

static modlet_err_t socket_read(void *ctx, uint8_t *data, size_t cap, size_t *received) {
    modlet_posix_socket_t *socket = (modlet_posix_socket_t *)ctx;
    ssize_t count;

    if (socket == NULL || data == NULL || received == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    *received = 0;
    if (!socket->open) {
        return MODLET_ERR_STATE;
    }
    if (cap == 0u) {
        return MODLET_OK;
    }

    count = recv(socket->fd, data, cap, 0);
    if (count < 0) {
        if (errno == EINTR || errno == EAGAIN || errno == EWOULDBLOCK) {
            return MODLET_OK;
        }
        return MODLET_ERR_TRANSPORT;
    }
    if (count == 0) {
        return MODLET_ERR_TRANSPORT;
    }
    *received = (size_t)count;
    return MODLET_OK;
}

modlet_transport_t modlet_posix_socket_transport(modlet_posix_socket_t *socket) {
    modlet_transport_t transport;

    transport.ctx = socket;
    transport.write = socket_write;
    transport.read = socket_read;
    return transport;
}

int modlet_posix_socket_fd(modlet_posix_socket_t *socket) {
    if (socket == NULL) {
        return -1;
    }
    return socket->open ? socket->fd : -1;
}
#endif
