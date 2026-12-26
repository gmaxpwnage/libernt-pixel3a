#!/bin/bash
# Configure the optimised LiberNT build next to the debug one (log: configure-release.log)
# The second step picks RelWithDebInfo: same -O2, but upstream does not build Mesa from source for the Release type
P=$(cd "$(dirname "$0")/.." && pwd); cd $P/libernt || exit 1
export HOME=$P/toolchain/home PATH=$P/toolchain/cmake/bin:$P/toolchain/ninja:/usr/bin:/bin CCACHE_DISABLE=1
nice ./configure.sh -a arm64 --release --no-feeds-update -DENABLE_FEX_ARM64EC=OFF -DENABLE_WOW64=OFF -DRPI_SUPPORT=OFF -DRPI3_SUPPORT=OFF \
  -DRPI4_SUPPORT=OFF -DRPI5_SUPPORT=OFF -DAPPLE_SILICON_SUPPORT=OFF -DNINTENDO_SWITCH_SUPPORT=OFF -DENABLE_LNTWEB=OFF -DENABLE_LXGPU=OFF \
  -DENABLE_DXILCONV=OFF -DBOOTLOADER_DEBUG_PORT=SCREEN -DMESA_PYTHON=$P/toolchain/venv/bin/python3 \
  > $P/configure-release.log 2>&1 &&
  cmake -DCMAKE_BUILD_TYPE=RelWithDebInfo -DMESA_GALLIUM_FROM_SOURCE=ON -DMESA_GALLIUM_ASSERTIONS=OFF -DQCOM_ADRENO_FIRMWARE_DIR=$P/device-dump/gpu/firmware output-Clang-arm64-release >> $P/configure-release.log 2>&1
rc=$?; grep -A8 'CMake Error' $P/configure-release.log | head -30; tail -3 $P/configure-release.log | cut -c1-200; ls -d output-*; echo "rc=$rc"; exit $rc
