#!/bin/bash
# Direct3D tests in two emulators at once: the stand-in GPU (default instance) and the software driver (RUN=sw). usage: start-d3d.sh [gpu|sw|both] [script.cmd] ; TREE=debug|release ; INST=name of another instance for gpu ; SLOW=microseconds per submission ; DRIVER=debug takes only the graphics drivers from that tree
P=$(cd "$(dirname "$0")/../.." && pwd); cd $P; W=${1:-both}; C=$P/tools/emu/${2:-d3dtests.cmd}; : ${TREE:=debug}; export TREE
mk() { rm -f $P/probe/$1.iso; PROGS="runtests d3d11_apitest dxgi_apitest ${MORE}" RUNFILE=$C timeout 100 tools/gpu-iso.sh $P/probe/$1.iso 2>&1 | grep -v "^Made\|^Partition"; }
# The driver straight from Mesa's build (tools/mesa-build.sh adrenod3d), so that a new one needs no new system image
new() { D=$P/toolchain/emudrv/${DRIVER:-$TREE}; mkdir -p $D; B=libernt/output-Clang-arm64-${DRIVER:-$TREE}; for f in d3d10umd/adrenod3d wgl/mesa_gallium; do n=$D/${f#*/}.dll; cp $B/dll/opengl/mesa_gallium/mesa-source/cmake-build/src/gallium/targets/$f.dll $n; toolchain/home/.local/opt/rosbe/llvm/bin/llvm-strip --strip-debug $n; $B/host-tools/bin/pefixup --checksum $n; echo "Windows/system32/${f#*/}.dll=$n"; done; }
# SLOW=microseconds that each submission takes on the stand-in GPU, 0 = done at once
slow() { [ -n "$SLOW" ] || return; F=$P/toolchain/emudrv/slow.inf; mkdir -p ${F%/*}; printf '[Version]\nSignature = "$Windows NT$"\n\n[AddReg]\nHKLM,"SYSTEM\\CurrentControlSet\\Services\\emugpu","DelayUs",0x00010001,0x%08x\n' $SLOW > $F; echo $F; }
gpu() { R="$(tools/hives.sh $P/toolchain/hives-emugpu-$TREE $P/tools/emu/adrenod3d.inf $P/tools/emu/emugpu.inf $(slow)) $(new)"; REPLACE="$R Windows/system32/drivers/emugpu.sys=$P/toolchain/emugpu-release.sys" mk test-emugpu; [ -e probe/test-emugpu.iso ] || exit 1; RUN=$INST LOGDISK=1 CPUS=${CPUS:-6} timeout 20 tools/qemu.sh start probe/test-emugpu.iso; }
sw() { mk test-d3dsw; [ -e probe/test-d3dsw.iso ] || exit 1; RUN=sw LOGDISK=1 CPUS=${CPUS:-6} timeout 20 tools/qemu.sh start probe/test-d3dsw.iso; }
case $W in gpu) gpu;; sw) sw;; *) gpu; sw;; esac
