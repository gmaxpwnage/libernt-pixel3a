#!/bin/bash
# Does the crash log memory survive a restart? With the phone in probe/uboot-ramtest.img: writes a record there, restarts, and reads it back in Android.
# usage: ram-survive.sh "restart command" ["command before it"...]
P=$(cd "$(dirname "$0")/.." && pwd); T="LiberNT survived $(date +%H%M%S)"; H=$(printf '%s\n' "$T" | xxd -p | tr -d '\n'); L=$(( ${#H} / 2 )); R=$1; shift
while [ $(( ${#H} % 8 )) != 0 ]; do H=${H}0a; done
c=("mw.l a1890000 43474244" "mw.l a1890004 $(printf %x $L)" "mw.l a1890008 $(printf %x $L)"); a=$((0xa189000c))
for ((i = 0; i < ${#H}; i += 8)); do w=${H:i:8}; c+=("mw.l $(printf %x $a) ${w:6:2}${w:4:2}${w:2:2}${w:0:2}"); a=$((a + 4)); done
$P/tools/ubrun.sh "${c[@]}" "dcache flush" "md.b a1890000 30" "$@" | tail -12
echo "written: $T; restarting with: $R"; timeout 10 fastboot oem "run:$R" >/dev/null 2>&1; date +%T
WAIT=${WAIT:-120} $P/tools/pstore-get.sh $P/pstore.txt; date +%T; echo "read: $(head -c 200 $P/pstore.txt | tr -cd '[:print:]')"
