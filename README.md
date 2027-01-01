# LiberNT on the Google Pixel 3a

Notes and tools for running [LiberNT](https://github.com/LiberNT/LiberNT) on the Pixel 3a ("sargo", Snapdragon 670).
The system starts from RAM over USB, which writes nothing to the phone, or from the internal storage next to Android, see
[docs/storage.md](docs/storage.md).

| Part | State |
|---|---|
| Boot, 8 CPU cores, timer, interrupts | works |
| Screen | works, with vertical sync from the display hardware; the brightness can be set and follows the light, see [docs/hardware.md](docs/hardware.md#brightness) |
| Touch | works as a touch screen with up to ten fingers; more than one is not tested yet |
| Sensors | accelerometer, gyroscope, compass, pressure, light and proximity arrive as HID sensors; the screen turns with the phone and can be locked, and is off at the ear during a call, see [docs/hardware.md](docs/hardware.md#sensors-and-turning-the-screen) |
| Fingerprint sensor | set up in Settings, then unlocks and signs in; other programs can use it through WinBio and Windows Hello. **It writes to a memory that it shares with Android**, see [docs/hardware.md](docs/hardware.md#fingerprint-sensor) |
| USB-C dock, keyboard, mouse, storage | work with and without a charger in the dock; the phone supplies 5 V when the dock has none. No HDMI and no Ethernet from the dock, see [docs/hardware.md](docs/hardware.md#usb-c-port-and-docks) |
| GPU (Adreno 615) | OpenGL, Direct3D 10 to 12, Vulkan and the desktop run on it, see [docs/gpu.md](docs/gpu.md) |
| Video decoder (Venus) | H.264, HEVC Main and VP9 up to 4096x2304 in Direct3D 11, 1080p plays smoothly; needs the newest U-Boot, see [docs/gpu.md](docs/gpu.md#video-decoder) |
| Wi-Fi (WCN3990) | scans, connects with WPA2 and passes data on 2.4 and 5 GHz, up to about 300 Mbit/s with 80 MHz channels, see [docs/wifi.md](docs/wifi.md) |
| Bluetooth (WCN3990) | Classic and LE discovery and Classic pairing worked in a RAM session; the radio starts in the background, about 20 seconds after the start, and came up in sixteen of sixteen starts from RAM; no audio for calls, see [docs/bluetooth.md](docs/bluetooth.md) |
| Cellular | LTE data over IPv4, text messages and calls over LTE, the microphone works in a call; a service receives calls and texts while the app is closed, tested only with the phone's own number, see [docs/cellular.md](docs/cellular.md) |
| Buttons | power (locks and sleeps, or wakes), volume up and volume down work, see [docs/hardware.md](docs/hardware.md#buttons) |
| Sleep | works, and is what the power button does by default; Wi-Fi stays connected and a call wakes the phone; about 440 mW asleep, or 540 mW with Wi-Fi connected, instead of 1230 mW with the display on, see [docs/hardware.md](docs/hardware.md#sleep) |
| Sound | programs play on the bottom loudspeaker, in mono, with a working volume control; quieter than in Android on purpose, silent during calls, no recording, see [docs/hardware.md](docs/hardware.md#sound) |
| Internal storage | works, about 40 MB/s; LiberNT can be installed in slot B and start without a computer, see [docs/storage.md](docs/storage.md) |
| Battery | charge, voltage, power, temperature and external power are reported, also with the cable out; shuts down on a low, empty or overheated battery; charging below 100% is not yet tried, see [docs/hardware.md](docs/hardware.md#battery) |
| Camera | both cameras work in the Camera app at 30 frames per second, up to 3 megapixels, with autofocus, tap to focus and flash for the rear one; the picture turns with the screen, see [docs/hardware.md](docs/hardware.md#cameras) |

**The installer image 2026.12.31 still has a memory hole in the GPU driver.** Do not run programs there that you don't trust. The branches below have
the fix since 31 December 2026. [docs/gpu.md](docs/gpu.md#open) lists what is open.

## Where the code is

| Repository | Contents |
|---|---|
| [LiberNT fork](https://github.com/gmaxpwnage/LiberNT/tree/sargo), branch `sargo` | drivers and fixes, one commit per topic |
| [libernt-mesa fork](https://github.com/gmaxpwnage/libernt-mesa/tree/sargo), branch `sargo` | freedreno (OpenGL, Direct3D 10/11) and Turnip (Vulkan) |
| [U-Boot fork](https://github.com/gmaxpwnage/u-boot/tree/sargo), branch `sargo` | device tree, settings and fixes to start LiberNT from RAM or from the storage |
| This one | documentation, build and test scripts |

[docs/upstreaming.md](docs/upstreaming.md) lists the commits by topic and what each still needs for a pull request.

## Documents

- [Building](docs/building.md)
- [Starting it on the phone](docs/booting.md)
- [Internal storage](docs/storage.md)
- [State of the GPU](docs/gpu.md)
- [Wi-Fi](docs/wifi.md)
- [Bluetooth](docs/bluetooth.md)
- [Cellular](docs/cellular.md)
- [Hardware notes](docs/hardware.md)
- [Testing](docs/testing.md)
- [Upstreaming](docs/upstreaming.md)

## Never publish

A normal build contains no firmware: LiberNT [copies it from the phone's own Android](docs/building.md#firmware) at the first start.
Images built with one of the firmware options, or with `tools/private-firmware.sh`, contain files that belong to Qualcomm, Google and others.
**With the modem firmware they also hold the IMEI and radio calibration of the phone they came from.** The same is true for a copy of an installed
system. `tools/check-free.py files.lst` looks for such files in the list of an image. Logs of a Wi-Fi scan name the networks around you. `device-dump/` holds files from a phone, which can include its
serial number, IMEI and radio calibration. `.gitignore` covers both; keep it that way.

## AI assistance

The code, tests and documents were written with Claude (Anthropic) in Claude Code and tested on a real phone. LiberNT asks for this to be
said in pull requests and not in commit messages, so the commits of the LiberNT and Mesa forks do not mention it.

## License

GPL-2.0-or-later, see [LICENSE](LICENSE). The code in the forks has the licenses of the files around it.
