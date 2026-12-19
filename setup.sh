#!/bin/bash

set -e

if [ "$(id -u)" -ne 0 ]; then
    echo "error: run as root"
    exit 1
fi

echo "=== usbliter8-anypi setup ==="

MODEL=$(cat /proc/device-tree/model 2>/dev/null || echo "unknown")
echo "detected: $MODEL"

echo "installing build dependencies..."
apt-get update -qq
apt-get install -y -qq build-essential

echo "building usbliter8..."
make clean
make

echo "stopping USB services..."
systemctl stop udisks2 2>/dev/null || true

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

echo ""
echo "done. run: sudo ./usbliter8"
echo "to restore USB: sudo reboot"
