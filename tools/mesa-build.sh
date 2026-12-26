#!/bin/bash
# [TREE=release] mesa-build.sh target...: builds Mesa targets directly in the nested tree and prints only the errors
P=$(cd "$(dirname "$0")/.." && pwd)
export HOME=$P/toolchain/home PATH=$P/toolchain/cmake/bin:$P/toolchain/ninja:/usr/bin:/bin CCACHE_DISABLE=1
nice ninja -C $P/libernt/output-Clang-arm64-${TREE:-debug}/dll/opengl/mesa_gallium/mesa-source/cmake-build -k 0 "$@" > $P/mesa-build.log 2>&1
rc=$?
grep -E 'error:|error ' $P/mesa-build.log | sed "s#$P/libernt/submodules/mesa/##" | sort | uniq -c | sort -rn | cut -c1-240 | head -${LINES_MAX:-45}
tail -1 $P/mesa-build.log | cut -c1-200
echo rc=$rc
