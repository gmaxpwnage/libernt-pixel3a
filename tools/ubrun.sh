#!/bin/bash
# Commands in the phone's RAM U-Boot, with their output. usage: ubrun.sh "command" ...   (64 characters each at most)
timeout 20 fastboot oem console >/dev/null 2>&1
for c; do timeout 20 fastboot oem "run:$c" 2>&1 | grep -a FAILED; echo "> $c"; timeout 20 fastboot oem console 2>&1 | tr -d '\r' | sed -n 's/^(bootloader) *//p'; done
