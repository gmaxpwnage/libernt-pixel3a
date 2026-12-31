#!/bin/bash
# builds probe/finger/cellfake.{sys,inf}: the driver of a pretended cellular radio (cell-fake.c) for the PCI device "edu" of the emulator, with the commands of the fingerprint driver
# use: REAL=1 UNSIGNED=1 SWAP="Windows/system32/drivers/cellfake.sys=$S/cellfake.sys Windows/inf/cellfake.inf=$S/cellfake.inf" DISKDIR=/abs/dir finger-disk.sh
set -e
P=$(cd "$(dirname "$0")/../.." && pwd); S=$P/probe/finger; mkdir -p $S
cd $P; TREE=release tools/build-target.sh qcomfp | tail -1
cd libernt/output-Clang-arm64-release; export PATH=$P/toolchain/ninja:$PATH; O=drivers/biometrics/qcomfp/CMakeFiles/qcomfp.dir; D=drivers/biometrics/qcomfp/qcomfp.sys
C=$(ninja -t commands qcomfp | grep 'qcomfp/files\.c$' | sed "s#-o [^ ]*files\.c\.obj#-o $S/cell-fake.obj#; s#-MF [^ ]*#-MF $S/cell-fake.d#; s#-c [^ ]*files\.c#-w -c $P/tools/emu/cell-fake.c#; s#^: && ##")
[ -n "$C" ] || { echo "no command for files.c"; exit 1; }
bash -c "$C"
L=$(ninja -t commands qcomfp | grep -- "-o $D" | tail -1 | sed "s#$O/driver\.c\.obj#$S/cell-fake.obj#; s#$O/[a-z]*\.c\.obj##g; s#-o $D#-o $S/cellfake.sys#; s#\([ =]\)$D#\1$S/cellfake.sys#g; s#$PWD/$D#$S/cellfake.sys#g; s#$PWD/symbols/qcomfp.sys#$S/cellfake.dbg#g")
bash -c "$L" > $S/link.log 2>&1 || { tail -5 $S/link.log; exit 1; }
sed 's#\r*$#\r#' <<'I' | iconv -t UTF-16 > $S/cellfake.inf
[Version]
Signature = "$Windows NT$"
Class = System
ClassGUID = {4D36E97D-E325-11CE-BFC1-08002BE10318}
Provider = "Test"
DriverVer = 12/31/2026,1.0.0.0

[DestinationDirs]
DefaultDestDir = 12

[Manufacturer]
"Test" = Test,NTARM64

[Test.NTARM64]
"Pretended cellular radio" = Radio,PCI\VEN_1234&DEV_11E8

[Radio.NT]
CopyFiles = Files

[Files]
cellfake.sys

[Radio.NT.Services]
AddService = cellfake,0x00000002,Service

[Service]
ServiceType = 1
StartType = 3
ErrorControl = 1
ServiceBinary = %12%\cellfake.sys

[Radio.NT.Wdf]
KmdfService = cellfake,Library

[Library]
KmdfLibraryVersion = 1.17
I
ls -la $S/cellfake.sys $S/cellfake.inf
