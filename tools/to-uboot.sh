#!/bin/sh
# Take the phone from Android or the stock bootloader into the RAM-booted U-Boot.  IMG=other.img for another U-Boot
P=$(cd "$(dirname "$0")/.." && pwd); n=0
while [ $n -lt ${WAIT:-90} ]; do
  if adb devices | grep -q 'device$'; then adb reboot bootloader; sleep 4
  elif fastboot devices | grep -q "^${SERIAL:-.}"; then break; fi
  sleep 1; n=$((n+1))
done
fastboot devices | grep -q "^${SERIAL:-.}" || { echo "phone not found"; exit 1; }
fastboot boot ${IMG:-$P/probe/uboot-ram.img} 2>&1 | grep Booting; sleep 3; n=0
while [ $n -lt 25 ]; do fastboot devices | grep -q . && break; sleep 1; n=$((n+1)); done
fastboot getvar version-bootloader 2>&1 | head -1
