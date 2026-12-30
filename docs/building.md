# Building

The scripts expect this layout, with the forks checked out inside this repository (Git ignores them):

```
libernt-pixel3a/
  libernt/                    fork of LiberNT, branch sargo
  libernt/submodules/mesa/    fork of libernt-mesa, branch sargo
  u-boot/src/                 fork of U-Boot, branch sargo, see booting.md
  toolchain/                  cmake/bin, ninja, llvm, venv, home (see below)
  device-dump/gpu/firmware/   files from your own phone
  device-dump/modem-fw/       files from your own phone, for Wi-Fi and cellular
  device-dump/bt/             decompressed WCN3990 patch and NVM for Bluetooth
  device-dump/live.dtb        Android device tree from this phone
  probe/                      images and test programs
```

1. Clone the LiberNT fork: `git clone -b sargo https://github.com/gmaxpwnage/LiberNT.git libernt`.
2. Point its Mesa feed to the fork: copy `feeds.conf.default` to `feeds.conf`, change the line that starts with `src-git mesa` to
   `src-git mesa https://github.com/gmaxpwnage/libernt-mesa.git;sargo`, and run `scripts/feeds update mesa`. Upstream's Mesa does not have the drivers.
3. Provide the toolchain that LiberNT's own documentation describes. The scripts look for it in `toolchain/`: CMake in `cmake/bin`,
   Ninja in `ninja`, RosBE's LLVM in `home/.local/opt/rosbe/llvm`, and a Python environment with Mako and PyYAML in `venv`.
4. Copy the GPU firmware from your phone while it runs rooted Android: `tools/gpu-fw-get.sh`.
5. Run `tools/configure-release.sh`, then `TREE=release tools/build-target.sh bootcd`.

`MESA_GALLIUM_FROM_SOURCE=ON` builds Mesa from the checkout, and `QCOM_ADRENO_FIRMWARE_DIR` names the firmware
folder. Without the firmware the image builds, but the GPU driver does not start.
`QCOM_MODEM_FIRMWARE_DIR` does the same for the modem and Wi-Fi, see [wifi.md](wifi.md) and [cellular.md](cellular.md). Never share an image that was built with it.

For the [sensors](hardware.md#sensors-and-turning-the-screen), `QCOM_SENSOR_SETTINGS_DIR` names a private copy of the phone's sensor settings.
For the [fingerprint sensor](hardware.md#fingerprint-sensor), `QCOM_FINGERPRINT_FIRMWARE_DIR` names a folder with the phone's `fpctzappfingerprint.*`.

For [Bluetooth](bluetooth.md), set `QCA_BT_FIRMWARE_DIR` in the ARM64 build and add the phone's Bluetooth address to the U-Boot device tree.
The `sargo` branch of this repository includes the helper for both RAM and internal storage.

Build the target `bootloadercd` after you add a driver or an INF. `bootcd` alone does not refresh the list of files that the image scripts read.

`tools/mesa-build.sh TARGET` rebuilds one Mesa target quickly. After a change to vkd3d-shader build `d3d12vk` first and then `adrenod3d`,
which links that library.
