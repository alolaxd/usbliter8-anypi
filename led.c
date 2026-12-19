#include "led.h"
#include "log.h"

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <string.h>
#include <pthread.h>


#define ACT_LED_PATH "/sys/class/leds/ACT/brightness"

static struct {
    int         fd;
    int         available;
    pthread_t   blink_thread;
    int         blink_active;
    int         blink_period_ms;
} led_ctx;

static void led_write(int on) {
    if (!led_ctx.available) return;
    const char *val = on ? "1" : "0";
    lseek(led_ctx.fd, 0, SEEK_SET);
    (void)write(led_ctx.fd, val, 1);
}

static void *blink_thread_fn(void *arg) {
    (void)arg;
    int state = 0;
    while (led_ctx.blink_active) {
        led_write(state);
        state = !state;
        usleep(led_ctx.blink_period_ms * 1000);
    }
    return NULL;
}

static void stop_blink(void) {
    if (led_ctx.blink_active) {
        led_ctx.blink_active = 0;
        pthread_join(led_ctx.blink_thread, NULL);
    }
}

static void start_blink(int period_ms) {
    stop_blink();
    led_ctx.blink_active = 1;
    led_ctx.blink_period_ms = period_ms;
    pthread_create(&led_ctx.blink_thread, NULL, blink_thread_fn, NULL);
}

void led_init(void) {
    FILE *f = fopen("/sys/class/leds/ACT/trigger", "w");
    if (f) {
        fprintf(f, "none");
        fclose(f);
    }

    led_ctx.fd = open(ACT_LED_PATH, O_WRONLY);
    led_ctx.available = (led_ctx.fd >= 0);

    if (!led_ctx.available)
        DEBUG("ACT LED not available, using stdout only");
}

void led_set_state(int state) {
    stop_blink();

    switch (state) {
    case LED_STATE_BOOTING:
        INFO("[LED] booting");
        start_blink(200);
        break;
    case LED_STATE_IDLE:
        INFO("[LED] idle");
        led_write(1);
        break;
    case LED_STATE_RUNNING:
        INFO("[LED] running");
        start_blink(100);
        break;
    case LED_STATE_SUCCESS:
        INFO("[LED] success");
        led_write(1);
        break;
    case LED_STATE_ERROR:
        INFO("[LED] error");
        led_write(0);
        break;
    }
}
