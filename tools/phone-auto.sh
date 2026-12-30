#!/bin/bash
# One unattended round on the phone: test U-Boot, image made by auto-image.sh, wait until it has restarted, fetch its log.
# usage: phone-auto.sh image.iso out.log [picture-prefix]   (LIMIT=minutes, default 24; the image's own limit is 20)
P=$(cd "$(dirname "$0")/.." && pwd); cd $P; I=$1; O=$2; shift 2; set -o pipefail
{ timeout 3 fastboot getvar version-bootloader 2>&1 | grep U-Boot || IMG=${UBOOT:-$P/probe/uboot-ramtest.img} WAIT=${WAIT:-20} timeout 100 tools/to-uboot.sh | tail -1; } && timeout 200 tools/boot-iso.sh $I prepare | tail -3 || { echo "could not start"; exit 1; }
# The next restart ends in the stock bootloader; an old log must not look like a new one
tools/ubrun.sh "mw.l ${RAMLOG:-a1a10000} 0 4" "dcache flush" "pmic dev pmic@0" "pmic write 0x88f 0x04" | grep -v '^>'
STAGED=1 timeout 60 tools/boot-iso.sh $I | tail -2; date "+launched %T"; T=$SECONDS; sleep 15
while [ $((SECONDS - T)) -lt $((${LIMIT:-24} * 60)) ]; do
  case "$(timeout 3 fastboot getvar version-bootloader 2>&1 | head -1)" in *b4s4*) date "+back in the stock bootloader %T, after $((SECONDS - T)) s"; tools/ramlog-get.sh $O "$@"; exit;; *U-Boot*) echo "still in U-Boot"; exit 1;; esac; sleep 2
done
echo "did not come back"; exit 1
