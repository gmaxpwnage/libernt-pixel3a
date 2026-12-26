# Starting it on the phone

You need an unlocked bootloader, `adb`, `fastboot`, `mkbootimg` and `lz4`. Everything runs from RAM; a restart brings Android back.

```
stock bootloader -> U-Boot in a boot image -> EFI -> FreeLoader -> LiberNT
```

## U-Boot

Base: `904d52b8cc8ae5e7983fc2a328a1fde200702c93` (v2027.01-rc5).

1. Apply `u-boot/sargo.patch`. It adds the pins of the touch controller, the PM660 GPIOs and the phone's Wi-Fi address.
2. Copy `sargo-probe.config` and `sargo-probe.env` to `board/qualcomm/`, and the `.dtsi` to `arch/arm/dts/`.
3. Build, with `CROSS_COMPILE` set to an aarch64 compiler:
   ```
   make qcom_defconfig google-pixel.config qcom-phone.config sargo-probe.config
   make DEVICE_TREE=qcom/sdm670-google-sargo u-boot.bin
   ```
4. Save the device tree from your phone's own boot image as `probe/stock0.dtb`. The stock bootloader refuses images that carry the
   mainline one ("Error verifying the received boot.img: Invalid Parameter").
5. Run `tools/mkboot.sh u-boot.bin probe/uboot-ram.img`.

For unattended tests build a second image, `probe/uboot-ramtest.img`, with `log-readout.patch` and `log-readout.config` on top. It lets
`fastboot get_staged` read the log that the last run left in memory. `debug-sargo.config` turns on early messages on the serial port.

## LiberNT

With the phone in Android or its bootloader:

```
tools/to-uboot.sh
tools/boot-iso.sh LiberNT.iso
```

Set `SERIAL` if more than one phone is connected. `boot-iso.sh` also powers the touch chip, as LiberNT has no driver for the power chip or
the pins.

## Known traps

- fastboot commands to U-Boot can be 64 characters long at most.
- The phone has one USB-C port. fastboot, the serial port and a USB hub exclude each other.
- The serial port (SBU pins, 115200 baud) is clean in the boot ROM and stock bootloader but garbled from LiberNT. The cause is unknown.
- A weak cable or port drops the link while the image is sent. Try another port first.
- With `DEBUGPORT=SCREEN` drawing depends on the clock, so the last line shown is not always where the kernel stopped.
