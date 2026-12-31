#!/bin/bash
# probe/finger/disk.img: an installed LiberNT with the pretended sensor (or REAL=1: only the real driver), as install-image.sh makes it, on a disk for the emulator.
# usage: [SWAP="Windows/path=/abs/file ..."] [DISKDIR=/abs/other/directory] finger-disk.sh   then: finger-disk.sh start
set -e
P=$(cd "$(dirname "$0")/../.." && pwd); S=${DISKDIR:-$P/probe/finger}; T=$P/libernt/output-Clang-arm64-tests/modules/rostests; cd $P
if [ "$1" = start ]; then
  tools/emu/finger-touch.sh new
  truncate -s 1M $S/empty.img # the first drive is read-only, and the pretended sensor keeps its fingers on the touch disk
  RUN=finger tools/qemu.sh start $S/empty.img -drive if=none,id=finger,format=raw,file=$P/probe/finger/touch.img,cache=unsafe -device virtio-blk-pci,drive=finger -drive if=none,id=sys,format=raw,file=$S/disk.img,cache=unsafe -device virtio-blk-pci,drive=sys,bootindex=2 -device edu -qmp unix:$P/toolchain/qemu-run-finger/qmp,server,nowait; exit
fi
[ -n "$REAL" ] || export UNSIGNED=1
[ -n "$REAL" ] || SWAP="Windows/system32/drivers/qcomfp.sys=$P/probe/finger/qcomfp-fake.sys Windows/inf/qcomfp.inf=$P/probe/finger/qcomfp-fake.inf $SWAP"
for f in $P/probe/hellocheck.exe $T/apitests/winbio/winbio_apitest.exe $T/apitests/secur32/secur32_apitest.exe $T/winetests/cryptowinrt/cryptowinrt_winetest.exe \
  $T/winetests/windows.security.credentials.ui.userconsentverifier/windows_security_credentials_ui_userconsentverifier_winetest.exe; do n=$(basename $f); SWAP="$SWAP Users/Public/${n/windows_security_credentials_ui_userconsentverifier/consent}=$f"; done
SWAP="$SWAP" tools/install-image.sh $S/install | tail -3
python3 -I - $P/device-dump/partitions/gpt-primary.bin $S/install $S/disk.img <<'Y'
import sys,uuid,subprocess,os
g=open(sys.argv[1],'rb').read(); parts={}
for i in range(72):
    e=g[1024+128*i:1152+128*i]; parts[e[56:].decode('utf-16le').rstrip('\0')]=uuid.UUID(bytes_le=e[16:32])
disk=uuid.UUID(bytes_le=g[568:584]); out=sys.argv[3]; v,s=1572864,6381568
if os.path.exists(out): os.remove(out)
open(out,'wb').truncate((2048+v+s+4096)*512)
subprocess.run(['/usr/bin/sfdisk','-q',out],input=f'label: gpt\nlabel-id: {disk}\nstart=2048,size={v},type=C12A7328-F81F-11D2-BA4B-00C04B9D4E46,uuid={parts["vendor_b"]}\nstart={2048+v},size={s},type=EBD0A0A2-B9E5-4433-87C0-68B6B72699C7,uuid={parts["system_b"]}\n',text=True,check=True)
for n,o in ('vendor_b',2048),('system_b',2048+v): subprocess.run(['dd',f'if={sys.argv[2]}/{n}.img',f'of={out}','bs=1M','conv=notrunc,sparse','oflag=seek_bytes',f'seek={o*512}','status=none'],check=True)
Y
ls -ls $S/disk.img
