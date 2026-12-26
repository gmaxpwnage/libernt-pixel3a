#!/bin/bash
# Registry files for a test image: the build's own, plus extra INFs on top. usage: [TREE=release] hives.sh /abs/outdir extra.inf...
# Prints the REPLACE lines for gpu-iso.sh
set -e
P=$(cd "$(dirname "$0")/.." && pwd); O=$P/libernt/output-Clang-arm64-${TREE:-debug}; D=$1; shift; mkdir -p $D
cd $O; $O/host-tools/bin/mkhive -h:SYSTEM,SOFTWARE,DEFAULT,SAM,SECURITY -d:$D boot/bootdata/registry.inf $P/libernt/image/data/{livecd,caroots,hiveinst}.inf boot/bootdata/comreg.inf $P/libernt/image/data/app_launcher.inf "$@" > $D/log.txt 2>&1 || { tail -5 $D/log.txt >&2; exit 1; }
for h in system software default sam security; do echo Windows/system32/config/$h=$D/$h; done
