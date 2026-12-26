#ifndef MODLET_EXAMPLE_SERVER_BROADCAST_H
#define MODLET_EXAMPLE_SERVER_BROADCAST_H

#include "modlet/modlet.h"

static int modlet_example_is_broadcast_write(const modlet_pdu_t *pdu) {
    uint8_t fc;

    if (pdu == NULL || pdu->len == 0u || pdu->data == NULL) {
        return 0;
    }
    fc = pdu->data[0];
    return fc == MODLET_FC_WRITE_SINGLE_COIL || fc == MODLET_FC_WRITE_SINGLE_REGISTER ||
           fc == MODLET_FC_WRITE_MULTIPLE_COILS || fc == MODLET_FC_WRITE_MULTIPLE_REGISTERS ||
           fc == MODLET_FC_MASK_WRITE_REGISTER;
}

static modlet_err_t modlet_example_process_serial_adu(modlet_server_t *server,
                                                      const modlet_rtu_adu_t *adu, uint8_t *response,
                                                      size_t response_cap, size_t *response_len) {
    size_t len;
    modlet_err_t err;

    if (server == NULL || adu == NULL || response_len == NULL) {
        return MODLET_ERR_NULL_POINTER;
    }
    if (adu->unit == 0u && !modlet_example_is_broadcast_write(&adu->pdu)) {
        return MODLET_ERR_INVALID_ARGUMENT;
    }
    err = modlet_server_process(server, &adu->pdu, response, response_cap, &len);
    if (err != MODLET_OK) {
        return err;
    }
    *response_len = adu->unit == 0u ? 0u : len;
    return MODLET_OK;
}

#endif
