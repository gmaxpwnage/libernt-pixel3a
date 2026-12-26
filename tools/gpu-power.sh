#!/bin/bash
# In RAM U-Boot: GPU step G1a - bus clocks, GPU CX power domain and the 200 MHz GMU clock. Prints each value as it goes.
# GCC 0x100000, GPU clock controller 0x5090000 (offsets as in the SDM845 clock layout).
rd() { fastboot oem console >/dev/null 2>&1; timeout 15 fastboot oem "run:md.l $1 1" >/dev/null 2>&1 || { echo "DEAD at read $1" >&2; exit 1; }
  timeout 15 fastboot oem console 2>&1 | tr -d '\r' | sed -n 's/^(bootloader) *[0-9a-f]\{8,16\}: \([0-9a-f]\{8\}\).*/\1/p' | head -1; }
wr() { timeout 15 fastboot oem "run:mw.l $1 $2" 2>&1 | grep -q FAILED && { echo "DEAD at write $1"; exit 1; }; }
or_() { v=$(rd $1) || exit 1; n=$(printf %08x $((0x$v | 0x$2))); wr $1 $n; r=$(rd $1) || exit 1; echo "$3 ($1): $v -> $n reads $r"; }
fastboot getvar version-bootloader 2>&1 | grep -q U-Boot || { echo "phone is not in U-Boot"; exit 1; }
or_ 171004 1 "GPU config bus clock"
or_ 152004 18000 "GPLL0 to GPU"
or_ 144038 1 "GPU memory AXI clock"
or_ 17100c 1 "GPU memory network clock"
or_ 171018 1 "GPU snoop clock"
for a in 509106c 5091540 509100c 5091010 5091508 5091098 509109c 5091120 5091124; do v=$(rd $a) || exit 1; echo "before $a = $v"; done
v=$(rd 509106c) || exit 1; wr 509106c $(printf %08x $((0x$v & ~7))); s=$(rd 5091540) || exit 1
echo "CX domain: control $(rd 509106c), status $s (bit 31 = on)"
[ $((0x$s >> 31)) = 1 ] || { echo "CX domain is off"; exit 1; }
or_ 509109c 1 "GPU crystal clock"
wr 5091124 602; wr 5091120 1; echo "GMU clock source: cmd $(rd 5091120), cfg $(rd 5091124)"
or_ 5091098 ff1 "GMU clock"
echo "GMU registers:"; for a in 507e000 507e004 507e070 508ec0c 506d000 5071000; do v=$(rd $a) || exit 1; echo "  $a = $v"; done
