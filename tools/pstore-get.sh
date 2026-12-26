#!/bin/bash
# Wait for Android on USB (WAIT seconds) and save its record of the previous boot's log. usage: pstore-get.sh out.log
n=0; until adb devices | grep -q 'device$'; do sleep 2; n=$((n+2)); [ $n -lt ${WAIT:-180} ] || { echo "Android did not appear on USB"; exit 1; }; done
adb root >/dev/null 2>&1; sleep 3; timeout 60 adb wait-for-device || exit 1
adb shell 'ls -l /sys/fs/pstore' ; F=$(adb shell 'ls /sys/fs/pstore' | tr -d '\r' | grep '^console-ramoops' | head -1)
[ -n "$F" ] || { echo "no saved console log"; exit 1; }
adb exec-out cat "/sys/fs/pstore/$F" > "$1"; ls -l "$1"
