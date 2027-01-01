#!/bin/bash
# tools/NAME.c -> probe/NAME.exe, the way gpu-iso.sh does it. usage: [TREE=release] build-probe.sh name...  MORELIBS="ole32 ..."
set -e
P=$(cd "$(dirname "$0")/.." && pwd); O=$P/libernt/output-Clang-arm64-${TREE:-release}; B=$P/toolchain/home/.local/opt/rosbe/llvm/bin
S=$P/libernt/sdk/include; T=$(mktemp -d -p $P/toolchain); trap 'rm -r $T' EXIT; cd $O
eval "$(sed -n '/^build()/,/^}/p;/^LIBS=/,/^  \$(find/p' $P/tools/gpu-iso.sh)"
# MORELIBS: more import libraries
LIBS="$LIBS $(for l in $MORELIBS; do find dll sdk/lib/mfuuid sdk/lib/uuid -path "*_fex*" -prune -o -name "lib$l.a" -print | head -1; done)"
for f in "$@"; do build $f $P/tools/$f.c; ls -la $P/probe/$f.exe; done
