#!/bin/sh
# PenOS Lite boot hook. Executed by /etc/init.d/S60lombo-pen.
# exit != 0 tells S60 to skip the stock app (guliteos_test).
# exit == 0 lets the stock system start normally.
P=/sys_data/panel

# One-shot stock boot requested by the web UI. Remove it, then let stock start;
# the next reboot will return to PenOS.
if [ -f "$P/boot_stock" ]; then
  rm -f "$P/boot_stock"
  exit 0
fi

if [ -f "$P/S65usb-gadget" ]; then
  mount -o bind "$P/S65usb-gadget" /etc/init.d/S65usb-gadget 2>/dev/null
fi

ifconfig lo up 2>/dev/null || true

if [ -f "$P/boot.sh" ]; then
  setsid /bin/sh "$P/boot.sh" </dev/null >/dev/null 2>&1 &
fi

# Prevent S60 from starting guliteos_test (stock UI).
exit 1
