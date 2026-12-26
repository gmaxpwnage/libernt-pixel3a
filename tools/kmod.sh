#!/bin/bash
# A kernel driver outside the source tree, built like the in-tree qcomadreno.sys. usage: [TREE=release] kmod.sh /abs/out.sys source.c... (in-tree sources by path)
set -e
P=$(cd "$(dirname "$0")/.." && pwd); O=$P/libernt/output-Clang-arm64-${TREE:-debug}; B=$P/toolchain/home/.local/opt/rosbe/llvm/bin; OUT=$1; shift
T=$(mktemp -d -p $P/toolchain); trap 'rm -r $T' EXIT; cd $O
V() { sed -n '/^build drivers\/directx\/qcomadreno\/CMakeFiles\/qcomadreno.dir\/client.c.obj/,/^$/p' build.ninja | sed -n "s/^  $1 = //p"; }
for s; do n=$(basename $s .c); echo "$(V DEFINES) $(V FLAGS) $(V INCLUDES) -I$P/libernt/drivers/directx/qcomadreno" | xargs $B/clang --target=aarch64-w64-mingw32 -isystem $P/toolchain/llvm/lib/clang/24/include -c $s -o $T/$n.obj; done
$B/clang --target=aarch64-w64-mingw32 -Wl,--start-group -nostdlib -fuse-ld=lld --ld-path=$B/ld.lld -Wl,--enable-auto-image-base,--disable-auto-import -Wl,--disable-stdcall-fixup -Wl,--allow-multiple-definition \
  -Wl,--subsystem,native:10.00 -Wl,-entry,DriverEntry -Wl,--image-base,0x140000000 -Wl,--exclude-all-symbols,-file-alignment=0x1000,-section-alignment=0x1000 -Wl,/driver -shared -o $OUT $T/*.obj \
  sdk/lib/vcruntime/liblse_atomics_km.a sdk/lib/crt/libchkstk.a arm64-cxx-runtime/lib/windows/libclang_rt.builtins-aarch64.a sdk/lib/vcruntime/libsetjmp.a sdk/lib/drivers/fdtdrv/libfdtdrv.a sdk/lib/pseh/libpseh.a \
  ntos/CMakeFiles/libntoskrnl.dir/libntoskrnl.a hal/halarm/CMakeFiles/libhal.dir/libhal.a sdk/lib/drivers/fdtdrv/libfdtnode.a ntos/CMakeFiles/libntoskrnl.dir/libntoskrnl_thunks.a sdk/lib/crt/libmemcmp.a hal/halarm/CMakeFiles/libhal.dir/libhal_thunks.a -Wl,--end-group
cp $OUT ${OUT%.sys}.sym; $B/llvm-strip --strip-debug $OUT; host-tools/bin/pefixup --kernelmodedriver $OUT; ls -la $OUT
