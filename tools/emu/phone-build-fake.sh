#!/bin/bash
# Builds the current Phone Service with pretended hardware. usage: phone-build-fake.sh
# probe/phoneui/phoneservice-fake.dll: with the radio of phone-fake-radio.c and the proximity sensor of phone-fake-sensor.c
# probe/phoneui/phoneservice-radio.dll: only the radio is pretended
set -e
P=$(cd "$(dirname "$0")/../.." && pwd); S=$P/probe/phoneui; F=$P/tools/emu/phone-fake-radio.c; mkdir -p $S
cd $P; TREE=release tools/build-target.sh phoneservice phone phonectl | tail -2
cd libernt/output-Clang-arm64-release; export PATH=$P/toolchain/ninja:$PATH
C=$(ninja -t commands phoneservice | grep 'phonesvc/radio\.c$' | sed "s#-o [^ ]*radio\.c\.obj#-o $S/fake-radio.obj#; s#-MF [^ ]*#-MF $S/fake-radio.d#; s#-c [^ ]*radio\.c#-w -I$P/libernt/base/services/phonesvc -c $F#; s#^: && ##")
[ -n "$C" ] || { echo "no command for radio.c"; exit 1; }
bash -c "$C"
G=$P/tools/emu/phone-fake-sensor.c
C=$(ninja -t commands phoneservice | grep 'sensorservice/sensor\.c$' | sed "s#-o [^ ]*sensor\.c\.obj#-o $S/fake-sensor.obj#; s#-MF [^ ]*#-MF $S/fake-sensor.d#; s#-c [^ ]*sensor\.c#-w -I$P/libernt/base/services/sensorservice -c $G#; s#^: && ##")
[ -n "$C" ] || { echo "no command for sensor.c"; exit 1; }
bash -c "$C"
D=base/services/phonesvc/phoneservice.dll
link() # name, more changes
{
  L=$(ninja -t commands phoneservice | grep -- "-o $D" | tail -1 | sed "s#[^ ]*radio\.c\.obj#$S/fake-radio.obj#; $2 s#-o $D#-o $S/$1#; s#\([ =]\)$D#\1$S/$1#g")
  bash -c "$L" > $S/link.log 2>&1 || { tail -5 $S/link.log; exit 1; }
  ls -la $S/$1
}
link phoneservice-fake.dll "s#[^ ]*sensorservice/sensor\.c\.obj#$S/fake-sensor.obj#;"
link phoneservice-radio.dll
