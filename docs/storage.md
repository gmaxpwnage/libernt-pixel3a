# Internal storage

LiberNT can live on the phone next to Android and start without a computer.

**This writes to the phone.** It replaces the second copy of Android in slot B. Android in slot A and your data stay. A mistake with other
partitions can stop the phone for good or lose its radio calibration, so change the scripts with care, and keep backups off the phone.

| Partition | Holds | Size |
|---|---|---|
| `system_b` | LiberNT, drive C: (NTFS), about 2 GB free | 3.0 GB |
| `vendor_b` | its boot files (FAT32) | 768 MB |
| `boot_b` | U-Boot | 64 MB |

## Before you start

- The bootloader is unlocked, and slot A is active and starts Android.
- **Turn off automatic system updates in Android.** An update installs into slot B and overwrites LiberNT.
- Your phone's partition table matches the numbers in `tools/part-write.py`. The script checks them and stops if they differ. The same
  numbers are in the device tree of the U-Boot fork (`libernt,writable-sectors`), where nothing checks them. Look at them if your phone is
  not a Pixel 3a with 64 GB.
- `device-dump/partitions/gpt-primary.bin` has the first 34 sectors of your phone's storage; the boot files name the partition by its ID.

## Installing

Build the U-Boot for tests from [booting.md](booting.md) with `sargo-log-readout.config` and save it as `probe/uboot-sargo-wifi.img`. The scripts
need its commands.

1. Build the installation and the U-Boot for `boot_b`:
   ```
   tools/install-image.sh probe/onboard $PWD/tools/hands-on.inf
   tools/uboot-onboard.sh
   ```
   For Bluetooth, also run `tools/bt-uboot.sh --onboard`. Use `probe/uboot-bt-onboard.img` in place of
   `probe/uboot-onboard.img` in step 4. Keep the RAM test loader separate.
2. Start the U-Boot for tests from RAM: `IMG=$PWD/probe/uboot-sargo-wifi.img tools/to-uboot.sh`
3. Back up slot B. The numbers are the first sector and the length:
   ```
   tools/part-backup.sh device-dump/partitions/boot_b.img 162600 131072
   tools/part-backup.sh device-dump/partitions/system_b.img 7832576 6381568
   tools/part-backup.sh device-dump/partitions/vendor_b.img 15787008 1572864
   ```
4. Write. Each command reads the whole partition back and compares it:
   ```
   tools/part-write.py system_b probe/onboard/system_b.img
   tools/part-write.py vendor_b probe/onboard/vendor_b.img
   tools/part-write.py boot_b probe/uboot-onboard.img
   ```
5. Restart into the stock bootloader (hold power and volume down) and run `fastboot set_active b` and `fastboot reboot`.
   The first start [copies the firmware from Android in slot A](building.md#firmware), and the phone restarts once by itself.

The stock bootloader refuses to write `system_b` and `vendor_b` itself. The images hold no firmware, but the boot
files name your phone's disk and partition, so they only start on your phone. An image with Bluetooth's U-Boot also has its Bluetooth address.

When [updating Bluetooth on an existing installation](bluetooth.md#internal-storage), keep a second set of backups.
Running `tools/install-image.sh` creates a fresh filesystem and registry. Writing that image to `system_b` replaces the installed system and its files.

## Going back to Android

Hold power and volume down until the bootloader shows, then `fastboot set_active a` and `fastboot reboot`. LiberNT stays installed. To
restore slot B, write the backups with `tools/part-write.py`.

## The boot slot

The stock bootloader gives a new slot three starts. Then it leaves the slot, unless the started system marked it as working. LiberNT knows
nothing about slots, so U-Boot does it: `slot_ok mmc 0 b` sets one bit of `boot_b` in the partition table before it starts LiberNT, and only
if slot B is the active one.

- The mark says that U-Boot found the boot files, not that LiberNT reached the desktop. If LiberNT hangs, change the slot yourself.
- `fastboot getvar slot-successful:b` shows it.
- The backup header of this phone's partition table uses the entries of the main table at sector 2. The entries at the end of the disk are old
  and do not match any header.

## Driver

`drivers/bus/sd/qcom.c` adds Qualcomm's part to LiberNT's SD core: 8 bits, HS400 with enhanced strobe at
192 MHz. On the test phone it reads 218 to 251 MB/s (163 while the system
was busy after its first start) and writes about 120 MB/s. High Speed, used until 1 January 2027, read 41 MB/s.

- HS200 takes over if HS400 fails, with the host's 16 sampling phases tried one by one. It read 130 MB/s with errors provoked on purpose.
  Without the supplies, clocks or host version that the fast modes need, the card stays at High Speed.
- HS400 takes 384 MHz from PLL 6, which the host halves. The host hears no answer in HS400 until the card clock is at full speed and
  its delay line has locked.
- After a failed transfer the driver sets the delay line again and repeats the transfer.
- DMA uses 64-bit addresses. With 32 bits, memory above 4 GB went through an uncached copy, and that limited reading to about 40 MB/s in any mode.
- Crash dumps work, inside the same writable sectors.
- Command queueing, which Android uses, is missing. So is HS400 without enhanced strobe.

- **Writes pass only inside the sectors that the device tree property `libernt,writable-sectors` names**, here `system_b` and `vendor_b`. Without the
  property the disk is read-only. Erasing and the card's settings follow the same rule.
- The card clock comes from PLL 6, which is source 2 of its generator.
- A reset of the host ends only after its power request is answered (status 0x240, clear 0x248, answer 0x24c).
- The data port returns the first word forever, so every transfer uses ADMA2.
- The host never reports a card.

## Wrong data after a read

Up to 27 December 2026 the system sometimes got old memory contents in place of the first page of a read, although the file was intact.
The modem then refused its firmware. "User Profile" error 1009 and starts that stalled most likely had the same cause. After two unfinished starts in a row
the boot manager starts Safe mode; one complete start ends that.

`IoFlushAdapterBuffers` skipped the cache maintenance for a buffer at address zero, which is how the file cache describes its first page. The
fix is the commit `[HAL] Drop the stale cache lines of the first page of a device read`. With test programs reading firmware during the start,
4 of 8 starts were bad before it (three stalled, one read wrong data) and none of 12 after it. Eight more starts with the release drivers were good too.

## What was tested

On one phone, on 26 December 2026:

- Checksums of six partitions, read in LiberNT, equal the backups. A write outside of LiberNT's partitions is refused.
- After a normal shutdown the registry is complete and a copied file of 6 MB is whole.
- Five power losses in a row: the registry recovered each time. Before the fix (`[NTOS:CM]`) the second one broke it for good.
- The stock bootloader accepts the mark of `slot_ok`, and a restart after it does not fall back to the bootloader.

On 1 January 2027, with HS400:

- Partition checksums are the same in every run, with errors provoked in HS400 and in HS200 too. 64 MB written and read back have no wrong word, also after sleep.
- A crash on purpose wrote a dump of 490 MB, and `MEMORY.DMP` was there after the restart.
- Asleep the phone took 351 mW, with the driver before it 334 mW (one measurement each).

Not tested: Android's start after `set_active a` since slot B holds LiberNT, a full disk, long use.
