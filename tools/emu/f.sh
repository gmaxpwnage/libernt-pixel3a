#!/bin/bash
# Drives the emulator that finger-disk.sh starts: f.sh type "text" | click x,y | touch N | shot name | wait s  (several in a row)
P=$(cd "$(dirname "$0")/../.." && pwd); R=$P/toolchain/qemu-run-finger
while [ $# -gt 0 ]; do case $1 in
type) python3 -I $P/tools/emu/type.py $R/monitor "$2";; click) python3 -I $P/tools/emu/phone-mouse.py $R/qmp "$2";;
touch) $P/tools/emu/finger-touch.sh "$2" > /dev/null;; wait) sleep "$2";;
shot) RUN=finger $P/tools/qemu.sh shot $P/probe/finger/$2.png > /dev/null;; esac; shift 2; done
