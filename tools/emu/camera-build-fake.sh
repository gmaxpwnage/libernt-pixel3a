#!/bin/bash
# probe/camerafake/camera-fake.exe: the built Camera app with the pretended camera of camera-fake.c in place of capture.c. usage: [TREE=release] camera-build-fake.sh (after build-target.sh camera)
set -e
P=$(cd "$(dirname "$0")/../.." && pwd); D=$P/probe/camerafake; mkdir -p "$D"; cd "$P/libernt/output-Clang-arm64-${TREE:-release}"
export PATH=$P/toolchain/cmake/bin:$P/toolchain/ninja:/usr/bin:/bin
A=$(ninja -t commands camera)
C=$(grep -- '-c [^ ]*/camera/capture.c' <<< "$A" | tail -1); L=$(grep 'camera.dir/capture.c.obj' <<< "$A" | grep -v -- ' -c ' | tail -1)
[ -n "$C" ] && [ -n "$L" ]
C=${C//base\/applications\/camera\/CMakeFiles\/camera.dir\/capture.c.obj/$D/fake.obj}; C=${C//$P\/libernt\/base\/applications\/camera\/capture.c/$P/tools/emu/camera-fake.c -I$P/libernt/base/applications/camera}
bash -c "$C"
L=${L//base\/applications\/camera\/CMakeFiles\/camera.dir\/capture.c.obj/$D/fake.obj}; L=${L//base\/applications\/camera\/camera.exe/../../probe/camerafake/camera-fake.exe}
bash -c "$L"; ls -la "$D/camera-fake.exe"
