# Pixel 3a Bluetooth

The Pixel 3a uses a WCN3990 connected to GENI serial engine 6 at `0x898000`. GPIOs 45 through 48 carry CTS, RTS, TX and RX.
The ARM64 driver in `drivers/bluetooth/qcah4` loads the controller firmware and presents a BTHX radio to `bthmini`.
Plug and Play starts both drivers.

## Preparation

Use the `sargo` branches and the release build from [building](building.md). Run the commands from the project root.

1. Save the binary Android device tree from this phone as `device-dump/live.dtb`. It must contain the stock `bt_addr` string.
   Keep the dump and generated boot images private. Each boot image contains the address of this particular phone.
2. Put the decompressed files `crbtfw21.tlv` and `crnv21.bin` from the local linux-firmware QCA package in `device-dump/bt/`.
   Keep the firmware and system images out of Git.
3. Configure the existing ARM64 release build and refresh the file lists.

   ```sh
   HOME="$PWD/toolchain/home" PATH="$PWD/toolchain/cmake/bin:$PWD/toolchain/ninja:$PATH" \
     cmake -DQCA_BT_FIRMWARE_DIR="$PWD/device-dump/bt" libernt/output-Clang-arm64-release
   TREE=release tools/build-target.sh qcah4 qcmodem qcomtouch bootloadercd preinstall_files preinstall_list
   ```

4. Check the image for `Windows/inf/qcah4.inf`, `Windows/system32/drivers/qcah4.sys` and both firmware files under
   `Windows/system32/drivers/qca/`. The Bluetooth, modem and touch drivers share clock and power registers. Build them together.

The helper adds a `qca,wcn3990` node with the Bluetooth address in little-endian order. Set `DTC_DIR` to the directory
containing U-Boot's built `dtc` and `fdtoverlay` when building out of tree.

## RAM test

Build the read-only `probe/uboot-ramtest.img` from [booting](booting.md). Run `tools/bt-uboot.sh`, then
`fastboot boot probe/uboot-bt.img` from stock Fastboot. Follow the RAM ISO procedure in the booting guide.
The helper rejects a RAM loader with writable storage ranges.

Use `sc.exe query qcah4` and `sc.exe query bthmini` to check for two running drivers. For a Classic pairing test,
make the peer discoverable, select it by name and check the confirmation code on both devices.
Restarting a RAM session loses the Pixel's pairing record. The peer may need to forget that pairing before a new attempt.

## Internal storage

For a fresh installation, follow [storage](storage.md). After building `probe/uboot-onboard.img`, run

```sh
tools/bt-uboot.sh --onboard
```

This creates `probe/uboot-bt-onboard.img` for `boot_b`. The helper checks the automatic onboard boot command and the
`system_b` and `vendor_b` sector ranges of the 64 GB Sargo. The RAM test image lacks this boot configuration.

To update an existing LiberNT installation and keep its files and settings, the tested procedure was as follows.

1. Back up the current `system_b` and `boot_b` in RAM U-Boot using the [partition backup commands](storage.md#installing).
   Use new filenames and keep the original Android backups. Verify the existing onboard loader against the boot backup.
2. Work on a copy of the installed NTFS image. Check it with `host-tools/bin/ntfsimg --check` from the release build.
   Use `--short-names --addfiles IMAGE LIST` with the matching entries from `boot/preinstall.effective.lst`.
   Compare every entry with the installed file (`--cat`) and update **everything whose code changed**, not only one
   feature. For Bluetooth these are `qcah4.sys`, `qcah4.inf`, both firmware files, `qcmodem.sys`, `qcomtouch.sys`,
   `bthmini.sys` and `bthci.dll`; for the cameras `qcomcam.sys`, `qcomcam.inf`, `ks.sys`, `camera.exe` and the shortcut
   `Camera.lnk`; for the battery and buttons `qcombatt.sys` and `qcombtn.sys`; and `ntoskrnl.exe`. An update that left
   out the camera files removed the Camera app.
3. Match the new files' permissions to the existing driver and INF files with `--security` and `--set-security`.
   Compare each file with its build output using `--cat`, compare the registry hives with the backup and run `--check` again.
4. A device that the installed system has already seen without a driver is marked as failed and stays without one:
   `ConfigFlags` is 0x40 in its key below `ControlSet001\Enum\FDT` in the `system` hive. Set it to 0x20 (reinstall) in
   the image, and the next start installs the driver. The cameras (`qcom_sdm670-camss`) needed this.
5. Pad a copy of the onboard Bluetooth image with zeros to the full 64 MiB of `boot_b`.
   Use `tools/part-write.py` from the host to write and verify `system_b` first, then `boot_b`.
   The existing EFI boot files on `vendor_b` stay in place. Reboot with slot B active.

## Hardware results and limits

On the test phone, product 0x0a, SoC 0x40010214 and ROM 0x0201 matched the firmware. The patch changed the HCI version
from 8 to 9. Read BD_ADDR returned the phone's own address. The controller reported seven 1024-byte ACL buffers.

A RAM session discovered 12 LE devices and one Classic device. The Classic device paired through
`BluetoothAuthenticateDeviceEx`. A separate `BluetoothGetDeviceInfo` call confirmed it was authenticated, remembered
and connected. A second discovery test with the release driver found 14 LE devices and the same Classic peer.
Pairing persistence across an installed reboot remains untested.

The firmware download takes about 17 seconds at 115200 baud. The driver does it in the background since 28 December 2026,
because it held up the start of the whole system before. Bluetooth is ready about 20 seconds after the start.

Until 28 December 2026 the radio often did not come up: 4 of 8 starts ended with `qcah4: transport start c0000186`, and Bluetooth was missing until
the next restart. The controller may send its debug log between the answers to the first commands, as data packets with the handle 2edc. The driver
took them for an error, and it read so slowly that two long ones used up the second it waited for an answer (`c00000b5`). Both are fixed:
sixteen starts in a row from RAM brought up the radio.

Still to do:

- A start that fails for another reason is not repeated. Bluetooth is then missing until the next restart.
- The link stays at 115200 baud, which makes the firmware download slow.
- There is no audio over SCO, so headsets do not work for calls.
- Pairing after a restart of an installed system is not tested.

The WCN3990 supplies are shared with Wi-Fi. The driver leaves those supplies enabled, powers down the Bluetooth UART
on D0 exit and releases the clock bits it added. It keeps the transmit side awake during D0. The transport polls at
115200 baud and has no SCO audio support.
