#!/bin/bash
# Checks the display at the ear in the emulator, on an installed system with modern standby. Results: probe/ear/NAME/earchk.txt
# usage: [SWAP="Windows/path=/abs/file ..."] earcheck.sh make NAME         the disk; radio and proximity sensor are pretended, the tablet is a touch screen
#        SENSOR=hid earcheck.sh make NAME                                 only the radio is pretended; the tablet is the sensor, for the real reader
#        earcheck.sh swap NAME Windows/path=/abs/file ...                 other files into a finished disk, in seconds. A @ in a path is a space
#        [LIMIT=seconds] earcheck.sh run NAME                             about two minutes. NAMEs can run at the same time
# Before: phone-build-fake.sh, touch-build-fake.sh, sensor-build-fake.sh (for SENSOR=hid), build-probe.sh earcheck hellocheck, and what finger-disk.sh needs
P=$(cd "$(dirname "$0")/../.." && pwd); [ -n "$2" ] || { sed -n 2,7p "$0"; exit 1; }
D=$P/probe/ear/$2; export RUN=ear-$2; cd $P; mkdir -p $D; set -o pipefail
START="ProgramData/Microsoft/Windows/Start@Menu/Programs/Startup"
press() # seconds: holds the button of the tablet
{
  python3 -I - toolchain/qemu-run-$RUN/qmp $1 <<'Y'
import json,socket,sys,time
s=socket.socket(socket.AF_UNIX); s.connect(sys.argv[1]); f=s.makefile('rw')
def cmd(n,**a):
    f.write(json.dumps({'execute':n,'arguments':a})+'\n'); f.flush()
    while 'return' not in (r:=json.loads(f.readline())) and 'error' not in r: pass
def button(d): cmd('input-send-event',events=[{'type':'btn','data':{'button':'left','down':d}}])
f.readline(); cmd('qmp_capabilities')
cmd('input-send-event',events=[{'type':'abs','data':{'axis':a,'value':9000}} for a in 'xy'])
button(True); time.sleep(int(sys.argv[2])); button(False)
Y
}
case $1 in
make)
  if [ "$SENSOR" = hid ]; then
    printf '%%SystemDrive%%\\Users\\Public\\earcheck.exe real\r\n' > $D/run.cmd
    L=probe/phoneui/phoneservice-radio.dll; H=probe/sensorfake/hidusb.sys; E="Users/Public/earcheck.exe=$P/probe/earcheck.exe $START/run.cmd=$D/run.cmd"
  else
    L=probe/phoneui/phoneservice-fake.dll; H=probe/touchfake/hidusb.sys; E="$START/earcheck.exe=$P/probe/earcheck.exe"
  fi
  for f in $L $H probe/earcheck.exe; do [ -f $f ] || { echo "no $f"; exit 1; }; done
  [ -f probe/ear/standby.dtb ] || tools/emu/standby-dtb.sh probe/ear/standby.dtb || exit 1
  REAL=1 UNSIGNED=1 DISKDIR=$D SWAP="Windows/system32/phoneservice.dll=$P/$L Windows/system32/drivers/hidusb.sys=$P/$H $E $SWAP" tools/emu/finger-disk.sh 2>&1 | tail -1 || exit 1
  truncate -s 1M $D/empty.img;;
swap) # into the finished disk, in seconds
  shift 2; [ -f $D/disk.img ] || { echo "make the disk first"; exit 1; }; I=$D/install/system_b.img; for f in "$@"; do echo "${f//@/ }"; done > $D/swap.lst
  libernt/output-Clang-arm64-release/host-tools/bin/ntfsimg --short-names --addfiles $I $D/swap.lst | tail -1
  dd if=$I of=$D/disk.img bs=4M conv=notrunc oflag=seek_bytes seek=$(((2048 + 1572864) * 512)) status=none;;
run)
  [ -f $D/disk.img ] || { echo "make the disk first"; exit 1; }
  tools/qemu.sh stop > /dev/null 2>&1; rm -f $D/earchk.txt
  LOGDISK=1 ACPI=off tools/qemu.sh start $D/empty.img -drive if=none,id=sys,format=raw,file=$D/disk.img,cache=unsafe -device virtio-blk-pci,drive=sys,bootindex=2 -dtb $P/probe/ear/standby.dtb -qmp unix:$P/toolchain/qemu-run-$RUN/qmp,server,nowait
  s=$SECONDS; t=; n=0
  while [ $((SECONDS - s)) -lt ${LIMIT:-280} ]; do
    tools/qemu.sh logs $D > /dev/null 2>&1
    if [ -z "$t" ] && grep -aqs TOUCH $D/earchk.txt; then t=1; press 9; fi
    if grep -aqs "PRESS $n" $D/earchk.txt; then n=$((n + 1)); press 5; fi
    grep -aqs DONE $D/earchk.txt && break; grep -aq "did not start" toolchain/qemu-run-$RUN/serial.log && break; sleep 1
  done
  [ -f $D/earchk.txt ] || tools/qemu.sh shot $D/stuck.png; tools/qemu.sh stop > /dev/null 2>&1; echo "== $2 after $((SECONDS - s)) s"; cat $D/earchk.txt;;
esac
