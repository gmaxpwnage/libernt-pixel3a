#!/bin/bash
# A third build tree, for the in-tree test programs only: single test targets are built there, never an image (log: configure-tests.log)
P=$(cd "$(dirname "$0")/.." && pwd); O=$P/libernt/output-Clang-arm64-tests; R=$P/libernt/output-Clang-arm64-release
export HOME=$P/toolchain/home PATH=$P/toolchain/cmake/bin:$P/toolchain/ninja:/usr/bin:/bin CCACHE_DISABLE=1
unset CFLAGS CXXFLAGS CPPFLAGS LDFLAGS CPATH LIBRARY_PATH C_INCLUDE_PATH CPLUS_INCLUDE_PATH
mkdir -p $O/.lntconfig; cp $R/.lntconfig/* $O/.lntconfig/; cd $O || exit 1
nice cmake -G Ninja -DCMAKE_TOOLCHAIN_FILE:FILEPATH=$P/libernt/toolchain-clang.cmake -DARCH:STRING=arm64 -DCMAKE_BUILD_TYPE=Debug -DENABLE_ROSTESTS=ON \
  -DREACTOS_CLANG_LLVM_MINGW_ROOT:PATH=$P/toolchain/home/.local/opt/rosbe/llvm -DENABLE_FEX_ARM64EC=OFF -DENABLE_WOW64=OFF -DRPI_SUPPORT=OFF -DRPI3_SUPPORT=OFF -DRPI4_SUPPORT=OFF \
  -DRPI5_SUPPORT=OFF -DAPPLE_SILICON_SUPPORT=OFF -DNINTENDO_SWITCH_SUPPORT=OFF -DENABLE_LNTWEB=OFF -DENABLE_LXGPU=OFF -DENABLE_DXILCONV=OFF -DMESA_GALLIUM_FROM_SOURCE=OFF \
  -DMESA_PYTHON=$P/toolchain/venv/bin/python3 $P/libernt > $P/configure-tests.log 2>&1 &&
  $P/libernt/sdk/tools/cxx-runtime/build-cxx-runtime.py --reactos-build $O >> $P/configure-tests.log 2>&1
rc=$?; grep -A8 'CMake Error' $P/configure-tests.log | head -30; tail -3 $P/configure-tests.log | cut -c1-200; echo "rc=$rc"; exit $rc
