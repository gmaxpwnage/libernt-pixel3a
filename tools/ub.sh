# Source this: talk to RAM U-Boot over fastboot. Stops the script at the first command the phone does not answer.
ub_run() { local o; o=$(timeout 15 fastboot oem "run:$1" 2>&1) || { echo "FAILED/DEAD: $1" >&2; exit 1; }; }
ub_con() { timeout 15 fastboot oem console >/dev/null 2>&1; ub_run "$1"; timeout 20 fastboot oem console 2>&1 | tr -d '\r' | sed -n 's/^(bootloader) *//p'; }
ub_words() { ub_con "md.l $1 ${2:-1}" | sed -n 's/^[0-9a-f]\{8,16\}: \([0-9a-f ]\{8,35\}\).*/\1/p' | tr -s ' \n' ' '; }
