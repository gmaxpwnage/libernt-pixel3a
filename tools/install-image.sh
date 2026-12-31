#!/bin/bash
# LiberNT for the phone's own storage: OUT/vendor_b.img (boot files, FAT) and OUT/system_b.img (Windows folder, NTFS). Without firmware, which fwimport.exe takes from the phone at the first start. The boot files name the partition and disk of this one phone.
# usage: [SWAP="Windows/path=/abs/file ..."] [MORE="program ..."] [SCRIPT=/abs/script.cmd] install-image.sh outdir [extra.inf ...]
# SCRIPT runs at sign-in and gets ramlog.sys, as in auto-image.sh; without it the image is for normal use
set -e
P=$(cd "$(dirname "$0")/.." && pwd); cd $P; mkdir -p "$1"; OUT=$(realpath "$1"); shift; export TREE=release
O=$P/libernt/output-Clang-arm64-release; H=$O/host-tools/bin; B=$P/toolchain/home/.local/opt/rosbe/llvm/bin; D=$OUT/work; mkdir -p $D/hives
tools/build-target.sh bootmgfw winload preinstall_files preinstall_list bootloaderstandardbcd > $D/build.log 2>&1 || { tail $D/build.log; exit 1; }
# Boot store: the partition that Windows starts from is this phone's system_b
python3 -I - $P/device-dump/partitions/gpt-primary.bin $O/bootloader/image/standard/bcd.inf $D/bcd.inf <<'E2'
import re, sys
g = open(sys.argv[1], 'rb').read(); disk = g[512 + 56:512 + 72]
part = next(e[16:32] for e in (g[1024 + 128 * i:1152 + 128 * i] for i in range(72)) if e[56:].decode('utf-16le').rstrip('\0') == 'system_b')
z = bytes(8); dev = z + z + bytes([6, 0, 0, 0, 0, 0, 0, 0, 0x48, 0, 0, 0, 0, 0, 0, 0]) + part + z + disk + z + z
t, n = re.subn(r'(\{354fa6e5-[^\n]*\\(?:11|21)000001","Element",0x1,)[^\n]*', lambda m: m[1] + ','.join('%02x' % b for b in dev), open(sys.argv[2]).read())
assert n == 2, n
open(sys.argv[3], 'w').write(t)
E2
# UNSIGNED=1, for the emulator only: starts drivers that are not in the build's catalog (nointegritychecks)
[ -z "$UNSIGNED" ] || echo 'BCD,"BCD00000000\Objects\{354fa6e5-5e45-49af-91bf-1fd2754e470a}\Elements\16000048","Element",0x1,01' >> $D/bcd.inf
$H/utf16le $D/bcd.inf $D/bcd16.inf; $H/mkhive -h:BCD -u -d:$D $D/bcd16.inf > $D/bcd.log
rm -f $OUT/vendor_b.img $OUT/system_b.img
$H/fatten $OUT/vendor_b.img -format 1572864 fat32 LIBERNTBOOT -mkdir EFI -mkdir EFI/BOOT -mkdir EFI/LiberNT -mkdir EFI/LiberNT/Boot \
  -add $(ls $O/bootloader/bootmgfw.efi $O/bootloader/*/bootmgfw.efi 2>/dev/null | head -1) EFI/BOOT/bootaa64.efi -add $(ls $O/bootloader/bootmgfw.efi $O/bootloader/*/bootmgfw.efi 2>/dev/null | head -1) EFI/LiberNT/Boot/bootmgfw.efi -add $D/BCD EFI/LiberNT/Boot/BCD
# Registry of an installed system, plus the extra INFs
I="$*"; [ -z "$SCRIPT" ] || I="$P/tools/ramlog/ramlog.inf $P/tools/ramlog/phone.inf $I"
(cd $O; $H/mkhive -h:SYSTEM,SOFTWARE,DEFAULT,SAM,SECURITY -d:$D/hives boot/bootdata/registry.inf $P/libernt/image/data/{preinstall,caroots,app_launcher,hiveinst}.inf boot/bootdata/comreg.inf $I > $D/hives.log 2>&1) || { tail -5 $D/hives.log; exit 1; }
R="$SWAP"; for h in system software default sam security; do R="$R Windows/system32/config/$h=$D/hives/$h"; done
for f in d3d10umd/adrenod3d wgl/mesa_gallium; do n=${f#*/}.dll; cp $O/dll/opengl/mesa_gallium/mesa-source/cmake-build/src/gallium/targets/$f.dll $D/$n; $B/llvm-strip --strip-debug $D/$n; $H/pefixup --checksum $D/$n; R="$R Windows/system32/$n=$D/$n"; done
if [ -n "$SCRIPT" ]; then
  R="$R Windows/system32/drivers/ramlog.sys=$P/toolchain/ramlog-release.sys ProgramData/Microsoft/Windows/Start@Menu/Programs/Startup/run.cmd=$SCRIPT"
  for f in runtests $MORE; do R="$R Users/Public/Desktop/$f.exe=$P/probe/$f.exe"; done
fi
cp $O/boot/preinstall.effective.lst $D/files.lst
for r in $R; do r=${r//@/ }; grep -v -i -F "${r%%=*}=" $D/files.lst > $D/files.new || :; mv $D/files.new $D/files.lst; echo "$r" >> $D/files.lst; done
$H/ntfsimg --format $OUT/system_b.img 6381568 7832576 8 LiberNT > $D/ntfs.log
$H/ntfsimg --short-names --addfiles $OUT/system_b.img $D/files.lst >> $D/ntfs.log
$H/ntfsimg --apply-security $OUT/system_b.img libernt/image/data/filesecurity.txt >> $D/ntfs.log
[ $(stat -c %s $OUT/vendor_b.img) = $((1572864 * 512)) ] && [ $(stat -c %s $OUT/system_b.img) = $((6381568 * 512)) ] || { echo "wrong size"; exit 1; }
ls -ls $OUT/*.img
