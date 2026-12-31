#!/bin/bash
# builds probe/finger/qcomfp-fake.{sys,inf}: the current fingerprint driver on the pretended hardware of finger-fake.c, for the PCI device "edu" of the emulator
set -e
P=$(cd "$(dirname "$0")/../.." && pwd); S=$P/probe/finger; F=$P/tools/emu/finger-fake.c; mkdir -p $S
cd $P; TREE=release tools/build-target.sh qcomfp qcomfpengine | tail -2
cd libernt/output-Clang-arm64-release; export PATH=$P/toolchain/ninja:$PATH; O=drivers/biometrics/qcomfp/CMakeFiles/qcomfp.dir
C=$(ninja -t commands qcomfp | grep 'qcomfp/files\.c$' | sed "s#-o [^ ]*files\.c\.obj#-o $S/fake-hardware.obj#; s#-MF [^ ]*#-MF $S/fake-hardware.d#; s#-c [^ ]*files\.c#-w -c $F#; s#^: && ##")
[ -n "$C" ] || { echo "no command for files.c"; exit 1; }
bash -c "$C"
D=drivers/biometrics/qcomfp/qcomfp.sys
L=$(ninja -t commands qcomfp | grep -- "-o $D" | tail -1 | sed "s#$O/hardware\.c\.obj#$S/fake-hardware.obj#; s#$O/\(files\|capture\|secure\|service\|finger\|keeper\)\.c\.obj##g; s#$O/fake#fake#; s#-o $D#-o $S/qcomfp-fake.sys#; s#\([ =]\)$D#\1$S/qcomfp-fake.sys#g; s#$S/fake-hardware.obj#$S/fake-hardware.obj $O/capture.c.obj#; s#$PWD/$D#$S/qcomfp-fake.sys#g; s#$PWD/symbols/qcomfp.sys#$S/qcomfp-fake.dbg#g")
bash -c "$L" > $S/link.log 2>&1 || { tail -5 $S/link.log; exit 1; }
sed 's#FDT\\fpc_fpc1022#PCI\\VEN_1234\&DEV_11E8#; s#\r*$#\r#' $P/libernt/drivers/biometrics/qcomfp/qcomfp.inf | iconv -t UTF-16 > $S/qcomfp-fake.inf; iconv -f UTF-16 $S/qcomfp-fake.inf | grep -q 'PCI.VEN_1234&DEV_11E8' || { echo "no device in the INF"; exit 1; }
ls -la $S/qcomfp-fake.sys
