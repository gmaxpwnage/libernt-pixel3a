# Building

The scripts expect this layout, with the forks checked out inside this repository (Git ignores them):

```
libernt-pixel3a/
  libernt/                    fork of LiberNT, branch sargo
  libernt/submodules/mesa/    fork of libernt-mesa, branch sargo
  u-boot/src/                 fork of U-Boot, branch sargo, see booting.md
  toolchain/                  cmake/bin, ninja, llvm, venv, home (see below)
  device-dump/                files from your own phone, only for tests from RAM (see Firmware below)
  device-dump/live.dtb        Android device tree from this phone
  probe/                      images and test programs
```

1. Clone the LiberNT fork: `git clone -b sargo https://github.com/gmaxpwnage/LiberNT.git libernt`.
2. Point its Mesa feed to the fork: copy `feeds.conf.default` to `feeds.conf`, change the line that starts with `src-git mesa` to
   `src-git mesa https://github.com/gmaxpwnage/libernt-mesa.git;sargo`, and run `scripts/feeds update mesa`. Upstream's Mesa does not have the drivers.
3. Provide the toolchain that LiberNT's own documentation describes. The scripts look for it in `toolchain/`: CMake in `cmake/bin`,
   Ninja in `ninja`, RosBE's LLVM in `home/.local/opt/rosbe/llvm`, and a Python environment with Mako and PyYAML in `venv`.
4. Run `tools/configure-release.sh`, then `TREE=release tools/build-target.sh bootcd`.

The script selects the target profile **Google Pixel 3a** (`-DLNTCONFIG_PROFILE=profile_pixel3a`), which sets `PIXEL3A_SUPPORT`. Without it, an ARM64 build has
none of the drivers of this phone, no Phone app and no firmware import. An existing build folder needs the option once.

`MESA_GALLIUM_FROM_SOURCE=ON` builds Mesa from the checkout.

For [Bluetooth](bluetooth.md), add the phone's Bluetooth address to the U-Boot device tree.
The `sargo` branch of this repository includes the helper for both RAM and internal storage.

## Firmware

The GPU, video decoder, modem, audio processor, Wi-Fi, Bluetooth and fingerprint sensor need programs that belong to Qualcomm, Google and others. The phone
checks the signature of most of them, so nobody else can write replacements. LiberNT does not contain them. `fwimport.exe` (`base/system/fwimport`)
runs at the first start of an installed system. It copies the files from Android's partitions on the same phone to
`C:\Windows\System32\drivers\qcom` and `qca`, and the phone restarts once.

- It needs Android's `vendor` and `modem` in the same slot, and `persist`. Installing LiberNT into slot B leaves slot A as the source.
- It only reads from Android's partitions. It accepts only a Pixel 3a (`ro.product.vendor.device=sargo`).
- Files that are already there stay. Afterwards there is an empty file `qcom\imported2`. If you delete it, the next start looks again.
- If a file is missing, the start screen says so. The rest is copied, and every start tries again.
- The Wi-Fi settings depend on where the phone was sold. The U-Boot fork passes the region on (`libernt,region`). An older U-Boot does not, and the
  file without a region is used.
- Tested on one phone on 31 December 2026: a person confirmed that the hardware works after the import. A phone call was only possible after one more
  restart, although LTE worked before it. The cause is not known yet. In the emulator, with the partitions of a real phone, all 231 files were the
  same as the originals.

**A system that runs from RAM gets no firmware this way**, because the restart loses the files. For your own tests, add the files from `device-dump/`:
`SWAP="$(tools/private-firmware.sh)" tools/auto-image.sh ...`. `tools/gpu-fw-get.sh` gets the GPU files from rooted Android. The options `QCOM_ADRENO_FIRMWARE_DIR`, `QCOM_MODEM_FIRMWARE_DIR`,
`QCOM_SENSOR_SETTINGS_DIR`, `QCOM_FINGERPRINT_FIRMWARE_DIR` and `QCA_BT_FIRMWARE_DIR` put the files into every image of a build. **Never share such an image.**
`tools/check-free.py libernt/output-Clang-arm64-release/boot/preinstall.effective.lst` checks a build.

Build the target `bootloadercd` after you add a driver or an INF. `bootcd` alone does not refresh the list of files that the image scripts read.

`tools/mesa-build.sh TARGET` rebuilds one Mesa target quickly. After a change to vkd3d-shader build `d3d12vk` first and then `adrenod3d`,
which links that library.
