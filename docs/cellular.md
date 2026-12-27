# Cellular

LTE data, text messages and calls. Everything runs from RAM, like the rest: nothing is written to the phone.

| Part | Does |
|---|---|
| `drivers/bus/qcmodem` | packet engine, services of the modem, audio processor, earpiece amplifier and microphone |
| `drivers/network/dd/qcomcell` | mobile broadband adapter (Windows WWAN interface 2.0) with emulated Ethernet frames, answers ARP and DHCP itself |
| `base/applications/phone` | `phone.exe` (Start menu, Phone) and `phonectl.exe` for scripts |
| `submodules/host-tests/qcomcell`, `phone` | tests that run on the PC |

The code is in the branch `sargo` of the LiberNT fork. It needs the device tree of the [U-Boot fork](https://github.com/gmaxpwnage/u-boot/tree/sargo).

## State

Tested on one phone in one network, on 26 December 2026.

| | |
|---|---|
| Data | address, name server, HTTP download of 255 KB. IPv4 only |
| Text messages | to and from the phone's own number, also in two parts, also during a call |
| Calls | to the phone's own number: ring, active, end; two in a row |
| Sound of a call | the other side heard nothing until 27 December 2026, because the microphone had no supply. With the fix, live sound from the microphone was recorded on its way to the modem during a call; **nobody has confirmed it by ear yet** |

Not tested: **emergency calls**, incoming calls, answering, texts from other phones, other networks, a lost connection.

Not there yet: loudspeaker and volume during a call, echo cancelling, key tones during a call, IPv6, calls without LTE (2G and 3G). Calls only ring while `phone.exe` runs.

**Do not rely on this for emergency calls.**

## Firmware

Besides the files for [Wi-Fi](wifi.md#firmware), `QCOM_MODEM_FIRMWARE_DIR` needs `ipa_fws.*` (packet engine) and `adsp.*` (audio processor), each an
`.mdt` with its `.b*` files, from your own phone. Without `adsp.*` data and texts work and dialing is
refused, but an incoming call can crash the modem.

## Try it

```
phonectl wait 60
phonectl send NUMBER "text"
phonectl call NUMBER 20
phonectl status
```

`self` stands for the number of the SIM card. `phonectl read` shows the messages that arrived, and `phone.exe` does not get those any more.

## Facts

- The microphone's supply (power chip block 3f1) gives no voltage until the master bias is on (register 46, bits 4 and 5), although its own register
  says that it is on. After that the microphone gives about 100 ms of loud noise, so the driver keeps it muted for the first 80 ms.
- The modem crashes when a call rings and the audio processor does not run, so the driver refuses to dial until it does.
- The audio processor stops after 10 seconds unless the registry service names `tms/pdr_enabled` for it.
- The modem crashes when it gets a failure as the answer to a request to service 49 (packet engine).
- A text sent in the first seconds after the phone is on the network arrives, but the modem often never answers the request. The driver offers texts
  10 seconds later. The cause is not known.
- Pings over about 1000 bytes got no answer in the tested network; TCP was fine.
