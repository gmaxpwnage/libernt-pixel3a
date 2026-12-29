#!/bin/bash
# Builds probe/phoneui/phoneservice-fake.dll: the current Phone Service with the pretended radio of phone-fake-radio.c. usage: phone-build-fake.sh
set -e
P=$(cd "$(dirname "$0")/../.." && pwd); S=$P/probe/phoneui; F=$P/tools/emu/phone-fake-radio.c; mkdir -p $S
cd $P; TREE=release tools/build-target.sh phoneservice phone phonectl | tail -2
cd libernt/output-Clang-arm64-release; export PATH=$P/toolchain/ninja:$PATH
C=$(ninja -t commands phoneservice | grep 'phonesvc/radio\.c$' | sed "s#-o [^ ]*radio\.c\.obj#-o $S/fake-radio.obj#; s#-MF [^ ]*#-MF $S/fake-radio.d#; s#-c [^ ]*radio\.c#-w -I$P/libernt/base/services/phonesvc -c $F#; s#^: && ##")
[ -n "$C" ] || { echo "no command for radio.c"; exit 1; }
bash -c "$C"
D=base/services/phonesvc/phoneservice.dll
L=$(ninja -t commands phoneservice | grep -- "-o $D" | tail -1 | sed "s#[^ ]*radio\.c\.obj#$S/fake-radio.obj#; s#-o $D#-o $S/phoneservice-fake.dll#; s#\([ =]\)$D#\1$S/phoneservice-fake.dll#g")
bash -c "$L" > $S/link.log 2>&1 || { tail -5 $S/link.log; exit 1; }
ls -la $S/phoneservice-fake.dll
