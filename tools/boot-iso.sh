#!/bin/sh
# Boot a LiberNT ISO from RAM on a phone already running probe/uboot-ram.img.
# usage: boot-iso.sh file.iso [prepare]   ("prepare" stops before launching)
set -eu
iso=$1; size=$(stat -c %s "$iso"); blocks=$(printf %x $(( (size + 511) / 512 )))
[ "$size" -le $((0x40000000)) ] || { echo "ISO larger than the 1 GB buffer"; exit 1; }
fastboot getvar version-bootloader 2>&1 | grep -q U-Boot || { echo "phone is not in U-Boot"; exit 1; }
run() { fastboot oem run:"$1" 2>&1 | grep FAILED && { echo "failed: $1"; exit 1; } || :; }
fastboot oem console >/dev/null 2>&1 || :
# STAGED=1: the same image was already sent since U-Boot started
if [ -z "${STAGED:-}" ]; then
fastboot stage "$iso" 2>&1 | grep -v "^\.*$"
run "blkmap create lnt"
run "blkmap map lnt 0 $blocks mem \$fastboot_addr_r"
fi
run "part list blkmap 0"
run "ls blkmap 0:1 /efi/boot"
fastboot oem console 2>&1 | sed 's/^(bootloader) //'
# The OS has no pin or PMIC driver yet: leave the touch chip powered, out of reset and on the I2C pins.
run "regulator dev ts_1p8_supply"; fastboot oem run:"regulator enable" >/dev/null 2>&1 || : # fails when already on; the I2C probe below decides
run "gpio clear 135"; run "gpio set 99"; sleep 1
run "i2c dev 0"; run "i2c probe 20"
[ "${2:-}" = prepare ] && exit 0
# Leave fastboot first, so the USB gadget is shut down before the OS starts.
# U-Boot takes at most 64 characters per fastboot command, so build this in pieces.
run 'setenv f /efi/boot/bootaa64.efi'
run "setenv a 'load blkmap 0:1 \$kernel_addr_r \$f'"
run "setenv b 'bootefi \$kernel_addr_r'"
# SWAP=n waits n seconds before the OS starts, to change to the UART cable.
run "setenv bootcmd 'sleep ${SWAP:-0}; run a b; run fastboot'"
fastboot continue
