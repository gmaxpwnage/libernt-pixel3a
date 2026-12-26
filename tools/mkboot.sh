#!/bin/sh
# usage: mkboot.sh u-boot.bin out.img   (stock DTB wrapper, see docs/booting.md)
P=$(cd "$(dirname "$0")/.." && pwd); T=$(mktemp); [ -e $P/probe/rd.gz ] || head -c 4096 /dev/zero | gzip -9 > $P/probe/rd.gz; lz4 -q -f -9 "$1" "$T"
mkbootimg --header_version 2 --dtb_offset 0x1f00000 --pagesize 4096 --base 0x0 --kernel_offset 0x8000 --ramdisk_offset 0x1000000 --tags_offset 0x100 --kernel "$T" --dtb $P/probe/stock0.dtb --ramdisk $P/probe/rd.gz -o "$2"; rm -f "$T"
