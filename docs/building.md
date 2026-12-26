# Building

The scripts expect this layout, with the forks checked out inside this repository (Git ignores them):

```
libernt-pixel3a/
  libernt/                    fork of LiberNT, branch sargo
  libernt/submodules/mesa/    fork of libernt-mesa, branch sargo
  toolchain/                  cmake/bin, ninja, llvm, venv, home (see below)
  device-dump/gpu/firmware/   files from your own phone
  probe/                      images and test programs
```

1. Clone the LiberNT fork: `git clone -b sargo https://github.com/gmaxpwnage/LiberNT.git libernt`. For the version that was tested on the
   phone take the branch `sargo-round34`.
2. Point its Mesa feed to the fork: copy `feeds.conf.default` to `feeds.conf`, change the line that starts with `src-git mesa` to
   `src-git mesa https://github.com/gmaxpwnage/libernt-mesa.git;sargo`, and run `scripts/feeds update mesa`. Upstream's Mesa does not have the drivers.
3. Provide the toolchain that LiberNT's own documentation describes. The scripts look for it in `toolchain/`: CMake in `cmake/bin`,
   Ninja in `ninja`, RosBE's LLVM in `home/.local/opt/rosbe/llvm`, and a Python environment with Mako and PyYAML in `venv`.
4. Copy the GPU firmware from your phone while it runs rooted Android: `tools/gpu-fw-get.sh`.
5. Run `tools/configure-release.sh`, then `TREE=release tools/build-target.sh bootcd`.

Two CMake options matter: `MESA_GALLIUM_FROM_SOURCE=ON` builds Mesa from the checkout, and `QCOM_ADRENO_FIRMWARE_DIR` names the firmware
folder. Without the firmware the image builds, but the GPU driver does not start.

`tools/mesa-build.sh TARGET` rebuilds one Mesa target quickly. After a change to vkd3d-shader build `d3d12vk` first and then `adrenod3d`,
which links that library.
