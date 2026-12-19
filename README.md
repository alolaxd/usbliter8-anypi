# usbliter8-anypi

usbliter8 but compatible with most other Pis

This fork replaces the original usbliter8's PIO-based USB bit-banging with direct DWC2 connectivity so it can run on most other Pis

## Supported Boards

| Board | USB Port | Status |
|-------|----------|--------|
| **Pi Zero W / Zero 2 W** | Micro-USB OTG (with OTG adapter) | ✅ Recommended |
| **Pi 3 Model A+** | USB-A port | ✅ Direct DWC2 |
| **Pi 3 Model B/B+** | USB-A ports | ⚠️ Experimental (internal hub) |
| **Pi 4 Model B** | USB-C port in host mode | ✅ Direct DWC2 |
| **Pi 5** | — | ❌ Not yet supported (xHCI via RP1) |

## Hardware Setup

### Pi Zero W

You need a **USB OTG adapter** (micro-USB male to USB-A female) plugged into the data port (not the power port) You should power the Pi via GPIO header pins if you have them or get a big adapter that can also work with power

Connect a **Lightning to USB-A** cable from the OTG adapter to the ios device

### Pi 4

Use a **USB-C to USB-A adapter** on the Pi's USB-C port. Power the Pi through the GPIO header (5V pins) since the USB-C port will be used for the exploit.

**Do NOT use the USB-A ports** because they don't go through DWC2

### Pi 3

Use any of the USB-A ports

## Building

### Native

```bash
sudo apt install build-essential
make
```

### Cross-compile

```bash
# install cross toolchain
sudo apt install gcc-arm-linux-gnueabihf

# build
make CC=arm-linux-gnueabihf-gcc

# copy to pi
scp usbliter8 pi@raspberrypi.local:~/
```

### Debug

```bash
make debug
```

## Usage

### Quick start

```bash
# run the setup script (unbinds kernel USB driver)
sudo bash scripts/setup.sh

# run the exploit in auto mode
sudo ./usbliter8
```
### Commands
- `e` — run exploit
- `r` — reset USB bus
- `q` — quit
- `h` — help

## Credits

Based on [usbliter8](https://github.com/JoshAtticus/usbliter8) by JoshAtticus.
