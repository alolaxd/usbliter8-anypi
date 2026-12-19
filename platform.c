#include "platform.h"

#include <stdio.h>
#include <string.h>

enum pi_model platform_detect(void) {
    char buf[256] = {0};

    FILE *f = fopen("/proc/device-tree/model", "r");
    if (!f)
        return PI_UNKNOWN;

    if (!fgets(buf, sizeof(buf), f)) {
        fclose(f);
        return PI_UNKNOWN;
    }
    fclose(f);

    if (strstr(buf, "Zero W") || strstr(buf, "Zero 2 W"))
        return PI_ZERO_W;
    if (strstr(buf, "3 Model A"))
        return PI_3A;
    if (strstr(buf, "3 Model B"))
        return PI_3B;
    if (strstr(buf, "4 Model B") || strstr(buf, "400"))
        return PI_4B;
    if (strstr(buf, "5 Model B") || strstr(buf, "500"))
        return PI_5;

    return PI_UNKNOWN;
}

const char *platform_name(enum pi_model m) {
    switch (m) {
    case PI_ZERO_W: return "Raspberry Pi Zero W";
    case PI_3A:     return "Raspberry Pi 3 Model A+";
    case PI_3B:     return "Raspberry Pi 3 Model B/B+";
    case PI_4B:     return "Raspberry Pi 4";
    case PI_5:      return "Raspberry Pi 5";
    default:        return "Unknown";
    }
}

uint32_t platform_dwc2_base(enum pi_model m) {
    switch (m) {
    case PI_ZERO_W: return DWC2_BASE_BCM2835;
    case PI_3A:
    case PI_3B:     return DWC2_BASE_BCM2837;
    case PI_4B:     return DWC2_BASE_BCM2711;
    default:        return 0;
    }
}

int platform_has_hub(enum pi_model m) {
    return (m == PI_3B);
}
