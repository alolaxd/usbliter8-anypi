#pragma once

#include <stdint.h>
#include <stdbool.h>

#include "dwc2.h"

typedef struct {
    dwc2_t  *dwc2;
    uint8_t  maxpacket0;
} bus_t;

void bus_init(bus_t *b, dwc2_t *d);
bool bus_wait_for_connect(bus_t *b);
void bus_reset_ep0_reopen(bus_t *b);
void bus_reset(bus_t *b, uint32_t hold_ms);
void bus_close_all(bus_t *b);
bool bus_open_ep0(bus_t *b, uint8_t maxpacket);
int  bus_control_xfer(bus_t *b, const uint8_t setup[8],
                      uint8_t *data, uint16_t data_len, bool data_in,
                      uint32_t timeout_ms);

int  bus_setup_pkt(bus_t *b, const void *data, uint16_t len);
int  bus_out_pkt(bus_t *b, const void *data, uint16_t len, int pid);
