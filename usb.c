#include "usb.h"
#include "log.h"

#include <pthread.h>
#include <stdint.h>
#include <string.h>
#include <time.h>


enum {
    USB_CMD_NONE = 0,
    USB_CMD_BUS_INIT,
    USB_CMD_WAIT_FOR_DEVICE,
    USB_CMD_RESET_OPEN_EP0,
    USB_CMD_EXECUTE_FUNC,
    USB_CMD_QUIT
};

static struct {
    bus_t          *bus;
    pthread_t       thread;
    pthread_mutex_t mtx;
    pthread_cond_t  cmd_ready;
    pthread_cond_t  cmd_done;

    int             cmd;
    int             result;

    usb_executee_t  exec_func;
    void           *exec_ctx;
    int             running;
} g_usb;

static void *usb_thread(void *arg) {
    (void)arg;

    pthread_mutex_lock(&g_usb.mtx);
    while (1) {
        while (g_usb.cmd == USB_CMD_NONE)
            pthread_cond_wait(&g_usb.cmd_ready, &g_usb.mtx);

        int cmd = g_usb.cmd;
        int ret = -1;

        switch (cmd) {
        case USB_CMD_BUS_INIT:
            ret = 0;
            break;

        case USB_CMD_WAIT_FOR_DEVICE:
            pthread_mutex_unlock(&g_usb.mtx);
            bus_wait_for_connect(g_usb.bus);
            ret = 0;
            pthread_mutex_lock(&g_usb.mtx);
            break;

        case USB_CMD_RESET_OPEN_EP0:
            bus_reset_ep0_reopen(g_usb.bus);
            ret = 0;
            break;

        case USB_CMD_EXECUTE_FUNC:
            ret = g_usb.exec_func(g_usb.bus, g_usb.exec_ctx);
            break;

        case USB_CMD_QUIT:
            g_usb.result = 0;
            g_usb.cmd = USB_CMD_NONE;
            pthread_cond_signal(&g_usb.cmd_done);
            pthread_mutex_unlock(&g_usb.mtx);
            return NULL;
        }

        g_usb.result = ret;
        g_usb.cmd = USB_CMD_NONE;
        pthread_cond_signal(&g_usb.cmd_done);
    }
}

void usb_start(bus_t *b) {
    memset(&g_usb, 0, sizeof(g_usb));
    g_usb.bus = b;
    pthread_mutex_init(&g_usb.mtx, NULL);
    pthread_cond_init(&g_usb.cmd_ready, NULL);
    pthread_cond_init(&g_usb.cmd_done, NULL);
    g_usb.running = 1;
    pthread_create(&g_usb.thread, NULL, usb_thread, NULL);
}

void usb_stop(void) {
    if (!g_usb.running) return;

    pthread_mutex_lock(&g_usb.mtx);
    g_usb.cmd = USB_CMD_QUIT;
    pthread_cond_signal(&g_usb.cmd_ready);
    pthread_mutex_unlock(&g_usb.mtx);

    pthread_join(g_usb.thread, NULL);
    g_usb.running = 0;

    pthread_mutex_destroy(&g_usb.mtx);
    pthread_cond_destroy(&g_usb.cmd_ready);
    pthread_cond_destroy(&g_usb.cmd_done);
}

static int exec_cmd(int cmd, uint64_t timeout_us) {
    pthread_mutex_lock(&g_usb.mtx);
    g_usb.cmd = cmd;
    pthread_cond_signal(&g_usb.cmd_ready);

    if (timeout_us > 0) {
        struct timespec ts;
        clock_gettime(CLOCK_REALTIME, &ts);
        ts.tv_sec  += timeout_us / 1000000;
        ts.tv_nsec += (timeout_us % 1000000) * 1000;
        if (ts.tv_nsec >= 1000000000L) {
            ts.tv_sec++;
            ts.tv_nsec -= 1000000000L;
        }

        while (g_usb.cmd != USB_CMD_NONE) {
            int rc = pthread_cond_timedwait(&g_usb.cmd_done, &g_usb.mtx, &ts);
            if (rc != 0) {
                INFO("TIMEOUT");
                pthread_mutex_unlock(&g_usb.mtx);
                return -1;
            }
        }
    } else {
        while (g_usb.cmd != USB_CMD_NONE)
            pthread_cond_wait(&g_usb.cmd_done, &g_usb.mtx);
    }

    int ret = g_usb.result;
    pthread_mutex_unlock(&g_usb.mtx);
    return ret;
}

#define DEFAULT_TIMEOUT_US (100 * 1000)

int usb_bus_init(void) {
    return exec_cmd(USB_CMD_BUS_INIT, DEFAULT_TIMEOUT_US);
}

int usb_bus_wait_for_device(void) {
    INFO("waiting for device...");
    int ret = exec_cmd(USB_CMD_WAIT_FOR_DEVICE, 0);
    if (ret == 0)
        INFO("connected, speed = %s", g_usb.bus->dwc2->is_fullspeed ? "FS" : "LS");
    return ret;
}

int usb_bus_reset_open_ep0(void) {
    int ret = exec_cmd(USB_CMD_RESET_OPEN_EP0, DEFAULT_TIMEOUT_US);
    if (ret == 0)
        INFO("opened EP0");
    return ret;
}

int usb_bus_execute(usb_executee_t func, void *ctx, uint64_t timeout) {
    pthread_mutex_lock(&g_usb.mtx);
    g_usb.exec_func = func;
    g_usb.exec_ctx = ctx;
    pthread_mutex_unlock(&g_usb.mtx);

    return exec_cmd(USB_CMD_EXECUTE_FUNC, timeout);
}
