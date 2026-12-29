#!/bin/bash
# Tests the sensors and the turning screen from LiberNT. usage: phone-sensors.sh <run name>   (CMD=other script; image and logs are private: calibration)
# Brightness: CMD=tools/phone-bright.cmd MORE="sensorcheck brightcheck powrprof_apitest monitor_apitest systemsettings_apitest advapi32_apitest", with the API tests from output-Clang-arm64-tests copied to probe/
set -e
P=$(cd "$(dirname "$0")/.." && pwd); cd $P; N=${1:?run name}; mkdir -p logs/sensors
export OMIT_LIST=$P/tools/sensors-omit.lst
TREE=release MORE="${MORE:-sensorcheck rotcheck showbench}" tools/auto-image.sh phone probe/sensors.iso ${CMD:-tools/phone-sensors.cmd} > logs/sensors/image-$N.log 2>&1 || { tail logs/sensors/image-$N.log; exit 1; }
[ -z "$BUILD_ONLY" ] || exit 0
UBOOT=$P/probe/uboot-sargo-wifi.img LIMIT=${LIMIT:-6} tools/phone-auto.sh probe/sensors.iso logs/sensors/$N.txt logs/sensors/$N
