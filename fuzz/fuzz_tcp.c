#include "modlet/modlet.h"

#include <stddef.h>
#include <stdint.h>

#define MAX_INPUT 4096u

static modlet_err_t drain(modlet_tcp_parser_t *parser) {
    modlet_tcp_adu_t adu;
    modlet_err_t err;

    while ((err = modlet_tcp_parser_next(parser, &adu)) == MODLET_OK) {
        if (adu.pdu.len == 0u || adu.pdu.len > MODLET_MAX_PDU) {
            __builtin_trap();
        }
    }
    return err;
}

static void pump(modlet_tcp_parser_t *parser, const uint8_t *data, size_t size, size_t chunk) {
    size_t offset = 0;

    while (offset < size) {
        size_t len = size - offset;
        size_t consumed = 0;
        modlet_err_t err;

        if (len > chunk) {
            len = chunk;
        }
        err = modlet_tcp_parser_feed(parser, data + offset, len, &consumed);
        if (err != MODLET_OK) {
            modlet_tcp_parser_init(parser);
            return;
        }
        offset += consumed;
        if (drain(parser) != MODLET_ERR_TRUNCATED) {
            modlet_tcp_parser_init(parser);
            return;
        }
        if (consumed == 0u) {
            return;
        }
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    modlet_tcp_parser_t parser;
    modlet_tcp_adu_t adu;

    if (size > MAX_INPUT) {
        return 0;
    }

    modlet_tcp_parser_init(&parser);
    pump(&parser, data, (size_t)size, (size_t)size);

    modlet_tcp_parser_init(&parser);
    pump(&parser, data, (size_t)size, 1u);

    modlet_tcp_parser_init(&parser);
    pump(&parser, data, (size_t)size, 7u);

    if (size <= MODLET_MAX_TCP_ADU) {
        (void)modlet_tcp_adu_decode(data, (size_t)size, &adu);
    }
    return 0;
}
