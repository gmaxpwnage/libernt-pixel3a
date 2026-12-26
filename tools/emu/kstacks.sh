#!/bin/bash
# Kernel stacks of the threads of a program in a running emulator. usage: [RUN=instance] kstacks.sh name-part [port]
P=$(cd "$(dirname "$0")/../.." && pwd); export NAME=$1 PORT=${2:-3341} TREE=${TREE:-release}
$P/tools/qemu.sh cmd "gdbserver tcp:127.0.0.1:$PORT" > /dev/null
timeout 60 gdb -q -batch -x $P/tools/emu/kstacks.py 2>&1 | /usr/bin/grep -v "^warning\|^The target arch\|^$\|^\[" 
$P/tools/qemu.sh cmd "gdbserver none" > /dev/null
