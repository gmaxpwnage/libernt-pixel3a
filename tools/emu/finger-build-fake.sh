#!/bin/bash
# Builds probe/finger/wbiosrvc-fake.dll: the current biometric service with the pretended sensor of finger-fake.c
set -e
P=$(cd "$(dirname "$0")/../.." && pwd); S=$P/probe/finger; F=$P/tools/emu/finger-fake.c; mkdir -p $S
cd $P; TREE=release tools/build-target.sh wbiosrvc | tail -2
cd libernt/output-Clang-arm64-release; export PATH=$P/toolchain/ninja:$PATH
C=$(ninja -t commands wbiosrvc | grep 'wbiosrvc/sensor\.c$' | sed "s#-o [^ ]*sensor\.c\.obj#-o $S/fake-sensor.obj#; s#-MF [^ ]*#-MF $S/fake-sensor.d#; s#-c [^ ]*sensor\.c#-w -I$P/libernt/base/services/wbiosrvc -c $F#; s#^: && ##")
bash -c "$C"
D=base/services/wbiosrvc/wbiosrvc.dll
L=$(ninja -t commands wbiosrvc | grep -- "-o $D" | tail -1 | sed "s#[^ ]*sensor\.c\.obj#$S/fake-sensor.obj#; s#-o $D#-o ../../probe/finger/wbiosrvc-fake.dll#; s#\([ =]\)$D#\1../../probe/finger/wbiosrvc-fake.dll#g")
bash -c "$L" > $S/link.log 2>&1 || { tail -5 $S/link.log; exit 1; }
ls -la $S/wbiosrvc-fake.dll
