#include "example_utils.h"

#include <errno.h>
#include <stdlib.h>

int parse_port(const char *port_text, uint16_t *out_port) {
    if (port_text == NULL || out_port == NULL || port_text[0] == '\0') {
        return -1;
    }
    errno = 0;
    char *endptr = NULL;
    unsigned long value = strtoul(port_text, &endptr, 10);
    if (errno != 0 || endptr == port_text || *endptr != '\0') {
        return -1;
    }
    if (value < 1u || value > 65535u) {
        return -1;
    }
    *out_port = (uint16_t)value;
    return 0;
}
