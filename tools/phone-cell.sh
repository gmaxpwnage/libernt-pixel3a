#!/bin/bash
# Tests the cellular network from LiberNT. usage: phone-cell.sh <run name>   (CMD=other script; the image and the log in logs/cell are private: IMEI, phone number, texts)
set -e; set -o pipefail
P=$(cd "$(dirname "$0")/.." && pwd); cd $P; N=${1:?run name}; mkdir -p logs/cell
# These drivers for other GPUs make the image too large for the 1 GB buffer
printf '%s\n' mesa_swcore rpi5vc4d3d d3d10d3d12 > logs/cell/omit.txt
OMIT_LIST=$P/logs/cell/omit.txt TREE=release tools/auto-image.sh phone probe/cell.iso ${CMD:-tools/phone-cell-service.cmd} > logs/cell/image-$N.log 2>&1
UBOOT=$P/probe/uboot-sargo-wifi.img LIMIT=${LIMIT:-8} tools/phone-auto.sh probe/cell.iso logs/cell/$N.txt logs/cell/$N
