#!/bin/bash
# Copies a partition of the phone's storage to a file, through the RAM U-Boot; reads only. The files are private.
# usage: part-backup.sh out.img first-sector sector-count   (decimal)
set -e
P=$(cd "$(dirname "$0")/.." && pwd); O=$1; F=$2; N=$3; S=$((512 * 2048)); T=$(mktemp -p "$(dirname "$O")"); : > "$O.part"
$P/tools/ubrun.sh "mmc dev 0" 'setenv upaddr $fastboot_addr_r' > /dev/null
while [ $N -gt 0 ]; do
  C=$((N < S ? N : S)); H=$(printf '%x %x' $F $C)
  $P/tools/ubrun.sh "mmc read \$fastboot_addr_r $H" "setenv upsize $(printf %x $((C * 512)))" "crc32 \$fastboot_addr_r $(printf %x $((C * 512)))" > "$T.log"
  tr -d '\n' < "$T.log" | grep -q 'blocks read: *OK' || { echo "read failed"; cat "$T.log"; exit 1; }
  timeout 120 fastboot get_staged "$T" > /dev/null 2>&1
  W=$(tr -d '\n' < "$T.log" | grep -o '==> [0-9a-f]\{8\}' | cut -c5-); G=$(python3 -c "import zlib,sys; c=0
for b in iter(lambda f=open(sys.argv[1],'rb'): f.read(1<<24), b''): c=zlib.crc32(b,c)
print('%08x'%c)" "$T")
  [ "$W" = "$G" ] && [ $(stat -c %s "$T") = $((C * 512)) ] || { echo "copy at $F is wrong: $W $G"; exit 1; }
  cat "$T" >> "$O.part"; F=$((F + C)); N=$((N - C))
done
rm -f "$T" "$T.log"; mv "$O.part" "$O"; ls -l "$O" | awk '{print $5,$9}'
