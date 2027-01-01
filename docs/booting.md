# Starting it on the phone

You need an unlocked bootloader, `adb`, `fastboot`, `mkbootimg` and `lz4`. Everything on this page runs from RAM; a restart brings
Android back. To install LiberNT on the phone, see [storage.md](storage.md).

```
stock bootloader -> U-Boot in a boot image -> EFI -> FreeLoader -> LiberNT
```

## U-Boot

The [fork](https://github.com/gmaxpwnage/u-boot/tree/sargo) has everything on the branch
`sargo`, on top of v2027.01-rc5. It adds the pins of the touch controller, the PM660 GPIOs, the phone's Wi-Fi address, and a device tree
that describes the modem, the audio processor and the radio.

1. Clone it: `git clone --depth 20 -b sargo https://github.com/gmaxpwnage/u-boot.git u-boot/src`, and go to `u-boot/src`.
2. Build, with `CROSS_COMPILE` set to an aarch64 compiler:
   ```
   make qcom_defconfig google-pixel.config qcom-phone.config sargo-probe.config
   make DEVICE_TREE=qcom/sdm670-google-sargo u-boot.bin
   ```
3. Save the device tree from your phone's own boot image as `probe/stock0.dtb`. The stock bootloader refuses images that carry the
   mainline one ("Error verifying the received boot.img: Invalid Parameter").
4. Go back and run `tools/mkboot.sh u-boot/src/u-boot.bin probe/uboot-ram.img`.

For unattended tests build a second image, `probe/uboot-ramtest.img`, with `sargo-log-readout.config` added to the first `make`. It lets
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

- Every start of a U-Boot from RAM uses up one start of the active slot until that slot is marked as good. `fastboot getvar all` shows the
  rest as `slot-retry-count`; `fastboot set_active a` (or `b`) gives the slot new starts and writes to the phone.
- When slot B is active and has no starts left, the stock bootloader does not run a U-Boot from RAM either and comes back at once.
  `fastboot set_active b` gives it three more.
- fastboot commands to U-Boot can be 64 characters long at most.
- The phone has one USB-C port. fastboot, the serial port and a USB hub or dock exclude each other.
- The serial port (SBU pins, 115200 baud) is clean in the boot ROM and stock bootloader but garbled from LiberNT. The cause is unknown.
- A weak cable or port drops the link while the image is sent. Try another port first.
- With `DEBUGPORT=SCREEN` drawing depends on the clock, so the last line shown is not always where the kernel stopped.
