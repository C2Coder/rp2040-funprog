#!/bin/sh
# Run with sudo: lets the logged-in user access the funprog HID device.
set -e
rm -f /etc/udev/rules.d/99-funprog.rules
cat > /etc/udev/rules.d/70-funprog.rules <<'R'
KERNEL=="hidraw*", SUBSYSTEM=="hidraw", ATTRS{idVendor}=="1206", ATTRS{idProduct}=="5d10", MODE="0660", TAG+="uaccess"
R
udevadm control --reload-rules
udevadm trigger --subsystem-match=hidraw
