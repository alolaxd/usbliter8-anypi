#!/bin/bash
# setup helper for usbliter8-zerow
# unbinds the kernel USB driver and configures the system
# run as root

set -e

if [ "$(id -u)" -ne 0 ]; then
    echo "error: run as root"
    exit 1
fi

echo "=== usbliter8-zerow setup ==="

# detect pi model
MODEL=$(cat /proc/device-tree/model 2>/dev/null || echo "unknown")
echo "detected: $MODEL"

# stop USB services
echo "stopping USB services..."
systemctl stop udisks2 2>/dev/null || true

# unbind kernel drivers
echo "unbinding kernel USB drivers..."
for d in /sys/bus/platform/drivers/dwc_otg/*/; do
    if [ -d "$d" ]; then
        DEVNAME=$(basename "$d")
        echo "$DEVNAME" > /sys/bus/platform/drivers/dwc_otg/unbind 2>/dev/null || true
    fi
done

for d in /sys/bus/platform/drivers/dwc2/*/; do
    if [ -d "$d" ]; then
        DEVNAME=$(basename "$d")
        echo "$DEVNAME" > /sys/bus/platform/drivers/dwc2/unbind 2>/dev/null || true
    fi
done

modprobe -r dwc2 2>/dev/null || true
modprobe -r dwc_otg 2>/dev/null || true

echo "done. kernel USB driver unloaded."
echo ""
echo "you can now run: sudo ./usbliter8"
echo ""
echo "to restore USB after you're done: sudo reboot"
