#include "bus.h"
#include "log.h"

#include <string.h>
#include <unistd.h>

void bus_init(bus_t *b, dwc2_t *d) {
    b->dwc2 = d;
    b->maxpacket0 = 8;
    d->maxpacket0 = 8;
}

bool bus_wait_for_connect(bus_t *b) {
    dwc2_wait_connect(b->dwc2);
    return true;
}

void bus_close_all(bus_t *b) {
    (void)b;
}

void bus_reset(bus_t *b, uint32_t hold_ms) {
    dwc2_port_reset(b->dwc2, hold_ms);
}

bool bus_open_ep0(bus_t *b, uint8_t maxpacket) {
    b->maxpacket0 = maxpacket;
    b->dwc2->maxpacket0 = maxpacket;
    return true;
}

void bus_reset_ep0_reopen(bus_t *b) {
    bus_close_all(b);
    bus_reset(b, 20);
    bus_open_ep0(b, 64);
}

int bus_control_xfer(bus_t *b, const uint8_t setup[8],
                     uint8_t *data, uint16_t data_len, bool data_in,
                     uint32_t timeout_ms) {
    return dwc2_control_xfer(b->dwc2, setup, data, data_len, data_in, timeout_ms);
}

int bus_setup_pkt(bus_t *b, const void *data, uint16_t len) {
    return dwc2_setup_xfer(b->dwc2, data, len);
}

int bus_out_pkt(bus_t *b, const void *data, uint16_t len, int pid) {
    return dwc2_data_out(b->dwc2, data, len, pid);
}
