#!/bin/bash
# Vulkan trial in the emulator with the stand-in GPU: image with the driver straight from Mesa's build, then start. usage: vk.sh [script.cmd] ; TREE=release|debug ; MORE="more programs" ; VKTREE=another tree's output folder for the Vulkan driver
P=$(cd "$(dirname "$0")/../.." && pwd); cd $P; : ${TREE:=release}; export TREE; C=$P/tools/emu/${1:-vk.cmd}; O=$P/libernt/output-Clang-arm64-$TREE; B=$P/toolchain/home/.local/opt/rosbe/llvm/bin; D=$P/toolchain/emudrv; mkdir -p $D
R="$(tools/hives.sh $P/toolchain/hives-emugpu-$TREE $P/tools/emu/adrenod3d.inf $P/tools/emu/emugpu.inf) Windows/system32/drivers/emugpu.sys=$P/toolchain/emugpu-release.sys"
V=${VKTREE:-$O}/dll/opengl/mesa_gallium/mesa-source/cmake-build/src/freedreno/vulkan; cp $V/vulkan_freedreno.dll $V/freedreno_icd.json $D/; $B/llvm-strip --strip-debug $D/vulkan_freedreno.dll; $O/host-tools/bin/pefixup --checksum $D/vulkan_freedreno.dll
R="$R Windows/system32/vulkan_freedreno.dll=$D/vulkan_freedreno.dll Windows/system32/freedreno_icd.json=$D/freedreno_icd.json"
RUN=vk tools/qemu.sh stop > /dev/null 2>&1
REPLACE="$R" PROGS="runtests vkcheck vulkan-1_apitest $MORE" RUNFILE=$C timeout 110 tools/gpu-iso.sh $P/probe/test-vk.iso 2>&1 | grep -v "^Partition\|warning\|note:\|^ *|\|^ *[0-9]* |"
RUN=vk LOGDISK=1 CPUS=${CPUS:-6} timeout 20 tools/qemu.sh start probe/test-vk.iso; date "+started %T"
