CC      ?= gcc
CFLAGS  := -Wall -Wextra -O2 -std=gnu11
LDFLAGS := -lpthread -lrt

# for cross-compilation from macOS/x86:
# make CC=arm-linux-gnueabihf-gcc

SRCS := main.c exploit.c bus.c usb.c dwc2.c led.c platform.c
OBJS := $(SRCS:.c=.o)
BIN  := usbliter8

.PHONY: all clean debug

all: $(BIN)

debug: CFLAGS += -DDEBUG_ENABLED=1 -g -O0
debug: $(BIN)

$(BIN): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)

%.o: %.c
	$(CC) $(CFLAGS) -c -o $@ $<

clean:
	rm -f $(OBJS) $(BIN)
