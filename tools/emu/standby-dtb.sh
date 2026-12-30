#!/bin/bash
# The device tree of the emulated machine with processor idle states and a battery, which gives LiberNT modern standby as on the phone.
# usage: standby-dtb.sh out.dtb   then: ACPI=off tools/qemu.sh start image -dtb /abs/out.dtb
set -e
P=$(cd "$(dirname "$0")/../.." && pwd); Q=$P/toolchain/qemu; O=$(realpath -m "$1"); T=$(mktemp -d); trap 'rm -r "$T"' EXIT; cd "$T"
export LD_LIBRARY_PATH=$Q/usr/lib
"$Q/usr/bin/qemu-system-aarch64" -L "$Q/usr/share/qemu" -machine virt,gic-version=3,acpi=off,dumpdtb=virt.dtb -cpu cortex-a76 -smp 6 -m 4096 -nic none -display none > qemu.log 2>&1 || { cat qemu.log; exit 1; }
"$Q/usr/bin/dtc" -q -I dtb -O dts virt.dtb -o virt.dts
python3 -I - virt.dts standby.dts <<'Y'
import re,sys
s=open(sys.argv[1]).read()
s,n=re.subn(r'(\n\tcpus \{.*?)(\n\t\tcpu-map \{)',r'\1\n\t\tidle-states {\n\t\t\tentry-method = "psci";\n\t\t};\n\2',s,count=1,flags=re.S); assert n==1
j=s.rindex('};'); open(sys.argv[2],'w').write(s[:j]+'\n\tbattery {\n\t\tcompatible = "simple-battery";\n\t};\n};\n')
Y
mkdir -p "$(dirname "$O")"; "$Q/usr/bin/dtc" -q -I dts -O dtb standby.dts -o "$O"
