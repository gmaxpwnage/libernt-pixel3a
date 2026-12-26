# LiberNT on the Google Pixel 3a

Notes and tools for running [LiberNT](https://github.com/LiberNT/LiberNT) on the Pixel 3a ("sargo", Snapdragon 670).
The system boots from RAM over USB. Nothing is written to the phone.

| Part | State |
|---|---|
| Boot, 8 CPU cores, timer, interrupts | works |
| Screen | works, with vertical sync from the display hardware |
| Touch | works, one finger as a mouse |
| USB keyboard and mouse | work through a hub that has a charger plugged in; the phone does not supply 5 V |
| GPU (Adreno 615) | OpenGL, Direct3D 10 to 12, Vulkan and the desktop run on it, see [docs/gpu.md](docs/gpu.md) |
| Wi-Fi (WCN3990) | scans, connects with WPA2 and passes data on 2.4 and 5 GHz, up to about 300 Mbit/s with 80 MHz channels, see [docs/wifi.md](docs/wifi.md) |
| Modem | runs only as the host of the Wi-Fi firmware; no calls, no mobile data |
| Internal storage, buttons, battery, audio, camera | no drivers |

**GPU work is paused as of 25 December 2026.** Close the memory hole in [docs/gpu.md](docs/gpu.md#open) before you run programs that
you don't trust.

## Where the code is

| Repository | Contents |
|---|---|
| [LiberNT fork](https://github.com/gmaxpwnage/LiberNT/tree/sargo), branch `sargo` | drivers and fixes, one commit per topic; Wi-Fi is in [`sargo-wifi`](https://github.com/gmaxpwnage/LiberNT/tree/sargo-wifi) |
| [libernt-mesa fork](https://github.com/gmaxpwnage/libernt-mesa/tree/sargo), branch `sargo` | freedreno (OpenGL, Direct3D 10/11) and Turnip (Vulkan) |
| This one | documentation, U-Boot settings, build and test scripts |

[docs/upstreaming.md](docs/upstreaming.md) lists the commits by topic and what each still needs for a pull request.

## Documents

- [Building](docs/building.md)
- [Starting it on the phone](docs/booting.md)
- [State of the GPU](docs/gpu.md)
- [Wi-Fi](docs/wifi.md)
- [Hardware notes](docs/hardware.md)
- [Testing](docs/testing.md)
- [Upstreaming](docs/upstreaming.md)

## Never publish

Images built with the GPU or modem firmware contain files that belong to Qualcomm. **Images with the modem firmware also hold the IMEI and radio
calibration of the phone they came from.** Logs of a Wi-Fi scan name the networks around you. `device-dump/` holds files from a phone, which can include its
serial number, IMEI and radio calibration. `.gitignore` covers both; keep it that way.

## AI assistance

The code, tests and documents were written with Claude (Anthropic) in Claude Code and tested on a real phone. LiberNT asks for this to be
said in pull requests and not in commit messages, so the commits of the two forks do not mention it.

## License

GPL-2.0-or-later, see [LICENSE](LICENSE). The code in the two forks has the licenses of the files around it.
