#!/bin/bash
# Starts the LiberNT that is installed in slot B, with U-Boot from RAM, and fetches its log after it has restarted. usage: phone-onboard.sh <run name>
P=$(cd "$(dirname "$0")/.." && pwd); cd $P; N=${1:?run name}; mkdir -p logs/emmc
timeout 3 fastboot getvar version-bootloader 2>&1 | grep -q U-Boot || IMG=$P/probe/uboot-sargo-wifi.img WAIT=20 timeout 60 tools/to-uboot.sh | tail -1
tools/ubrun.sh "mw.l a1a10000 0 4" "dcache flush" "pmic dev pmic@0" "pmic write 0x88f 0x04" "regulator dev ts_1p8_supply; regulator enable" \
  "gpio clear 135; gpio set 99; sleep 1; i2c dev 0; i2c probe 20" "mmc dev 0; ls mmc 0#vendor_b /EFI/BOOT" 'setenv f /EFI/BOOT/bootaa64.efi' \
  "part number mmc 0 vendor_b n; echo part=\$n" "setenv a 'load mmc 0:\$n \$kernel_addr_r \$f'" "setenv b 'bootefi \$kernel_addr_r'" "setenv bootcmd 'run a b; run fastboot'" | grep -a 'part=\|efi\|rror'
timeout 20 fastboot continue 2>&1 | head -1; date "+launched %T"; T=$SECONDS; sleep 15
while [ $((SECONDS - T)) -lt $((${LIMIT:-4} * 60)) ]; do
  case "$(timeout 3 fastboot getvar version-bootloader 2>&1 | head -1)" in *b4s4*) echo "back after $((SECONDS - T)) s"; UBOOT=$P/probe/uboot-sargo-wifi.img tools/ramlog-get.sh logs/emmc/$N.txt logs/emmc/$N; exit;; *U-Boot*) echo "still in U-Boot"; tools/ubrun.sh "echo" | tail -40; exit 1;; esac; sleep 2
done
echo "did not come back"; exit 1
