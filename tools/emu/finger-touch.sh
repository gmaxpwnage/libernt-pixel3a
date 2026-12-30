#!/bin/bash
# A touch of the pretended sensor (finger-fake.c) in the emulator. usage: finger-touch.sh new | finger-touch.sh FINGER (0: cannot be read)
# Start the emulator with: -drive if=none,id=finger,format=raw,file=probe/finger/touch.img,cache=unsafe -device virtio-blk-pci,drive=finger
F=$(cd "$(dirname "$0")/../.." && pwd)/probe/finger/touch.img
if [ "$1" = new ]; then truncate -s 0 $F; truncate -s 1M $F; N=1; W=0; else N=$(($(head -c 64 $F | tr -d '\0' | cut -d' ' -f2) + 1)); W=$1; fi
printf 'FAKEFINGER %-8d %d\n' $N $W | dd of=$F conv=notrunc status=none; head -c 24 $F
