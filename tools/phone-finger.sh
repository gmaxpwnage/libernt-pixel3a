#!/bin/bash
# Tests the fingerprint sensor from LiberNT, started from RAM. usage: phone-finger.sh <run name>   (CMD=other script; image and logs are private: vendor program)
set -e
P=$(cd "$(dirname "$0")/.." && pwd); cd $P; N=${1:?run name}; mkdir -p logs/finger
export OMIT_LIST=$P/tools/sensors-omit.lst
export RAMLOG=9d800000 # survives a complete hang
TREE=release MORE="fingercheck $MORE" tools/auto-image.sh phone probe/finger.iso ${CMD:-tools/phone-finger.cmd} $P/tools/ramlog/hang.inf > logs/finger/image-$N.log 2>&1 || { tail logs/finger/image-$N.log; exit 1; }
[ -z "$BUILD_ONLY" ] || exit 0
UBOOT=$P/probe/uboot-sargo-wifi.img LIMIT=${LIMIT:-6} tools/phone-auto.sh probe/finger.iso logs/finger/$N.txt logs/finger/$N
