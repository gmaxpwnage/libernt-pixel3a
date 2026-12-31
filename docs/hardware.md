# Hardware notes

| Block | Address and interrupt | LiberNT |
|---|---|---|
| CPU | 6 + 2 Kryo cores, starts at EL1, PSCI 1.1 through SMC | works |
| GICv3 | GICD 17a00000, GICR 17a60000, one region | works |
| Timer | 19.2 MHz, virtual timer on interrupt 19 | works; the number comes from the GTDT |
| RAM | 4 GB at 80000000 with many reserved holes | works |
| Debug UART | GENI a90000, SPI 357, on the SBU pins | output garbled |
| Display | DPU ae01000, 1080x2220 command-mode panel, firmware picture at 9c000000 | `drivers/directx/qcomdpu` |
| GPU | Adreno 615 v2 (6.1.5.1), 5000000; GMU 506a000; clocks 5090000; its own SMMU 5040000 | `drivers/directx/qcomadreno` |
| USB | DWC3 a600000, SPI 133, high speed only | `drivers/usb/qcomdwc3`; the port's role and 5 V are in `qcombatt`, see [USB-C port and docks](#usb-c-port-and-docks) |
| Touch | Synaptics RMI4 on GENI I2C a84000, address 20, interrupt GPIO 125, reset GPIO 99 | `drivers/hid/qcomtouch`, polls, a HID touch screen |
| Sensors | Behind the audio processor, stream 1803 of the system SMMU for its remote calls | `drivers/bus/qcmodem`, `drivers/hid/qcomsensor`, see [Sensors](#sensors-and-turning-the-screen) |
| Fingerprint | FPC1022 behind the secure world, interrupt GPIO 121, reset GPIO 134 | `drivers/biometrics/qcomfp`, see [Fingerprint sensor](#fingerprint-sensor) |
| Buttons | Behind the SPMI arbiter c440000 (v5, SPI 481). Power and volume down: PM660 block 0x008, bits 0 and 1, channel 7. Volume up: PM660L GPIO 7, block 0x2c6, active low, channel 146 | `drivers/input/qcombtn`, see [Buttons](#buttons) |
| Flash | PM660L block 0x3d3, channels 1 and 2 | `drivers/multimedia/qcomflash`, see [Flash](#flash) |
| eMMC | SDHCI-MSM v5 7c4000, SPI 641 | `drivers/bus/sd/qcom.c`, see [storage.md](storage.md#driver) |
| Pins | TLMM 3400000 | none |
| Clocks and regulators | GCC, RPMh | none; LiberNT keeps what U-Boot left on |
| Modem | 4080000, status 4180000, SPI 266, 449, 451; memory 8b000000 to 94800000; shared memory 86000000 | `drivers/bus/qcmodem` |
| Wi-Fi | WCN3990 at 18800000, SPI 414 to 425, firmware memory 94d00000, stream 40 of the system SMMU | `drivers/network/dd/qcomwlan` |
| SMMU of the system | 15000000 | none; the mappings of U-Boot stay in place, the Wi-Fi and cellular drivers open their own streams |
| Packet engine | IPA 3.5.1 at 1e40000, GSI 1e04000, SPI 311 and 432, streams 720 to 722 of the system SMMU | `drivers/bus/qcmodem`, `drivers/network/dd/qcomcell` |
| Audio processor | PAS 1, memory 95800000, SPI 170 and 172 | `drivers/bus/qcmodem`. Samples for the loudspeaker go through stream 1801 of the system SMMU |
| Sound chips | CS35L36 amplifiers (40 earpiece, 41 loudspeaker) and RT5514 microphone converter (57) on GENI I2C a88000. The amplifiers get their samples over pins 8 to 11 of the audio processor; pins 65 to 68 belong to the microphone converter | `drivers/bus/qcmodem`; calls use the earpiece |
| Sound of programs | 48 kHz, 10 ms at a time, through the audio processor to amplifier 41. Nothing watches how far the loudspeaker moves, so the amplifier stays at 6 dB (Android: 17 dB with protection) and everything below 300 Hz is taken out | `drivers/wdm/audio/drivers/qcomaudio`, see [Sound](#sound) |

LiberNT builds its ACPI tables from the device tree that the firmware hands over (`bootloader/uefi/fdtacpi.c`) and lists device tree nodes
as `FDT\<compatible>`, so there is no ACPI written by hand.

## Starting the GPU

The scripts did this from U-Boot before there was a driver, and still help when the driver does not start:
`gpu-power.sh`, `gpu-hfi.sh`, `gpu-core.sh`, in this order.

- The GPU management unit (GMU) powers the 3D core with RPMh votes. The votes come from the phone's command database, decoded by
  `tools/cmd-db.py`.
- Streams without a mapping fault in the GPU's SMMU (`sCR0` = 00200626), so the GMU needs a context bank too. There are five banks,
  at 5048000 + 1000 n.
- The secure world has to accept the "zap" image: PAS 13, calls 42000201 (metadata), 42000202 (memory) and 42000205 (verify).
- The SQE firmware is loaded without its first word.
- **Never read 5040004 to 504000c.** A read of four words at 5040000 stops the phone. Read documented registers one at a time.

## Sensors and turning the screen

The audio processor reads the sensors itself. `qcmodem` answers its remote calls, gives it the settings and passes the samples on; `qcomsensor` offers
each sensor as a HID sensor; the Sensor Service (`base/services/sensorservice`) finds out how the phone is held, and win32k turns the screen.

- All six sensors were found on the phone, and samples arrived from all but the proximity sensor. It reports near and far in a message of its
  own (769, a whole number), which `qcmodem` did not know until 30 December 2026. With the fix it followed a hand at
  the earpiece on the phone, near and far twice.
- **During a call the display and the touch screen are off while something is close to the proximity sensor**, and come back 250 ms after it is gone, also if the
  other side has hung up meanwhile. The Phone Service does this (`base/services/phonesvc/proximity.c`) and switches the sensor on only for a call. The power
  button turns the display on at the ear as well. A ringing call is not affected. A person
  used it in a real call on 30 December 2026. An older installation needs new `qcmodem.sys`, `win32k.sys`,
  `phoneservice.dll` and `sensorservice.dll`.
- **The settings come from your own phone**: the folder `sensors` of its `persist` partition, with the factory calibration. An installed LiberNT
  [copies it](building.md#firmware) at the first start. Never publish the folder or an image that holds it.
- **The device tree needs two nodes**: `sensors` with `compatible = "libernt,adsp-sensors"`, and `fastrpc` for the remote calls of the audio processor, with stream
  1803. The U-Boot fork has both. An older U-Boot in `boot_b` has to be replaced, or LiberNT finds no sensors.
- The screen can be locked in Settings, in the quick settings or with Win+O. Which programs count for the rotation preferences, the angles at which the
  screen turns, and some registry values are LiberNT's own choice, because Microsoft does not document them.
- The compositor turns the picture with the GPU, or dxgkrnl turns it with the CPU while there is no compositor. Since 31 December 2026 this is upstream's code, which replaced the
  code of this project, see `docs/kernel/display-rotation.md` in LiberNT. The compositor draws the mouse pointer while the screen is turned.
- With the replaced code, a turn needed seven surfaces of the size of the screen. Started from RAM, the phone often has memory for only six, and the turn failed with 0x80000011. Not measured with upstream's code.
- A person checked turning, the lock, touch and speed on the phone on 29 December 2026, with LiberNT in slot B and the replaced code. Upstream's code ran only in the emulator so far.
- Desktop icons that do not fit after a turn move to free places and return afterwards. The places are forgotten when Explorer restarts.
- Missing: other programs that use the gyroscope or compass, Active Edge.

## Fingerprint sensor

The FPC1022 on the back hangs on a bus that only the secure world may use. `qcomfp` (`drivers/biometrics/qcomfp`) loads Android's program for it there, which reads and
compares the fingers. LiberNT never sees a picture of a finger, only the program's encrypted templates.

- **It writes to the eMMC's replay protected memory (RPMB), which it shares with Android in slot A.** A finger can only be saved with a token of Android's gatekeeper, and
  gatekeeper keeps its own table there. The driver never programs a key. Whether Android's screen lock still works afterwards was not tested, so know your way back
  into Android before you set up a finger.
- **The program comes from your own phone**: `fpctzappfingerprint.*`. An installed LiberNT [copies it](building.md#firmware) at the first start. Never publish the
  files or an image that holds them.
- **The device tree needs the node** `fingerprint` with `compatible = "fpc,fpc1022"`. The U-Boot fork has it. An older U-Boot in `boot_b` has to be replaced.
- Nothing above the driver knows this sensor. `qcomfp` has the biometric driver interface of Windows, and its INF names the engine adapter of the chip
  (`qcomfpengine.dll`) and the sensor and storage adapters that come with LiberNT. The Windows Biometric Service (`base/services/wbiosrvc`) works the same way with
  the driver and adapters of another sensor, see `docs/services/biometric-sensors.md` in LiberNT.
- The service knows which finger belongs to whom. A finger needs an account with a password; the password is not stored. After five wrong touches only the
  password works.
- **Fingers that were set up before this change have to be set up again.** The first new finger removes the old templates from the sensor's store. An older
  installation also needs the registry entries of the new `qcomfp.inf`.
- Other programs use `winbio.dll`, `UserConsentVerifier` and `KeyCredentialManager`. The keys (RSA, 2048 bits) lie in a file that only the system account can read, not
  in hardware.
- The sign-in screen has a button for the on-screen keyboard, so that a password can be entered without a USB keyboard.
- Before each call into the secure world the driver writes back the caches of all processors. Without that nearly every start ended in a reset. **Why it helps is not
  known.**
- Tested by a person on 30 December 2026: started from RAM, 8 touches to set up a finger, 3 of 3 touches of it recognised and 2 of 2 of another finger refused; before
  that, 9 of 9 and 7 of 7 with the driver alone. Then with LiberNT in slot B. These are small numbers and say nothing about how often a wrong finger passes.
- Missing: attestation of the keys, WebAuthn, and the password as another way in the prompt of `UserConsentVerifier`. Not tested on the phone: that prompt and the
  keys with a real finger.

## Brightness

`qcomdpu` sends the brightness to the panel over the display serial interface at ae94000 and offers it to the monitor driver, so the sliders in Settings and in the
quick settings work.

- 101 levels, from 12 to 1023 of 1023 and spaced evenly for the eye. By Android's settings for the panel that is about 5 to 420 nits; nobody measured it.
- The Sensor Service follows the ambient light sensor with the default response of Windows 11. The switch is in Settings under System and in the quick settings.
- LiberNT's own choice, because Microsoft does not document it: a brightness picked by hand stays as a difference at other amounts of light. The speed of the
  change is LiberNT's own choice too.
- **An older installation** needs a new `qcomdpu.sys`, `ntoskrnl.exe`, `sensorservice.dll`, `powrprof.dll`, `explorer.exe` and `SystemSettings.exe`, and the key
  `TriggerInfo\1` of the service `SensorService` from `hivesys.inf`. Without the new kernel the switch has no effect until the next start.
- A program that switches the light sensor off, as `sensorcheck.c` does at its end, also stops it for the service.
- A person checked it on the phone on 29 December 2026, with LiberNT in slot B.
- Not tested: how much power the light sensor uses. The panels for the dock and Plasma themes, and the one without themes, have no switch.

## Buttons

`qcombtn` shows the three buttons to LiberNT as a small keyboard and a power button. A person pressed all three on 26 December 2026.

- By default a short press of the power button locks the phone and puts it to sleep, and the next press wakes it, see [Sleep](#sleep). Settings can choose another
  action. The system decides that, the driver only reports the press.
- A volume button that is held repeats. Each step changes the volume by 2%.
- **Only touch channels of the SPMI arbiter that the owner table (c40a700, 4 bytes each, low 3 bits) gives to this processor.** Reading a channel of another
  processor, for example channel 0 at c600100, stops the phone.
- Not tested: the emulator.

## Sleep

Sleep works, and it is the default action of the power button. It is Windows' modern standby: the processors go on, most other parts rest, and the modem still
receives calls. The kernel turns it on if the boot loader
sets the flag "low power S0 idle" in the ACPI tables, which it does for a device with a battery whose processors have idle states.

- The power button, Start > Sleep, a program or the sleep timeout start it. The display goes off, the screen is locked and the desktop programs stop. A program
  that asked the system to stay awake holds that off, on battery for five minutes at most.
- The power button wakes the phone to the lock screen. The volume buttons do not. The lock screen turns the display off again after a minute.
- While the phone sleeps, the panel and the touch controller sleep, no frames are sent, the motion and light sensors are off, and Wi-Fi is off unless it is
  connected. It starts again within 0.1 seconds after waking.
- Power from the battery, with everything loaded and no network joined: 1230 mW with the display on, 1000 mW with only the panel dark, 430 to 450 mW
  asleep. With a network joined it is 540 mW asleep, and the connection goes on.
- What is left, measured by leaving parts out: the modem about 110 mW, the graphics block about 40 mW, six idle processors about 60 mW. The clocks of the display
  and the speed of the processors make less than 15 mW each.
- TODO: idle processors are only halted (WFI), PSCI could power them down. The graphics block and the memory keep their power.
- **Do not lower the votes for the memory (MC0 and SH0) by hand**: the phone hung in the run that did this.
- **An older installation** needs new `winload.efi`, `ntoskrnl.exe`, `win32k.sys`, `powrprof.dll`, `msgina.dll`, `phoneservice.dll`, `sensorservice.dll`, `qcmodem.sys`,
  `qcomdpu.sys`, `qcomtouch.sys` and `qcomwlan.sys`. If "Shut down" was chosen for the power button in Settings, that choice stays and has to be changed there.
- A person used it on the phone on 30 December 2026, with LiberNT in slot B.
- An incoming call wakes the phone. The lock screen shows it with buttons to answer, decline and end it, on the page with the password as well. A person
  received a real call and answered it on the lock screen on 30 December 2026. Declining and ending a call there were tested only in the emulator with a
  pretended radio. It should also keep the display on during the call, which is not tested at all. An older installation needs new `msgina.dll`, `phoneservice.dll` and `phone.exe`.
- Not confirmed: a message that arrives during sleep, and how long a charge lasts.
- In the live image from RAM there is no sign-in, so nothing is locked and no program stops.

## Sound

A person listened to it on 26 December 2026: the system's sounds play and the volume follows. Tones, distortion and loudness were not measured.

- `qcomaudio` is the sound card that LiberNT sees. It mixes, sets the volume and hands 10 ms at a time to `qcmodem`, which owns the audio processor
  and the amplifiers. It needs the files of the audio processor (`adsp.*`, see [cellular.md](cellular.md#firmware)) and the device tree of the
  U-Boot fork, which names the SMMU stream.
- **Do not raise the amplifier's gain** or lower the 300 Hz limit without protection for the loudspeaker. Android has it, LiberNT does not.
- A call has priority. Programs that play go on in silence, at the normal pace.
- The amplifier turns off 3 seconds after the last sound.
- Not there: recording, the earpiece as a second channel, the loudspeaker during a call, sound when the modem does not start.

## Cameras

`qcomcam` drives the rear (IMX363) and the front (IMX355) camera and offers each as a Kernel Streaming capture filter with NV12 pictures, so Media Foundation programs find them. The Camera app is in the Start menu and has a menu to choose between them.

- Rear: 1512x2016, 1080x1920, 720x960, 480x640. Front: 1232x1640, 1080x1440, 600x800, 480x640. All at 30 frames per second.
- Both sensors combine two by two pixels, so the full 12 and 8 megapixels are not available. The image processor of the chip is not used: the driver makes the colours, exposure and white balance on the CPU.
- Tested on the phone on 27 December 2026: 720x960, 1512x2016, 600x800 and 1232x1640, both cameras at once, and 120 starts in a row.
- The Camera app turns the picture, the photos and the place of a tap with the screen. A person checked the picture on the phone on 29 December 2026.
- A person checked that the pictures are upright on both. The driver turns them itself, the rear by 270 and the front by 90 degrees clockwise.
- The driver only starts on this phone, because the wiring is in the code.
- Some starts showed no camera at all. That was a bug in LiberNT's streaming library, fixed in the `[KS]` commit.
- Once a supply of the camera did not switch on. The cause is not known; the drivers now repeat such a command and log `qcomspmi: command`.
- Missing: image stabilisation of the rear camera, controls other than focus and the torch, still pictures, flicker avoidance, suspend.

### Focus

The lens motor of the rear camera is an LC898219 at address 0x72 of the sensor's control bus. The front camera has a fixed lens.

- Programs use `KSPROPERTY_CAMERACONTROL_FOCUS` (`IAMCameraControl`), automatic or manual. The value is in steps of the motor, from 0 (far) to 1150 (near), not in millimeters.
- Autofocus is the default. It compares the sharpness of the middle of the picture at up to 13 positions and then around the best one, about 2.8 seconds at most. It starts again when the sharpness changes by more than 40%, and rests at the far end if there is nothing to focus on.
- The newer Windows controls are there as well: `KSPROPERTY_CAMERACONTROL_EXTENDED_FOCUSMODE` (auto, auto with lock, lock, continuous, manual), `_FOCUSSTATE`, `_ROI_CONFIGCAPS` and `_ROI_ISPCONTROL` with one focus region. The mode and the region send an event of `KSEVENTSETID_ExtendedCameraControl` when the lens has arrived, and can be cancelled. Without a stream they end at once: a search with the result `STATUS_DEVICE_NOT_READY`, the other modes with success.
- With a region, autofocus compares the sharpness only there. A region of less than 192 samples in one direction grows to that size.
- What a program sets with the newer controls ends when it closes the camera. The older control stays, as before.
- **Never write to address 0x73.** It is the permanent memory with the factory settings of the module. The driver only reads one byte of it.
- The registers come from Google's published kernel and from the draft driver of the sdm670-mainline project for this phone.
- Tested on the phone on 28 December 2026 with `tools/focuscheck.c` and `tools/phone-focus.cmd`: with a near object in a hand-held phone, five searches ended within 80 steps of the best position. Not tested: far objects, and how the steps relate to distances.
- The newer controls were tested on the same day with `tools/pointcheck.c` and `tools/phone-point.cmd`: a region search takes about 2.4 seconds. The direction of the region is checked only by the host test `qcomcam.autofocus`, against the conversion of the picture.
- Missing: `KSPROPERTY_CAMERACONTROL_EXTENDED_FOCUSPRIORITY`, which needs a pin for still pictures, the macro and normal ranges, and the phase detection of the sensor, which would be faster.

### Flash

`qcomflash` drives the white LED at the back (block 0x3d3 of the PM660L, channels 1 and 2). It follows Microsoft's "Flashlight Support" for Windows 11:

- Programs use the lamp interface (`GUID_DEVINTERFACE_LAMP`, `lamp.h`). One program at a time can open it, and the light goes out when it closes.
- The rear camera takes the LED while it streams. The lamp then answers `STATUS_RESOURCE_IN_USE`, and its program gets `GUID_LAMP_RESOURCES_LOST` and later `GUID_LAMP_RESOURCES_AVAILABLE`.
- The rear camera has the torch control `KSPROPERTY_CAMERACONTROL_EXTENDED_TORCHMODE`: off, on, and on with 0 to 100%.
- 100% is 500 mA for the LED, the limit in the device tree. The time limit of the chip is off for a torch, as in Linux.
- Tested on the phone on 28 December 2026 with `tools/flashcheck.c`. The pictures get brighter with the torch before the automatic exposure adapts.
- Missing: the photo flash (`KSPROPERTY_CAMERACONTROL_EXTENDED_FLASHMODE`), which needs a pin for still pictures, and an app with a flashlight button.

The Camera app has a photo button and a flash button: off, on or auto (the default). It lights the torch only for the photo, or makes the whole screen white if the camera has no torch, as the front one. In auto, it does so when the mean of the picture is below 60 of 255. It waits until the exposure and the lens have settled (at most 90 frames) and saves the frame. The light always has its full brightness. A slider sets the focus by hand, and a button next to it returns to autofocus. A tap on the picture focuses there, with a square that is white during the search and then green, or red if there was nothing to focus on. Photos have the size chosen in the Format menu, 720x960 at first, and go to `Pictures\Camera Roll`. The test is `tools/phone-camapp.cmd` with `tools/camclick.c`.

## Battery

`qcombatt` reports the battery through LiberNT's own battery class, so the tray, Power Options and `GetSystemPowerStatus` need nothing extra. It reads the fuel gauge (blocks 0x040, 0x041, 0x044 of the PM660) and the charger (0x010, 0x013, 0x016), and it runs the [USB-C port](#usb-c-port-and-docks). `qcomspmi` holds the arbiter code that it shares with `qcombtn`.

- Tested on the phone on 27 December 2026 with a full battery, on a USB port and with the cable pulled and put back. On battery it reported about 1.3 W. Not tested: charging below 100%.
- The firmware leaves a limit of 500 mA on a USB port, so the battery can drain under load. That is reported as discharging on external power.

What protects the battery:

| Protection | Where | Behaviour |
|---|---|---|
| Critical level | LiberNT kernel, as Windows documents it | At 5% (or the battery's own level if higher) the critical battery action runs. The default is hibernate; the phone cannot, so it shuts down, and programs may save first. `powercfg` settings `BATLEVELCRIT` and `BATACTIONCRIT` change it. |
| Empty battery | `qcombatt` | 3.3 V or a gauge at 0%, four readings in a row, is reported as `BATTERY_CRITICAL`. The same action runs at once, and programs cannot hold it up. |
| Last voltage | `qcombatt` | At 3.1 V the phone turns off even if the action is "do nothing". On a PC the firmware does this. |
| Overheating | thermal zone of `qcombatt` | The kernel shuts down at 68 °C, as Android does. |
| Charge limits | `qcombatt` | Android's table of current and voltage by temperature. No charging at 0 °C and below or at 55 °C and above, or when the battery cannot be read for a minute. The firmware's limits (2 A, 4.395 V) are never exceeded. |
| Battery defender | `qcombatt` | After 6 hours at 4.27 V and 35 °C the phone drains to 80% and stays there until it cools or is unplugged. |

- The firmware's charger settings come back at shutdown and when the driver stops.
- Tested on the phone with test builds that cut the supply, raised the voltage limit or faked a hot battery, and that restart where the real one turns off. A real low battery, a real power-off from it, the 3.1 V limit, the charge limits during a charge, and the defender are tested only against a model of the chips.
- Missing compared with Android: slowing the processor at a low voltage or high current, the USB port's temperature monitor, and the watchdog that restarts a frozen system. While the system is frozen nothing above runs, and only the chip's own limits are left.
- The gauge works with a battery profile that Android loads. The driver logs when the profile is missing; the charge level is then a guess.

## USB-C port and docks

`qcombatt` also decides whether the port takes or gives power, because the charger, the 5 V converter and the port share blocks of the PM660
(0x010, 0x011, 0x013, 0x014, 0x016).

- The port tries to take power first. If the other side has none, the phone supplies 5 V, with a limit of 1.5 A.
- The converter starts at a limit of 250 mA and goes up in steps, because a dock draws a lot at the moment it is plugged in.
- After too much current the 5 V stays off until the device is unplugged. It also goes off when the battery is empty.
- At shutdown the port gets the firmware's settings back.

Tested by a person on 28 December 2026 with one dock (VIA hub 2109:2817), in RAM sessions with test builds that also wrote extra log lines:

| Step | Result |
|---|---|
| Dock without a charger | mouse, keyboard, USB stick and SD card work; the phone used 1.6 to 1.7 W instead of 0.9 W |
| Dock with a charger | the phone runs on the dock's power |
| Charger pulled out of the dock | the phone takes over; the devices drop out and are back after about 5 to 10 seconds |
| Dock unplugged and plugged in again, twice | all devices come back |

Removing the dock used to leave USB dead until a restart. With nothing connected the xHCI controller stops its frame counter, and `usbport` waited
for the next frame before it finished removing a device. That was a bug in LiberNT's shared USB code, fixed in the `[USBPORT]` commit.

What does not work, and what is still to do:

- **A charger plugged into a dock that is already in use does not take over.** The phone goes on supplying power until the dock is plugged in again. Swapping
  the roles needs USB Power Delivery, which LiberNT does not have.
- **HDMI.** Google's board files for this phone limit the port to USB 2.0 and switch the DisplayPort part of the chip off, so DisplayPort over USB-C is
  very likely impossible. No circuit diagram was seen. An adapter that sends the picture as USB data (DisplayLink) would need a new driver.
- **Ethernet of the dock.** The ASIX AX88179A (0B95:1790) has no driver; `usbasix` covers only the AX88772B.
- **Installed systems** need the new `qcombatt.sys` and `usbport.sys`, and `qcah4.sys` for the Bluetooth fix of the same day; an update of the test phone's own installation is still to be done.
- Not tested: charging the battery from the dock (the charger chip held off at about 89%), too much current on the real phone, other docks, long use.
