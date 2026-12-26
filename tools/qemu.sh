#!/bin/bash
# LiberNT in an emulated arm64 PC, without a phone.
#   qemu.sh start image.iso [extra qemu arguments]   starts it in the background
#   qemu.sh shot out.png                             saves the screen
#   qemu.sh cmd "monitor command"                    e.g. "sendkey ret", "info registers"
#   qemu.sh stop
#   qemu.sh logs /abs/outdir                         copies what programs wrote to the log disk (LOGDISK=1 at start; the drive with logdisk.txt)
# Serial output: toolchain/qemu-run/serial.log. RUN=name gives a second emulator its own directory (toolchain/qemu-run-name)
P=$(cd "$(dirname "$0")/.." && pwd); Q=$P/toolchain/qemu; R=$P/toolchain/qemu-run${RUN:+-$RUN}
FAT=$P/libernt/output-Clang-arm64-debug/host-tools/bin/fatten
export LD_LIBRARY_PATH=$Q/usr/lib
monitor() { python3 -I - "$R/monitor" "$1" <<'PY'
import socket,sys,time
s=socket.socket(socket.AF_UNIX); s.settimeout(20); s.connect(sys.argv[1])
def until():
    b=b''
    while not b.endswith(b'(qemu) '):
        d=s.recv(65536)
        if not d: break
        b+=d
    return b
until(); s.sendall(sys.argv[2].encode()+b'\n'); o=until().decode(errors='replace')
print('\n'.join(l for l in o.replace('\r','').split('\n')[1:] if not l.startswith('(qemu)')).strip())
PY
}
case $1 in
start)
    iso=$2; shift 2
    [ -e "$R/pid" ] && kill -0 "$(cat "$R/pid")" 2>/dev/null && { echo "already running"; exit 1; }
    mkdir -p "$R"; rm -f "$R"/{monitor,serial.log}
    cp "$Q/usr/share/edk2/aarch64/QEMU_VARS.fd" "$R/vars.fd"; chmod u+w "$R/vars.fd"
    [ "$(stat -c %s "$R/vars.fd")" = 67108864 ] || truncate -s 64M "$R/vars.fd"
    if [ -n "$LOGDISK" ]; then
        rm -f "$R/log.img"; echo "programs write their results here" > "$R/logdisk.txt"
        "$FAT" "$R/part.img" -format 129024 fat32 LOGS -add "$R/logdisk.txt" logdisk.txt > /dev/null
        truncate -s 1M "$R/log.img"; cat "$R/part.img" >> "$R/log.img"; rm "$R/part.img"
        echo "start=2048, size=129024, type=c" | /usr/bin/sfdisk -q "$R/log.img"
        set -- -drive if=none,id=log,format=raw,file="$R/log.img",cache=unsafe -device virtio-blk-pci,drive=log "$@"
    fi
    nohup setsid "$Q/usr/bin/qemu-system-aarch64" -L "$Q/usr/share/qemu" \
        -machine virt,gic-version=3,acpi=${ACPI:-on} -cpu cortex-a76 -smp ${CPUS:-6} -m ${MEM:-4096} -accel tcg,thread=multi,tb-size=2048 \
        -drive if=pflash,format=raw,readonly=on,file="$Q/usr/share/edk2/aarch64/QEMU_EFI.fd" -drive if=pflash,format=raw,file="$R/vars.fd" \
        -drive if=none,id=cd,format=raw,readonly=on,file="$iso" -device virtio-blk-pci,drive=cd,bootindex=1 \
        -device ramfb -device qemu-xhci -device usb-kbd -device usb-tablet \
        -display none -serial file:"$R/serial.log" -monitor unix:"$R/monitor",server,nowait -nic none "$@" > "$R/qemu.log" 2>&1 < /dev/null &
    echo $! > "$R/pid"; sleep 1; kill -0 "$(cat "$R/pid")" && echo started || cat "$R/qemu.log";;
shot) monitor "screendump $R/screen.png -f png" >/dev/null; mv "$R/screen.png" "$2"; file "$2" | cut -d: -f2;;
cmd) monitor "$2";;
logs)
    mkdir -p "$2"; dd if="$R/log.img" of="$R/part.img" bs=1M skip=1 status=none
    for f in $("$FAT" "$R/part.img" -list | grep -io "[a-z0-9_-]*\.txt" | sort -u); do "$FAT" "$R/part.img" -extract "$f" "$2/$f" > /dev/null; done
    rm "$R/part.img"; ls -la "$2" | tail -n +4;;
stop) monitor quit 2>/dev/null; sleep 1; kill "$(cat "$R/pid")" 2>/dev/null; rm -f "$R/pid";;
esac
