#pragma once

#include <stdint.h>
#include <stdbool.h>

#define GOTGCTL     0x000
#define GAHBCFG     0x008
#define GUSBCFG     0x00C
#define GRSTCTL     0x010
#define GINTSTS     0x014
#define GINTMSK     0x018
#define GRXSTSP     0x020
#define GRXFSIZ     0x024
#define GNPTXFSIZ   0x028
#define GNPTXSTS    0x02C
#define GHWCFG2     0x048
#define HPTXFSIZ    0x100

#define HCFG        0x400
#define HFIR        0x404
#define HFNUM       0x408
#define HPTXSTS     0x410
#define HAINT       0x414
#define HAINTMSK    0x418
#define HPRT        0x440

#define HCCHAR(n)    (0x500 + (n) * 0x20)
#define HCSPLT(n)    (0x504 + (n) * 0x20)
#define HCINT(n)     (0x508 + (n) * 0x20)
#define HCINTMSK(n)  (0x50C + (n) * 0x20)
#define HCTSIZ(n)    (0x510 + (n) * 0x20)
#define HCDMA(n)     (0x514 + (n) * 0x20)

#define DFIFO(n)     (0x1000 + (n) * 0x1000)

#define GAHBCFG_GLBLINTRMSK  (1 << 0)

#define GUSBCFG_FORCEHSTMODE (1 << 29)
#define GUSBCFG_FORCEDEVMODE (1 << 30)
#define GUSBCFG_PHYIF        (1 << 3)

#define GRSTCTL_CSFTRST      (1 << 0)
#define GRSTCTL_AHBIDLE      (1 << 31)

#define GINTSTS_CURMOD       (1 << 0)
#define GINTSTS_SOF          (1 << 3)
#define GINTSTS_RXFLVL       (1 << 4)
#define GINTSTS_HCHINT       (1 << 25)
#define GINTSTS_PRTINT       (1 << 24)

#define GRXSTSP_CHNUM_MASK   0xF
#define GRXSTSP_BCNT_SHIFT   4
#define GRXSTSP_BCNT_MASK    (0x7FF << 4)
#define GRXSTSP_PKTSTS_SHIFT 17
#define GRXSTSP_PKTSTS_MASK  (0xF << 17)

#define HPRT_PRTCONNSTS     (1 << 0)
#define HPRT_PRTCONNDET     (1 << 1)
#define HPRT_PRTENA         (1 << 2)
#define HPRT_PRTENCHNG      (1 << 3)
#define HPRT_PRTOVRCURRACT  (1 << 4)
#define HPRT_PRTOVRCURRCHNG (1 << 5)
#define HPRT_PRTRES         (1 << 6)
#define HPRT_PRTSUSP        (1 << 7)
#define HPRT_PRTRST         (1 << 8)
#define HPRT_PRTLNSTS_SHIFT 10
#define HPRT_PRTLNSTS_MASK  (3 << 10)
#define HPRT_PRTPWR         (1 << 12)
#define HPRT_PRTSPD_SHIFT   17
#define HPRT_PRTSPD_MASK    (3 << 17)
#define HPRT_W1C_MASK       (HPRT_PRTCONNDET | HPRT_PRTENA | HPRT_PRTENCHNG | HPRT_PRTOVRCURRCHNG)

#define HCCHAR_MPS_MASK     0x7FF
#define HCCHAR_EPNUM_SHIFT  11
#define HCCHAR_EPDIR_IN     (1 << 15)
#define HCCHAR_LSPDDEV     (1 << 17)
#define HCCHAR_EPTYPE_SHIFT 18
#define HCCHAR_DEVADDR_SHIFT 22
#define HCCHAR_ODDFRM       (1 << 29)
#define HCCHAR_CHDIS        (1 << 30)
#define HCCHAR_CHEN         (1u << 31)

#define HCTSIZ_XFERSIZE_MASK  0x7FFFF
#define HCTSIZ_PKTCNT_SHIFT   19
#define HCTSIZ_PID_SHIFT      29
#define HCTSIZ_PID_DATA0      (0 << 29)
#define HCTSIZ_PID_DATA2      (1 << 29)
#define HCTSIZ_PID_DATA1      (2u << 29)
#define HCTSIZ_PID_SETUP      (3u << 29)

#define HCINT_XFERCOMPL  (1 << 0)
#define HCINT_CHHLTD     (1 << 1)
#define HCINT_AHBERR     (1 << 2)
#define HCINT_STALL      (1 << 3)
#define HCINT_NAK        (1 << 4)
#define HCINT_ACK        (1 << 5)
#define HCINT_NYET       (1 << 6)
#define HCINT_XACTERR    (1 << 7)
#define HCINT_BBLERR     (1 << 8)
#define HCINT_FRMOVRUN   (1 << 9)
#define HCINT_DATATGLERR (1 << 10)

#define HCFG_FSLSPCLKSEL_MASK  0x3
#define HCFG_FSLSPCLKSEL_48    1
#define HCFG_FSLSSUPP          (1 << 2)

#define HPRT_SPD_HS  0
#define HPRT_SPD_FS  1
#define HPRT_SPD_LS  2

typedef struct {
    volatile uint32_t *regs;
    int                mem_fd;
    bool               is_fullspeed;
    uint8_t            dev_address;
    uint8_t            maxpacket0;
} dwc2_t;

int  dwc2_init(dwc2_t *d, uint32_t phys_base);
void dwc2_deinit(dwc2_t *d);

int  dwc2_port_power(dwc2_t *d, bool on);
int  dwc2_wait_connect(dwc2_t *d);
bool dwc2_is_connected(dwc2_t *d);
int  dwc2_port_reset(dwc2_t *d, uint32_t hold_ms);

#define DWC2_TOKEN_SETUP  0
#define DWC2_TOKEN_OUT    1
#define DWC2_TOKEN_IN     2

#define DWC2_HS_ACK     0
#define DWC2_HS_NAK     1
#define DWC2_HS_STALL   2
#define DWC2_HS_TIMEOUT 3
#define DWC2_HS_ERROR   4

int dwc2_setup_xfer(dwc2_t *d, const void *data, uint16_t len);
int dwc2_data_out(dwc2_t *d, const void *data, uint16_t len, int pid);
int dwc2_data_in(dwc2_t *d, void *data, uint16_t len, int pid, uint16_t *actual);
int dwc2_control_xfer(dwc2_t *d, const uint8_t setup[8],
                      uint8_t *data, uint16_t data_len,
                      bool data_in, uint32_t timeout_ms);
