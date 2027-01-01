# Cellular

LTE data, text messages and calls, from RAM or from the [internal storage](storage.md).

| Part | Does |
|---|---|
| `drivers/bus/qcmodem` | packet engine, services of the modem, audio processor, earpiece amplifier and microphone |
| `drivers/network/dd/qcomcell` | mobile broadband adapter (Windows WWAN interface 2.0) with emulated Ethernet frames, answers ARP and DHCP itself |
| `base/services/phonesvc` | Phone Service (`PhoneSvc`, `phoneservice.dll`): the only program that opens the modem driver, receives calls and texts |
| `base/applications/phone` | `phone.exe` (Start menu, Phone) and `phonectl.exe` for scripts; both ask the service |
| `submodules/host-tests/qcomcell`, `phone` | tests that run on the PC |

The code is in the branch `sargo` of the LiberNT fork. It needs the device tree of the [U-Boot fork](https://github.com/gmaxpwnage/u-boot/tree/sargo).

## State

Tested on one phone in one network, on 26 to 28 December 2026.

| | |
|---|---|
| Data | address, name server, HTTP download of 255 KB. IPv4 only |
| Text messages | to and from the phone's own number, also in two parts, also during a call |
| Calls | to the phone's own number: ring, active, end; two in a row |
| Sound of a call | the other side heard nothing until 27 December 2026, because the microphone had no supply. With the fix, the microphone works: a person tested it in a call on the installed system that day |
| Phone Service | started by itself with the radio, received a text and notified, called, and worked again after a stop and start. From RAM, with the phone's own number |
| Key tones in a call | the modem accepts them: three keys in 0.9 s. Whether the other side hears them is not tested |
| Notifications with reply, answer and decline | in the emulator with a pretended radio; on the phone only the one for a text |
| Receive a call and answer it on the lock screen | a person did it on the installed system on 30 December 2026 |
| Decline and end a call on the lock screen | in the emulator with a pretended radio; not tested on the phone |
| Mute the microphone, in the app and on the lock screen | in the emulator with a pretended radio, and the driver against a model of the microphone converter. Written to the phone on 1 January 2027; whether the other side hears nothing is not tested |
| Close the window to hang up | in the emulator with a pretended radio; written to the phone on 1 January 2027, not tested there |
| Display and touch off at the ear | a person did it in a real call on 30 December 2026, see [hardware.md](hardware.md#sensors-and-turning-the-screen). A call that ends at the ear: only in the emulator, with a pretended radio and sensor |

Not tested: **emergency calls**, texts from other phones, other networks, a lost connection, the sound of the
ringtone, and the new app by touch on the phone. The service, the new app and the tones were also written to the internal storage on 29 December 2026, but not
tested there yet.

Not there yet: loudspeaker and volume during a call, echo cancelling, IPv6, calls without LTE (2G and 3G), texts on the lock screen.

**Do not rely on this for emergency calls.**

## Phone app and service

- The service starts when the modem driver offers its device interface. It keeps received texts and missed calls in
  `%ProgramData%\LiberNT\Phone\waiting.txt` until the app has saved them.
- `phone.exe /background` starts at sign-in and ends at once without a cellular radio. Closing the window hides the app, so calls ring and texts arrive
  without it. It also ends a call, but not one that only rings. Nobody is notified before the first sign-in; the service keeps what arrives until then.
- The history, with its unread marks, is in `%LOCALAPPDATA%\Phone\history.txt`. **It holds numbers and texts, and is not encrypted.**
- Only the system, administrators and local services may open the modem driver.
- An installed system from before this change needs the new files and also the registry entries of the service, `SvcHost`, `Run` and the sounds, from
  `image/data/hivesys.inf`, `hivesft.inf` and `hivedef.inf`, and the `Security` value from `qcmodem.inf`. A new installation has all of them.

## Firmware

Besides the files for [Wi-Fi](wifi.md#firmware), this needs `ipa_fws.*` (packet engine) and `adsp.*` (audio processor), each an
`.mdt` with its `.b*` files. An installed LiberNT [copies them from the phone's Android](building.md#firmware). Without `adsp.*` data and texts work and dialing is
refused, but an incoming call can crash the modem.

## Try it

```
phonectl wait 60
phonectl send NUMBER "text"
phonectl call NUMBER 20
phonectl status
phonectl tones CALL 12#
```

`self` stands for the number of the SIM card. `tones` works during a call, from a second window; `phonectl status`
shows the number of the call. `phonectl read` shows the messages that the app has not saved yet.

## Facts

- The microphone's supply (power chip block 3f1) gives no voltage until the master bias is on (register 46, bits 4 and 5), although its own register
  says that it is on. After that the microphone gives about 100 ms of loud noise, so the driver keeps it muted for the first 80 ms.
- The modem crashes when a call rings and the audio processor does not run, so the driver refuses to dial until it does.
- The modem refuses the voice service's request for a whole number of tones (28, error 24). Each tone is started (29) and stopped (2a).
- The audio processor stops after 10 seconds unless the registry service names `tms/pdr_enabled` for it.
- The modem crashes when it gets a failure as the answer to a request to service 49 (packet engine).
- A text sent in the first seconds after the phone is on the network arrives, but the modem often never answers the request. The driver offers texts
  10 seconds later. The cause is not known.
- Pings over about 1000 bytes got no answer in the tested network; TCP was fine.
