#!/bin/bash
# Test image for the video decoder with its firmware and the GPU's. usage: venus-image.sh out.iso script.cmd   (Qualcomm firmware inside: private)
P=$(cd "$(dirname "$0")/.." && pwd); cd $P
SWAP="$(tools/private-firmware.sh | grep 'qcom/a6\|qcom/video' | tr '\n' ' ') $SWAP" OMIT_LIST=$P/tools/venus-omit.lst MORE="venuscheck $MORE" \
  FILES="$(ls $P/device-dump/venus/streams/* | tr '\n' ' ') $FILES" TREE=release tools/auto-image.sh phone $(realpath -m $1) $2 $P/tools/ramlog/scale100.inf
