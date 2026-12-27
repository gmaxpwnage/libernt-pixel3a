#!/bin/bash
# Builds the U-Boot that starts LiberNT from the phone's storage: probe/uboot-onboard.img. Set CROSS_COMPILE to an aarch64 compiler.
P=$(cd "$(dirname "$0")/.." && pwd); cd "$P/u-boot/src" || exit 1; O=out-onboard; mkdir -p $O
make O=$O qcom_defconfig google-pixel.config qcom-phone.config sargo-probe.config sargo-onboard.config > /dev/null || exit 1
make O=$O -j"$(nproc)" DEVICE_TREE=qcom/sdm670-google-sargo u-boot.bin > $O.log 2>&1 || { grep -E "error|warning" $O.log | head -30; exit 1; }
cd "$P"; tools/mkboot.sh u-boot/src/$O/u-boot.bin probe/uboot-onboard.img && ls -l probe/uboot-onboard.img
