#!/bin/bash
# Test image with the GPU's firmware and test programs. usage: OMIT_LIST=files-to-leave-out gpu-image.sh out.iso script.cmd   (Qualcomm firmware inside: private)
P=$(cd "$(dirname "$0")/.." && pwd); cd $P
SWAP="$(tools/private-firmware.sh | grep 'qcom/a6' | tr '\n' ' ')" MORE="gpusleep sharecheck cachecheck vkcheck dgccheck d3d12_apitest d2d1_apitest d3d10core_winetest d3d11full_apitest d3d11_winetest d3dkmt_apitest dwmstack_apitest dxgi_winetest msctf_apitest opengl32_apitest vulkan-1_apitest" \
  tools/auto-image.sh phone $1 $2 $P/tools/ramlog/scale100.inf
