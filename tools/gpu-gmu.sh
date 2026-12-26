#!/bin/bash
# In RAM U-Boot after gpu-power.sh: GPU step G1b - load the GMU firmware into its memory and start the processor.
P=$(cd "$(dirname "$0")/.." && pwd); FW=$P/device-dump/gpu/firmware/a630_gmu.bin
run() { timeout 15 fastboot oem "run:$1" 2>&1 | grep -q FAILED && { echo "failed: $1"; exit 1; }; }
rd() { fastboot oem console >/dev/null 2>&1; run "md.l $1 ${2:-1}"
  timeout 15 fastboot oem console 2>&1 | tr -d '\r' | sed -n 's/^(bootloader) *[0-9a-f]\{8,16\}: \([0-9a-f ]\{8,35\}\).*/\1/p' | tr '\n' ' '; }
fastboot getvar version-bootloader 2>&1 | grep -q U-Boot || { echo "phone is not in U-Boot"; exit 1; }
[ "$(rd 507e000 | tr -d ' ')" = 00000001 ] || { echo "GMU is not powered and held in reset"; exit 1; }
echo "GPU SMMU control: $(rd 5040000)"
fastboot stage $FW 2>&1 | tail -1
run "cp.l \$fastboot_addr_r 506d000 2000"
fastboot oem console >/dev/null 2>&1
timeout 15 fastboot oem "run:cmp.l \$fastboot_addr_r 506d000 2000" >/dev/null 2>&1; echo "copy check: $(fastboot oem console 2>&1 | grep -iE 'same|word|byte')"
echo "firmware version: $(rd 5074fe0)"
run "mw.l 507e730 1"            # memory retention
run "mw.l 507e070 0"            # init result
run "mw.l 507e004 2"            # boot configuration
run "mw.l 508ec44 800280a0"     # register range the fence protects
run "mw.l 507e0b4 4052"         # processor configuration
run "mw.l 507e608 06015100"     # chip id 6.1.5.1
run "mw.l 507d03c 1"; run "mw.l 507d000 1"; run "mw.l 507d004 1"   # bus, instruction and data cache configuration
run "mw.l 507e404 0"; run "mw.l 507e000 0"
sleep 0.2
echo "init result after start: $(rd 507e070)  (babeface or 100 = started)"
echo "reset: $(rd 507e000) busy: $(rd 507e068) HFI status: $(rd 507e600)"
