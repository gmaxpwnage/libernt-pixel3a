#!/bin/bash
# Test image: the last LiberNT build plus the GPU check program on the desktop and in Startup. usage: [TREE=release] [PROGS="showbench"] [RUNFILE=/abs/tests.cmd] [REPLACE="Windows/system32/x.dll=/abs/x.dll ..."] gpu-iso.sh /abs/out.iso
# PROGS: tools/NAME.c, or a ready probe/NAME.exe. RUNFILE: a script that runs at sign-in in place of the programs (they are in X:\\Users\\Public\\Desktop)
set -e
P=$(cd "$(dirname "$0")/.." && pwd); O=$P/libernt/output-Clang-arm64-${TREE:-debug}; B=$P/toolchain/home/.local/opt/rosbe/llvm/bin
S=$P/libernt/sdk/include; T=$(mktemp -d -p $P/toolchain); trap 'rm -r $T' EXIT; cd $O
build() # name source [include dir]
{
  $B/clang --target=aarch64-w64-mingw32 -D__LIBERNT__ -D_ARM64_ -D_M_ARM64 -D_WIN64 -DWINVER=0xA00 -D_WIN32_WINNT=0xA00 ${3:+-I$3} \
    -isystem $P/toolchain/llvm/lib/clang/24/include -I$S -I$S/crt -I$S/ddk -I$S/psdk -I$S/libernt -I$S/vcruntime -I$O/sdk/include \
    -I$O/sdk/include/psdk -I$O/sdk/include/ddk -std=gnu99 -fms-extensions -nostdlibinc -fno-builtin -ffixed-x18 -O1 -Wall -c $2 -o $T/$1.obj
  $B/clang --target=aarch64-w64-mingw32 -Wl,--start-group -nostdlib -fuse-ld=lld --ld-path=$B/ld.lld -Wl,--disable-auto-import,--gc-sections \
    -Wl,--allow-multiple-definition -Wl,--subsystem,console:10.00 -Wl,-entry,mainCRTStartup -Wl,-u,_load_config_used -o $P/probe/$1.exe $T/$1.obj \
    sdk/lib/vcruntime/{liblse_atomics_um,libloadconfig,libsetjmp}.a sdk/lib/crt/{libchkstk,libmsvcrtex}.a sdk/lib/crt/CMakeFiles/oldnames.dir/oldnames.a \
    arm64-cxx-runtime/lib/windows/libclang_rt.builtins-aarch64.a $LIBS -Wl,--end-group
  $B/llvm-strip --strip-debug $P/probe/$1.exe
  host-tools/bin/pefixup --checksum $P/probe/$1.exe
}
LIBS="$(for l in msvcrt kernel32 user32 gdi32 advapi32 setupapi powrprof hid; do find dll subsystems -name "lib$l.a" -o -name "lib${l}_thunks.a" | grep "/lib$l.dir/"; done) \
  $(find dll/opengl -name 'libopengl32*.a' | grep '/libopengl32.dir/')"
# The in-tree gears test, printing to a console instead of the test harness
mkdir -p $T/wine; cp $P/tools/glcheck.h $T/wine/test.h
sed -e 's/#define RATE_MS 300/#define RATE_MS 4000/' -e 's/^    trace("%s", line);/&\n    if (strstr(name, "uncapped")) Split(dc, width, height);/' $P/libernt/modules/rostests/apitests/opengl32/wgl_gears.c > $T/glcheck.c
for f in ${PROGS:=adrenotest glcheck}; do
  if [ $f = glcheck ]; then build glcheck $T/glcheck.c $T; elif [ -e $P/tools/$f.c ]; then build $f $P/tools/$f.c; fi
done
[ ! boot/bootcd.cmake.lst -nt bootloader/image/media/files.lst ] || { echo "the file list is old: run tools/build-target.sh bootloadercd" >&2; exit 1; }
cp bootloader/image/media/files.lst $T/files.lst
for r in $REPLACE; do grep -v "^${r%%=*}=" $T/files.lst > $T/files.new; mv $T/files.new $T/files.lst; echo "$r" >> $T/files.lst; done
# OMIT_LIST: a file with parts of names, one on each line, of files to leave out
if [ -n "$OMIT_LIST" ]; then grep -v -F -f "$OMIT_LIST" $T/files.lst > $T/files.new; mv $T/files.new $T/files.lst; fi
START="ProgramData/Microsoft/Windows/Start Menu/Programs/Startup"
for f in $PROGS; do echo "Users/Public/Desktop/$f.exe=$P/probe/$f.exe"; [ -n "$RUNFILE" ] || echo "$START/$f.exe=$P/probe/$f.exe"; done >> $T/files.lst
[ -z "$RUNFILE" ] || echo "$START/run.cmd=$RUNFILE" >> $T/files.lst
cd bootloader/image
$O/host-tools/bin/mkisofs -quiet -o "$1" -iso-level 4 -relaxed-filenames -publisher "LiberNT Project" -preparer "LiberNT Project" -volid LiberNT -volset LiberNT \
  -eltorito-platform efi -eltorito-boot efi/efisys.bin -no-emul-boot -hide boot.catalog -duplicates-once -no-cache-inodes -graft-points -path-list $T/files.lst 2>&1 | grep -v Warning || :
$O/host-tools/bin/mkdiskimg -cd "$1" -signature 88ac662c -diskid 88ac662c-468d-555a-99ea-9148a4c1e024
