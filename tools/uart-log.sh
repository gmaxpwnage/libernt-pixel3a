#!/bin/bash
# Record a USB serial adapter at 115200n8, across unplugs. usage: uart-log.sh out.log [seconds]
out=$1; end=$((SECONDS + ${2:-1500})); last=
say() { [ "$1" = "$last" ] || { echo "$(date +%T) $1"; last=$1; }; }
: > "$out"
while [ $SECONDS -lt $end ]; do
  tty=$(ls /dev/ttyUSB* /dev/ttyACM* 2>/dev/null | head -1)
  if [ -z "$tty" ]; then say "no adapter"; sleep 0.3; continue; fi
  if ! { [ -r "$tty" ] && [ -w "$tty" ]; }; then say "no access to $tty"; sleep 0.3; continue; fi
  stty -F "$tty" 115200 cs8 -cstopb -parenb raw -echo -crtscts clocal 2>/dev/null || { sleep 0.3; continue; }
  say "recording $tty"
  timeout $((end - SECONDS)) cat "$tty" >> "$out" 2>/dev/null
  sleep 0.3; last=
done
echo "recorded $(stat -c %s "$out") bytes"
