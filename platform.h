#pragma once

#include <stdint.h>

enum pi_model {
    PI_UNKNOWN = 0,
    PI_ZERO_W,
    PI_3A,
    PI_3B,
    PI_4B,
    PI_5,
};

#define DWC2_BASE_BCM2835  0x20980000
#define DWC2_BASE_BCM2837  0x3F980000
#define DWC2_BASE_BCM2711  0xFE980000
#define DWC2_REG_SIZE      0x100000

enum pi_model platform_detect(void);
const char   *platform_name(enum pi_model m);
uint32_t      platform_dwc2_base(enum pi_model m);
int           platform_has_hub(enum pi_model m);
