# Testing

## On the phone, unattended

```
tools/auto-image.sh phone probe/test.iso tools/full-round.cmd
tools/phone-auto.sh probe/test.iso new.log picture
tools/compare.py old.log new.log
```

The phone has to be in fastboot. `phone-auto.sh` starts the image, waits until the script on it has restarted the phone, and fetches the log
and pictures of the screen. The log lives in the memory that Android uses for crash logs, which survives a restart. It needs the second
U-Boot image from [booting.md](booting.md).

An image needs two things that the scripts do not build by themselves:

- `toolchain/ramlog-release.sys`, the driver that writes the log and drives the watchdog:
  `TREE=release tools/kmod.sh $PWD/toolchain/ramlog-release.sys $PWD/tools/ramlog/ramlog.c`
- the in-tree test programs in `probe/`, from the build tree that `tools/configure-tests.sh` makes. `tools/full-tests.py` changes a test so
  that it also runs the parts it skips on real hardware.

Read a failure with `tools/failing.sh LOG TEST` and look up addresses with `tools/where.py`.

### Cellular

`tools/phone-cell.sh NAME` checks the Phone Service from RAM: its start by the radio, a text and a call to the phone's own number, key tones, and a
restart of the service. `CMD=tools/phone-cell-send.cmd` sends more texts, one during a call. It needs a SIM card, and the texts and calls may cost money.
**The logs in `logs/cell/` hold your phone number and texts, and the image holds the IMEI: share neither.**

### Proximity sensor

`CMD=tools/phone-prox.cmd MORE=proxlive tools/phone-sensors.sh NAME`, after `tools/build-probe.sh proxlive`, shows near or far in the whole screen. Someone has to
cover the top edge of the screen by hand, twice. It ends by itself.

### Fingerprint sensor

`tools/phone-finger.sh NAME` checks the driver from RAM without a finger. With `CMD=tools/phone-finger-hands.cmd` a person follows the steps on the screen and touches the
sensor. `CMD=tools/phone-hello.cmd` and `CMD=tools/phone-hello-hands.cmd` do the same through the service and `winbio.dll`, with
`MORE="hellocheck winbio_apitest consent_winetest cryptowinrt_winetest"` and these tests copied to `probe/` (the third is `windows_security_credentials_ui_userconsentverifier_winetest`).
**The tests write to the RPMB**, see [hardware.md](hardware.md#fingerprint-sensor), and the image holds the phone's own program: do not share it.

## Starting from the storage

`tools/phone-onboard.sh NAME` starts the LiberNT in slot B with the test U-Boot from RAM and fetches its log to `logs/emmc/`. Build the
installation with a script that ends in a restart:

- `SCRIPT=$PWD/tools/phone-emmcboot.cmd MORE=emmccheck tools/install-image.sh OUT` checks the storage and shuts down normally.
- `tools/phone-emmccrash.cmd` writes to the registry and then resets the phone at once, as a power loss does.

**Never end a script on installed LiberNT with `runtests -restart`** unless you mean a power loss: it loses what is not written yet.

## In the emulator

`tools/qemu.sh` runs an image in an emulated ARM64 PC. `tools/emu/start-d3d.sh` and `tools/emu/vk.sh` add a stand-in GPU
(`tools/emugpu/`): it runs the real driver code for buffers, queues and waits, but draws nothing. So the emulator finds crashes and wrong
waits, and only the phone shows wrong pictures.

### Phone app without a phone

```
tools/emu/phone-build-fake.sh
PROGS=runtests TREE=release REPLACE="Windows/system32/phoneservice.dll=$PWD/probe/phoneui/phoneservice-fake.dll" \
  RUNFILE=$PWD/tools/emu/phone-fake.cmd tools/gpu-iso.sh $PWD/probe/phone-fake.iso
tools/qemu.sh start probe/phone-fake.iso -qmp unix:$PWD/probe/qmp,server,nowait
python3 tools/emu/phone-mouse.py probe/qmp 400,300
```

The real app and service run with a pretended radio (`phone-fake-radio.c`). A text and a call arrive by themselves. Files in `X:\phonetest` make
more happen: `sms` and `long` (a number, a space and the text), `part` (only the second half of a text), `ring` (a number), `answer` and `hang`. The proximity
sensor is pretended as well, and covered while the file `near` exists. `log.txt` there lists what the app asked of the radio. `phone-mouse.py` clicks, holds and drags at points of the 800x600 screen.

### Fingerprint and sign-in without a phone

```
tools/emu/finger-build-fake.sh
tools/emu/finger-disk.sh
tools/emu/finger-disk.sh start
tools/emu/f.sh type "{win-l}" wait 3 touch 1 shot locked
```

This makes an installed system on a virtual disk, because the live image has no sign-in screen. It needs a copy of your phone's partition table in
`device-dump/partitions/gpt-primary.bin` and the test programs. The service, the adapters, the INF and the upper half of the driver are the real ones; only the sensor
behind them is pretended (`finger-fake.c`), on the emulator's test device `edu`. `finger-touch.sh N` is a touch of finger N, and 0 cannot be read. `f.sh` types, clicks,
touches and takes pictures. The fingers stay after a restart inside the system, and `finger-disk.sh start` forgets them.

The pretended driver is not in the build's catalog, so this disk starts with `nointegritychecks` (`UNSIGNED=1` of `install-image.sh`). Never use that for the phone.

### Phone Service with another radio

```
tools/emu/cell-build-fake.sh
REAL=1 UNSIGNED=1 SWAP="Windows/system32/drivers/cellfake.sys=$PWD/probe/finger/cellfake.sys Windows/inf/cellfake.inf=$PWD/probe/finger/cellfake.inf" tools/emu/finger-disk.sh
tools/emu/finger-disk.sh start
```

`cell-fake.c` is a small driver with nothing but the interface of `libernt/drivers/cellradio.h`, so the unchanged service and app run with a radio that is not the
phone's. A dialled number rings and answers, calls back 6 s after the end, and a sent text gets a reply. At the very first start after the driver was installed the
service does not start by itself (`sc start phonesvc`); from the next start on it does.

### Display at the ear without a phone

```
tools/build-probe.sh earcheck hellocheck
tools/emu/phone-build-fake.sh
tools/emu/touch-build-fake.sh
tools/emu/earcheck.sh make ear
tools/emu/earcheck.sh run ear
```

This plays calls on an installed system with modern standby and compares the display with what it should be, also with a finger on the screen. It needs the
same as `finger-disk.sh` above, and takes about a minute for the disk and two for the run. With `SENSOR=hid`, after `tools/emu/sensor-build-fake.sh`, the emulator's
tablet is the proximity sensor, so the real code that reads sensors runs too. `earcheck.sh swap` puts other files into a finished disk, for example an older `win32k.sys`.

### Turning the screen, touch and camera

`tools/emu/turn-icons.cmd` as `RUNFILE`, with `PROGS="runtests rotcheck"`, fills the desktop and turns the screen in every direction. The emulator's window shows the
panel, so a turned picture lies on its side, while the positions of its mouse follow the turned picture. `touch-build-fake.sh` makes the emulator's tablet a touch
screen with one finger, and `camera-build-fake.sh` builds the Camera app with two pretended cameras. The emulator cannot test turned frames that are flipped, because
there the GPU that draws is not the one that shows. The compositor starts there about a minute after the boot; before that, `DwmFlush` fails and Windows' graphics code draws alone.

## On the PC

- Host tests in LiberNT: `qcomwlan.networks`, `qcomwlan.link`, `qcomwlan.connection`, `qcomcell.frames`, `phone.ear`, `phone.pdu`, `phone.status`, `phone.history`, `phone.layout`, `phone.toast`, `phone.store`, `phone.tones`, `phone.wait`, `phone.hangup`, `phone.mute`, `qcomadreno.memory`, `qcomadreno.protect`, `spb.qcomtouch`, `input.qcombtn`, `battery.qcombatt`, `usb.usbport_stopped_frames`, `qcomcam.convert`, `qcomcam.flash`, `qcomcam.autofocus`, `qcomcam.focus`, `camera.shot`, `camera.point`, `camera.turn`, `sensors.orientation`, `sensors.brightness`, `dxgkrnl.qcompanel`, `qcomfp.secure`, `wbiosrvc.store`, `wbiosrvc.core`, `cryptowinrt.publickey`, `sdbus.protected`, `bootloader.arm64_no_map`, `msgina.keyboard`, `sensors.reports`, `sensors.qcmodem_remote_calls`, `sensors.qcmodem_samples`, `sensors.touch_reports`, `win32k.auto_rotation`, `shell32.icon_cells`, `bluetooth.qcah4`, `bluetooth.qcah4_start`, `halext.dma_first_page`, `audio.ks_factory_interfaces`, `ke.po_battery_alarm`, `audio.qcomaudio`, `audio.qcmodem_playback`, `opengl32.icd_loader`,
  `sdbus.write_fence`, `mountmgr.boot_volume_letter`, `config.attach_recovered_hive`.
- `tools/slot-ok-test.c` runs U-Boot's `slot_ok` on copies of your phone's partition tables, with a power loss after every write.
- `tools/fakegpu.c` answers like the kernel driver for a Mesa that is built for the PC, decodes every command stream and reports malformed
  packets.

## Small programs

| Program | Checks |
|---|---|
| `runtests.c` | runs each test of a test program in its own process and reports crashes with their place |
| `adrenotest.c` | kernel driver alone, including programs that hang the GPU on purpose |
| `vkcheck.c`, `dgccheck.c` | Vulkan, and commands that the GPU generates |
| `gpusleep.c` | the GPU is switched off when idle and comes back with the next work, which is right, in time and without a restart |
| `sharecheck.c` | shared display memory: the GPU loses a freed surface, and a wait covers the work of other programs |
| `cachecheck.c` | the shader cache on disk, in three runs |
| `gpu-sleep.sh` | the GPU's sleep and wake step by step from U-Boot, without LiberNT; after `gpu-power.sh` and `gpu-hfi.sh` |
| `vorder.c` | vertex order and winding of every primitive type |
| `camtest.c` | cameras through Media Foundation: sizes, frame rate, brightness and many starts in a row; `phone-camera.cmd` runs it with `MORE=camtest tools/auto-image.sh`. **Its log holds small pictures of what the cameras saw.** |
| `emmccheck.c` | storage: checksums of partitions, speed, and that a write outside of LiberNT's partitions is refused |
| `rotcheck.c` | turns the screen, directly or as the Sensor Service does; `phone-turn.cmd` runs it on the phone |
| `sensorcheck.c` | reads every HID sensor; `phone-sensors.sh` runs it on the phone. The image and the log are private |
| `proxlive.c` | shows live what the proximity sensor reports; `phone-prox.cmd` runs it on the phone |
| `earcheck.c` | plays calls and checks the display at the ear, in the emulator only; `emu/earcheck.sh` runs it |
| `brightcheck.c` | sets, reads and watches the brightness, and switches the automatic one; `phone-bright.cmd` runs it with API tests, see the head of `phone-sensors.sh` |
| `fingercheck.c`, `hellocheck.c` | use the fingerprint sensor: the driver alone, and the way other programs do |
| `sleepcheck.c` | starts sleep, measures the power from the battery and lists what wakes the processors; `phone-sleep.cmd` runs it with `MORE=sleepcheck tools/auto-image.sh`. While the phone charges the numbers mean nothing |
| `emu/standby-dtb.sh` | makes a device tree that gives the emulated machine modern standby as on the phone, without a power button. It needs `dtc` in `toolchain/qemu/usr/bin` |
| `emu/standby-flag.py` | gives the emulated PC modern standby together with its power button (`tools/qemu.sh cmd system_powerdown`), see its head |
| `osktouch.c`, `uiscale.c` | touches the screen, and sets its scale |
| `exitbusy.c` | programs that end while the GPU has their work queued |
| `pacebench.c`, `showbench.c`, `timerbench.c`, `screenread.c`, `readback.c` | timing of frames, windows, waits and reads |

`phone-39.cmd` is the full GPU round and `phone-41.cmd` a short one; `gpu-image.sh` makes their images, which contain Qualcomm firmware and are private.
`d3d11 variant_heap` needs 40 s on the phone and switches page heap on for its program. If it is stopped before its end, page heap stays on and the
Direct3D 11 tests after it become very slow.

`tools/venus-image.sh probe/video.iso tools/phone-dxva.cmd` makes an image that decodes videos on the video hardware and logs their checksums. Give it the
videos and an `ffmpeg.exe` in `FILES`, and compare the log with `tools/dxva-host/compare.py LOG`. The expected checksums go to
`device-dump/venus/play/expected.txt`. `tools/phone-mf.cmd` measures Media Foundation with `mfspeed`, which needs
`MORELIBS="d3d11 mfplat mfreadwrite ole32 mfuuid uuid" tools/build-probe.sh mfspeed`. An image without the modem's firmware has no sound: the loudspeaker
needs it.
