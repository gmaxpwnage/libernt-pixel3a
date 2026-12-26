#!/bin/bash
# Build LiberNT targets and print only errors. usage: [TREE=release] build-target.sh target... (log: buildt.log or buildt-release.log)
P=$(cd "$(dirname "$0")/.." && pwd); T=${TREE:-debug}; L=$P/buildt.log; [ $T = debug ] || L=$P/buildt-$T.log; cd $P/libernt || exit 1
export HOME=$P/toolchain/home PATH=$P/toolchain/cmake/bin:$P/toolchain/ninja:/usr/bin:/bin CCACHE_DISABLE=1
nice ninja -k 50 -j 14 -C output-Clang-arm64-$T "$@" > $L 2>&1; rc=$?
grep -E '(error|warning|undefined)[: ]' $L | grep -v '^/home.*clang --target' | cut -c1-260 | sort -u | head -40; tail -1 $L | cut -c1-200; echo "rc=$rc"; exit $rc
