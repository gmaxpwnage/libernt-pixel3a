#!/bin/bash
# Test image that runs a script at sign-in, logs to RAM and restarts by itself. usage: [TREE=release] [MORE="extra programs"] auto-image.sh phone|emu out.iso script.cmd [extra.inf...]
# FILES: more files for the desktop folder (absolute paths). phone: ramlog.sys writes to Android's crash log memory and drives the watchdog; emu: stand-in GPU, log in ordinary memory
set -e
P=$(cd "$(dirname "$0")/.." && pwd); cd $P; W=$1; OUT=$(realpath -m "$2"); C=$(realpath "$3"); shift 3; : ${TREE:=release}; export TREE
O=$P/libernt/output-Clang-arm64-$TREE; B=$P/toolchain/home/.local/opt/rosbe/llvm/bin; D=$P/toolchain/auto-$W-$TREE; mkdir -p $D
[ $W = emu ] && I="$P/tools/emu/emugpu.inf $P/tools/ramlog/ramlog.inf $P/tools/ramlog/emu.inf" || I="$P/tools/ramlog/ramlog.inf $P/tools/ramlog/phone.inf"
R="$(tools/hives.sh $D/hives $I "$@") Windows/system32/drivers/ramlog.sys=$P/toolchain/ramlog-release.sys"
[ $W = emu ] && R="$R Windows/system32/drivers/emugpu.sys=$P/toolchain/emugpu-release.sys"
# The drivers straight from Mesa's build
for f in d3d10umd/adrenod3d wgl/mesa_gallium; do n=${f#*/}.dll; cp $O/dll/opengl/mesa_gallium/mesa-source/cmake-build/src/gallium/targets/$f.dll $D/$n; cp $D/$n $D/${n%.dll}.sym; $B/llvm-strip --strip-debug $D/$n; $O/host-tools/bin/pefixup --checksum $D/$n; R="$R Windows/system32/$n=$D/$n"; done
for r in $SWAP; do R="$R $r"; done # SWAP: more files to replace, as Windows/path=/absolute/file
for f in $FILES; do R="$R Users/Public/Desktop/${f##*/}=$f"; done
REPLACE="$R" PROGS="runtests adrenotest glcheck d3d11_apitest dxgi_apitest $MORE" RUNFILE=$C timeout 200 tools/gpu-iso.sh $OUT 2>&1 | grep -v "^Partition\|warning\|note:\|^ *|\|^ *[0-9]* |" || :
ls -la $OUT
