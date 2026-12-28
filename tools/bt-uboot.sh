#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
umask 077
temp=$(mktemp -d)
trap 'rm -rf "$temp"' EXIT
if [[ $# == 0 ]]; then
    base=probe/uboot-ramtest.img
    output=probe/uboot-bt.img
elif [[ $# == 1 && $1 == --onboard ]]; then
    base=probe/uboot-onboard.img
    output=probe/uboot-bt-onboard.img
else
    echo "usage: $0 [--onboard]" >&2
    exit 2
fi
python - "$temp" "$base" <<'PY'
import struct, subprocess, sys, re, pathlib
work = pathlib.Path(sys.argv[1])
base = pathlib.Path(sys.argv[2])
a = base.read_bytes()
if a[:8] != b'ANDROID!' or struct.unpack_from('<I', a, 36)[0] != 4096:
    sys.exit('Unexpected Android boot header')
d = subprocess.check_output(['lz4','-dq','-c'],input=a[4096:4096+struct.unpack_from('<I',a,8)[0]])
i = d.rfind(b'\xd0\x0d\xfe\xed')
if i <= 0 or len(d) != i + struct.unpack_from('>I',d,i+4)[0]:
    sys.exit('Expected a device tree appended to U-Boot')
(work/'base.dtb').write_bytes(d[i:])
(work/'loader').write_bytes(d[:i])
parser = 'tools/dt.py' if pathlib.Path('tools/dt.py').is_file() else 'dt.py'
source = subprocess.check_output(['python',parser,work/'base.dtb','/'],text=True)
if "compatible = ['google,sargo'," not in source or 'bluetooth@898000' in source:
    sys.exit('Expected an unmodified Sargo device tree')
if base.name == 'uboot-onboard.img':
    ranges = re.findall(r'^    libernt,writable-sectors = (.*)$', source, re.M)
    if ranges != ['<778400 616000 f0e400 180000>'] or b'bootcmd=run touch_on; run onboard; run fastboot\0' not in d[:i]:
        sys.exit('Expected the Sargo slot B storage ranges and onboard boot command')
elif b'libernt,writable-sectors' in d or b'run onboard' in d[:i]:
    sys.exit('RAM tests require a read-only test loader')
tree = subprocess.check_output(['python',parser,'device-dump/live.dtb','/'],text=True)
addr, = re.findall(r"bt_addr = \['((?:[0-9a-fA-F]{2}:){5}[0-9a-fA-F]{2})'\]",tree)
value = bytes.fromhex(addr.replace(':',''))[::-1].hex(' ')
if value in ('00 00 00 00 00 00', 'ff ff ff ff ff ff'):
    sys.exit('Missing Bluetooth address')
(work/'bt.dts').write_text('''/dts-v1/;
/plugin/;
/ {
    fragment@0 {
        target-path = "/soc@0";
        __overlay__ {
            #address-cells = <2>;
            #size-cells = <2>;
            bluetooth@898000 {
                compatible = "qca,wcn3990";
                reg = <0 0x898000 0 0x4000>;
                local-bd-address = [%s];
                status = "okay";
            };
        };
    };
};
''' % value)
PY
dtc=${DTC_DIR:-u-boot/src/scripts/dtc}
if [[ ! -x "$dtc/dtc" && -x u-boot/src/out5/scripts/dtc/dtc ]]; then dtc=u-boot/src/out5/scripts/dtc; fi
"$dtc/dtc" -I dts -O dtb -o "$temp/bt.dtbo" "$temp/bt.dts"
"$dtc/fdtoverlay" -i "$temp/base.dtb" -o "$temp/out.dtb" "$temp/bt.dtbo"
cat "$temp/out.dtb" >> "$temp/loader"
tools/mkboot.sh "$temp/loader" "$temp/boot.img"
test -s "$temp/boot.img"
mv "$temp/boot.img" "$output"
