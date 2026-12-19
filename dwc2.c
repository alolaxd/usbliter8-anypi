#include "dwc2.h"
#include "log.h"

#include <fcntl.h>
#include <sys/mman.h>
#include <unistd.h>
#include <string.h>
#include <time.h>

static inline uint32_t reg_read(dwc2_t *d, uint32_t off) {
    return d->regs[off / 4];
}

static inline void reg_write(dwc2_t *d, uint32_t off, uint32_t val) {
    d->regs[off / 4] = val;
}

static inline void reg_set(dwc2_t *d, uint32_t off, uint32_t bits) {
    reg_write(d, off, reg_read(d, off) | bits);
}

static inline void reg_clr(dwc2_t *d, uint32_t off, uint32_t bits) {
    reg_write(d, off, reg_read(d, off) & ~bits);
}

static void usleep_busy(uint32_t us) {
    struct timespec start, now;
    clock_gettime(CLOCK_MONOTONIC_RAW, &start);
    uint64_t target_ns = (uint64_t)us * 1000;
    for (;;) {
        clock_gettime(CLOCK_MONOTONIC_RAW, &now);
        uint64_t elapsed = (uint64_t)(now.tv_sec - start.tv_sec) * 1000000000ULL
                         + (uint64_t)(now.tv_nsec - start.tv_nsec);
        if (elapsed >= target_ns)
            break;
    }
}

static void msleep(uint32_t ms) {
    struct timespec ts = { .tv_sec = ms / 1000, .tv_nsec = (ms % 1000) * 1000000L };
    nanosleep(&ts, NULL);
}

static uint32_t hprt_read_safe(dwc2_t *d) {
    return reg_read(d, HPRT) & ~HPRT_W1C_MASK;
}

static int dwc2_core_reset(dwc2_t *d) {
    int timeout = 100000;

    while (!(reg_read(d, GRSTCTL) & GRSTCTL_AHBIDLE)) {
        if (--timeout <= 0) {
            INFO("dwc2: AHB idle timeout");
            return -1;
        }
        usleep_busy(1);
    }

    reg_write(d, GRSTCTL, GRSTCTL_CSFTRST);

    timeout = 100000;
    while (reg_read(d, GRSTCTL) & GRSTCTL_CSFTRST) {
        if (--timeout <= 0) {
            INFO("dwc2: core reset timeout");
            return -1;
        }
        usleep_busy(1);
    }

    msleep(100);
    return 0;
}

static void dwc2_flush_tx_fifo(dwc2_t *d, int num) {
    reg_write(d, GRSTCTL, (num << 6) | (1 << 5));
    int timeout = 10000;
    while (reg_read(d, GRSTCTL) & (1 << 5)) {
        if (--timeout <= 0) break;
        usleep_busy(1);
    }
    usleep_busy(1);
}

static void dwc2_flush_rx_fifo(dwc2_t *d) {
    reg_write(d, GRSTCTL, (1 << 4));
    int timeout = 10000;
    while (reg_read(d, GRSTCTL) & (1 << 4)) {
        if (--timeout <= 0) break;
        usleep_busy(1);
    }
    usleep_busy(1);
}

int dwc2_init(dwc2_t *d, uint32_t phys_base) {
    memset(d, 0, sizeof(*d));
    d->maxpacket0 = 8;

    d->mem_fd = open("/dev/mem", O_RDWR | O_SYNC);
    if (d->mem_fd < 0) {
        INFO("dwc2: cannot open /dev/mem (need root)");
        return -1;
    }

    d->regs = mmap(NULL, DWC2_REG_SIZE, PROT_READ | PROT_WRITE,
                   MAP_SHARED, d->mem_fd, phys_base);
    if (d->regs == MAP_FAILED) {
        INFO("dwc2: mmap failed for 0x%08X", phys_base);
        close(d->mem_fd);
        return -1;
    }

    if (dwc2_core_reset(d) != 0)
        return -1;

    uint32_t usb_cfg = reg_read(d, GUSBCFG);
    usb_cfg &= ~GUSBCFG_FORCEDEVMODE;
    usb_cfg |= GUSBCFG_FORCEHSTMODE;
    reg_write(d, GUSBCFG, usb_cfg);
    msleep(50);

    reg_write(d, GINTMSK, 0);
    reg_write(d, GINTSTS, 0xFFFFFFFF);

    reg_write(d, GRXFSIZ, 256);
    reg_write(d, GNPTXFSIZ, (256 << 16) | 256);
    reg_write(d, HPTXFSIZ, (256 << 16) | 512);

    dwc2_flush_tx_fifo(d, 0x10);
    dwc2_flush_rx_fifo(d);

    uint32_t hcfg = reg_read(d, HCFG);
    hcfg &= ~HCFG_FSLSPCLKSEL_MASK;
    hcfg |= HCFG_FSLSPCLKSEL_48;
    reg_write(d, HCFG, hcfg);

    reg_write(d, GINTMSK, GINTSTS_HCHINT | GINTSTS_PRTINT | GINTSTS_RXFLVL);
    reg_set(d, GAHBCFG, GAHBCFG_GLBLINTRMSK);

    INFO("dwc2: initialized at 0x%08X", phys_base);
    return 0;
}

void dwc2_deinit(dwc2_t *d) {
    if (d->regs && d->regs != MAP_FAILED) {
        munmap((void *)d->regs, DWC2_REG_SIZE);
    }
    if (d->mem_fd >= 0) {
        close(d->mem_fd);
    }
    memset(d, 0, sizeof(*d));
}

int dwc2_port_power(dwc2_t *d, bool on) {
    uint32_t hprt = hprt_read_safe(d);

    if (on)
        hprt |= HPRT_PRTPWR;
    else
        hprt &= ~HPRT_PRTPWR;

    reg_write(d, HPRT, hprt);
    msleep(20);
    return 0;
}

bool dwc2_is_connected(dwc2_t *d) {
    return !!(reg_read(d, HPRT) & HPRT_PRTCONNSTS);
}

int dwc2_wait_connect(dwc2_t *d) {
    while (!dwc2_is_connected(d)) {
        msleep(10);
    }

    uint32_t hprt = reg_read(d, HPRT);
    uint32_t spd = (hprt & HPRT_PRTSPD_MASK) >> HPRT_PRTSPD_SHIFT;
    d->is_fullspeed = (spd == HPRT_SPD_FS);

    return 0;
}

int dwc2_port_reset(dwc2_t *d, uint32_t hold_ms) {
    uint32_t hprt = hprt_read_safe(d);
    hprt |= HPRT_PRTRST;
    reg_write(d, HPRT, hprt);

    msleep(hold_ms);

    hprt = hprt_read_safe(d);
    hprt &= ~HPRT_PRTRST;
    reg_write(d, HPRT, hprt);

    msleep(50);

    hprt = reg_read(d, HPRT);
    uint32_t spd = (hprt & HPRT_PRTSPD_MASK) >> HPRT_PRTSPD_SHIFT;
    d->is_fullspeed = (spd == HPRT_SPD_FS);
    d->dev_address = 0;

    hprt = hprt_read_safe(d);
    hprt |= HPRT_PRTCONNDET | HPRT_PRTENCHNG;
    reg_write(d, HPRT, hprt);

    return 0;
}

static uint32_t chan_wait(dwc2_t *d, int ch, uint32_t timeout_us) {
    struct timespec start, now;
    clock_gettime(CLOCK_MONOTONIC_RAW, &start);

    for (;;) {
        uint32_t intr = reg_read(d, HCINT(ch));
        if (intr & (HCINT_CHHLTD | HCINT_XFERCOMPL | HCINT_ACK |
                    HCINT_NAK | HCINT_STALL | HCINT_XACTERR |
                    HCINT_BBLERR | HCINT_AHBERR)) {
            return intr;
        }

        clock_gettime(CLOCK_MONOTONIC_RAW, &now);
        uint64_t elapsed = (uint64_t)(now.tv_sec - start.tv_sec) * 1000000ULL
                         + (uint64_t)(now.tv_nsec - start.tv_nsec) / 1000ULL;
        if (elapsed >= timeout_us) {
            reg_set(d, HCCHAR(ch), HCCHAR_CHDIS | HCCHAR_CHEN);
            return 0;
        }
    }
}

static void chan_halt(dwc2_t *d, int ch) {
    uint32_t hcchar = reg_read(d, HCCHAR(ch));
    if (hcchar & HCCHAR_CHEN) {
        hcchar |= HCCHAR_CHDIS;
        hcchar &= ~HCCHAR_CHEN;
        reg_write(d, HCCHAR(ch), hcchar);

        int timeout = 10000;
        while (reg_read(d, HCCHAR(ch)) & HCCHAR_CHEN) {
            if (--timeout <= 0) break;
            usleep_busy(1);
        }
    }
    reg_write(d, HCINT(ch), 0xFFFFFFFF);
}

static void fifo_write(dwc2_t *d, int ch, const void *data, uint16_t len) {
    uint32_t nwords = (len + 3) / 4;
    const uint32_t *src = (const uint32_t *)data;

    for (uint32_t i = 0; i < nwords; i++) {
        uint32_t val = 0;
        uint32_t remaining = len - i * 4;
        if (remaining >= 4) {
            val = src[i];
        } else {
            memcpy(&val, (const uint8_t *)data + i * 4, remaining);
        }
        reg_write(d, DFIFO(ch), val);
    }
}

static void fifo_read(dwc2_t *d, int ch, void *data, uint16_t len) {
    uint32_t nwords = (len + 3) / 4;
    uint32_t *dst = (uint32_t *)data;

    for (uint32_t i = 0; i < nwords; i++) {
        uint32_t val = reg_read(d, DFIFO(ch));
        uint32_t remaining = len - i * 4;
        if (remaining >= 4) {
            dst[i] = val;
        } else {
            memcpy((uint8_t *)data + i * 4, &val, remaining);
        }
    }
}

static uint32_t build_hcchar(dwc2_t *d, int epdir_in, uint8_t epnum, uint8_t eptype) {
    uint32_t val = 0;
    val |= (d->maxpacket0 & HCCHAR_MPS_MASK);
    val |= ((uint32_t)epnum << HCCHAR_EPNUM_SHIFT);
    if (epdir_in) val |= HCCHAR_EPDIR_IN;
    val |= ((uint32_t)eptype << HCCHAR_EPTYPE_SHIFT);
    val |= ((uint32_t)d->dev_address << HCCHAR_DEVADDR_SHIFT);
    if (!d->is_fullspeed) val |= HCCHAR_LSPDDEV;
    return val;
}

int dwc2_setup_xfer(dwc2_t *d, const void *data, uint16_t len) {
    int ch = 0;

    chan_halt(d, ch);
    reg_write(d, HCINT(ch), 0xFFFFFFFF);
    reg_write(d, HCINTMSK(ch), HCINT_XFERCOMPL | HCINT_CHHLTD | HCINT_ACK |
              HCINT_NAK | HCINT_STALL | HCINT_XACTERR);

    reg_write(d, HCCHAR(ch), build_hcchar(d, 0, 0, 0));
    reg_write(d, HCTSIZ(ch), (len & HCTSIZ_XFERSIZE_MASK) |
              (1 << HCTSIZ_PKTCNT_SHIFT) | HCTSIZ_PID_SETUP);

    reg_set(d, HCCHAR(ch), HCCHAR_CHEN);
    fifo_write(d, ch, data, len);

    uint32_t intr = chan_wait(d, ch, 5000);
    chan_halt(d, ch);

    if (intr & HCINT_ACK)
        return DWC2_HS_ACK;
    if (intr & HCINT_NAK)
        return DWC2_HS_NAK;
    if (intr & HCINT_STALL)
        return DWC2_HS_STALL;
    if (intr == 0)
        return DWC2_HS_TIMEOUT;

    return DWC2_HS_ERROR;
}

int dwc2_data_out(dwc2_t *d, const void *data, uint16_t len, int pid) {
    int ch = 0;

    chan_halt(d, ch);
    reg_write(d, HCINT(ch), 0xFFFFFFFF);
    reg_write(d, HCINTMSK(ch), HCINT_XFERCOMPL | HCINT_CHHLTD | HCINT_ACK |
              HCINT_NAK | HCINT_STALL | HCINT_XACTERR);

    reg_write(d, HCCHAR(ch), build_hcchar(d, 0, 0, 0));

    uint32_t tsiz = (len & HCTSIZ_XFERSIZE_MASK) | (1 << HCTSIZ_PKTCNT_SHIFT);
    if (pid == 0) tsiz |= HCTSIZ_PID_DATA0;
    else          tsiz |= HCTSIZ_PID_DATA1;
    reg_write(d, HCTSIZ(ch), tsiz);

    reg_set(d, HCCHAR(ch), HCCHAR_CHEN);
    if (len > 0) fifo_write(d, ch, data, len);

    uint32_t intr = chan_wait(d, ch, 5000);
    chan_halt(d, ch);

    if (intr & HCINT_ACK)
        return DWC2_HS_ACK;
    if (intr & HCINT_NAK)
        return DWC2_HS_NAK;
    if (intr & HCINT_STALL)
        return DWC2_HS_STALL;
    if (intr == 0)
        return DWC2_HS_TIMEOUT;

    return DWC2_HS_ERROR;
}

int dwc2_data_in(dwc2_t *d, void *data, uint16_t len, int pid, uint16_t *actual) {
    int ch = 0;

    chan_halt(d, ch);
    reg_write(d, HCINT(ch), 0xFFFFFFFF);
    reg_write(d, HCINTMSK(ch), HCINT_XFERCOMPL | HCINT_CHHLTD | HCINT_ACK |
              HCINT_NAK | HCINT_STALL | HCINT_XACTERR | HCINT_BBLERR);

    reg_write(d, HCCHAR(ch), build_hcchar(d, 1, 0, 0));

    uint32_t tsiz = (len & HCTSIZ_XFERSIZE_MASK) | (1 << HCTSIZ_PKTCNT_SHIFT);
    if (pid == 0) tsiz |= HCTSIZ_PID_DATA0;
    else          tsiz |= HCTSIZ_PID_DATA1;
    reg_write(d, HCTSIZ(ch), tsiz);

    reg_set(d, HCCHAR(ch), HCCHAR_CHEN);

    uint32_t intr = chan_wait(d, ch, 100000);

    if (intr & (HCINT_XFERCOMPL | HCINT_ACK)) {
        uint32_t grxsts = reg_read(d, GRXSTSP);
        uint16_t bcnt = (grxsts & GRXSTSP_BCNT_MASK) >> GRXSTSP_BCNT_SHIFT;
        if (bcnt > 0 && data)
            fifo_read(d, 0, data, bcnt < len ? bcnt : len);
        if (actual) *actual = bcnt;
        chan_halt(d, ch);
        return DWC2_HS_ACK;
    }

    chan_halt(d, ch);

    if (intr & HCINT_NAK)
        return DWC2_HS_NAK;
    if (intr & HCINT_STALL)
        return DWC2_HS_STALL;
    if (intr == 0)
        return DWC2_HS_TIMEOUT;

    return DWC2_HS_ERROR;
}

int dwc2_control_xfer(dwc2_t *d, const uint8_t setup[8],
                      uint8_t *data, uint16_t data_len,
                      bool data_in, uint32_t timeout_ms) {
    int rc = dwc2_setup_xfer(d, setup, 8);
    if (rc != DWC2_HS_ACK) {
        DEBUG("control xfer: setup failed (%d)", rc);
        return -1;
    }

    bool has_data = data && data_len > 0;

    if (has_data) {
        uint16_t done = 0;
        int data_pid = 1;

        while (done < data_len) {
            uint16_t chunk = data_len - done;
            if (chunk > d->maxpacket0) chunk = d->maxpacket0;

            if (data_in) {
                uint16_t actual = 0;
                rc = dwc2_data_in(d, data + done, chunk, data_pid, &actual);
                if (rc != DWC2_HS_ACK) {
                    DEBUG("control xfer: data IN failed (%d)", rc);
                    return -1;
                }
                done += actual;
                if (actual < chunk) break;
            } else {
                rc = dwc2_data_out(d, data + done, chunk, data_pid);
                if (rc != DWC2_HS_ACK) {
                    DEBUG("control xfer: data OUT failed (%d)", rc);
                    return -1;
                }
                done += chunk;
            }

            data_pid ^= 1;
        }
    }

    if (data_in || !has_data) {
        rc = dwc2_data_out(d, NULL, 0, 1);
    } else {
        uint16_t actual = 0;
        rc = dwc2_data_in(d, NULL, 0, 1, &actual);
    }

    if (rc != DWC2_HS_ACK) {
        DEBUG("control xfer: status failed (%d)", rc);
        return -2;
    }

    return 0;
}
