#ifndef MODLET_EXAMPLE_UTILS_H
#define MODLET_EXAMPLE_UTILS_H

#include <stdint.h>

/* Parse a TCP port number from a text argument.
 *
 * Returns 0 on success and stores the value in *out_port.
 * Returns -1 on failure: NULL/empty input, errno set by strtoul,
 * trailing non-numeric characters, or a value outside 1..65535.
 */
int parse_port(const char *port_text, uint16_t *out_port);

#endif /* MODLET_EXAMPLE_UTILS_H */
