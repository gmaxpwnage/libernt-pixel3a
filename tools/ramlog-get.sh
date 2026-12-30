#!/bin/bash
# The log of the phone's last run. The phone must be in the stock bootloader after the run (or in the test U-Boot already). usage: ramlog-get.sh out.txt [picture-prefix]
P=$(cd "$(dirname "$0")/.." && pwd); Z=$(mktemp)
fastboot getvar version-bootloader 2>&1 | grep -q U-Boot || IMG=${UBOOT:-$P/probe/uboot-ramtest.img} WAIT=${WAIT:-5} $P/tools/to-uboot.sh | tail -1
$P/tools/ubrun.sh "setenv upaddr ${RAMLOG:-a1a10000}" "setenv upsize 100000" | grep -v '^>'
timeout 20 fastboot get_staged $Z >/dev/null 2>&1; head -c 4 $Z | grep -q DBGC || { echo "no log there: $(head -c 16 $Z | xxd -p)"; cp $Z "$1.raw"; rm -f $Z; exit 1; }
cp $Z "$1.raw"; $P/tools/ramlog-read.py $Z "$@"; rm -f $Z
