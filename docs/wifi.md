# Wi-Fi

The WCN3990 radio has its firmware inside the modem processor. So LiberNT first starts the modem, and then talks to the radio.

The code is in the branch `sargo` of the LiberNT fork. The phone ran the same commits on an older `master`; on
this branch it only started the radio and scanned.

| Part | Does |
|---|---|
| `drivers/bus/qcmodem` | starts the modem, serves its files from memory, sets the Wi-Fi firmware up |
| `drivers/network/dd/qcomwlan` | the network adapter: scan, connect, keys, data |
| `submodules/host-tests/qcomwlan` | tests that run on the PC, against a simulated firmware |

## State

Tested on one phone (G020G) with one home network on 2.4 and 5 GHz, WPA2 with AES: scan, connect, DHCP, IPv4 and IPv6 pings,
disconnect and connect again.

TCP to a PC on the same network, 6 seconds each, with one and with four connections:

| Band | Channel | Link rate | Received | Sent |
|---|---|---|---|---|
| 5 GHz | 80 MHz | 867 Mbit/s | 259 and 299 Mbit/s | 286 and 298 Mbit/s |
| 2.4 GHz | 20 MHz | 144 Mbit/s | 96 and 99 Mbit/s | 82 and 82 Mbit/s |

The numbers vary between runs: another one sent 212 Mbit/s on 5 GHz. A scan during a transfer slows it down for some seconds.

Not tested: channels of 40 MHz, channels with radar, long connections, a lost access point, and restarting the radio after its firmware fails.

Not there yet: channels of 160 MHz, hidden networks, TKIP, WPA3, and following an access point to another channel.

The radio follows the power saving mode of the system. While the phone sleeps and no network is joined, its firmware is off, see
[hardware.md](hardware.md#sleep).

## Address

The stock bootloader passes the phone's Wi-Fi address to U-Boot, in the device tree property `/chosen/cdt/cdb2/wlan_mac1`. The [U-Boot fork](https://github.com/gmaxpwnage/u-boot/tree/sargo)
copies it to `local-mac-address` of the Wi-Fi node, where the driver looks for it. With another U-Boot the driver makes up a new address at
each start.

## Firmware

An installed LiberNT [copies the files from the phone's Android](building.md#firmware) at the first start. For tests from RAM, take them from your own phone
while it runs rooted Android and put them into `device-dump/modem-fw`:

| File | From |
|---|---|
| `mba.mbn`, `modem.mdt`, `modem.b*`, `modemr.jsn`, `version.cfg` | modem partition |
| `wlanmdsp.mbn` | the vendor's firmware folder |
| `bdwlan.bin` | `bdwlan-sargo-<region>.bin`; the region is `ro.boot.hardware.radio.subtype`: 0 JPN, 1 ROW, 2 VZW, 3 USA |
| `ipa_fws.*`, `adsp.*` | only for [cellular](cellular.md) |
| `modem_fs1`, `modem_fs2`, `modem_fsg`, `modem_fsc` | copies of the partitions `modemst1`, `modemst2`, `fsg`, `fsc` |

**The last four hold the IMEI and the radio calibration.** Never publish them or an image that contains them, and never write to those
partitions. LiberNT works on the copies in memory and throws the modem's changes away.

U-Boot has to describe the modem and the radio in its device tree: use the [U-Boot fork](https://github.com/gmaxpwnage/u-boot/tree/sargo).

## Things that stop the phone

- Reading a section of the shared memory (86000000) that belongs to other processors, also through prefetching. Map it uncached.
- Reading the first registers of the system's SMMU (one of 15000000 + 0, 40, 44, 48, 54).
- Giving the radio a buffer before its SMMU stream is open.

## When the modem refuses its firmware

`qcmodem: the boot program stopped, status ffffffed instead of 4` in `C:\lastboot.log` means that the firmware in memory does not match its
hashes. Then there is no Wi-Fi and no cellular until the next start. On 27 December 2026 the files were intact and the memory was wrong,
because of the [stale cache lines](storage.md#wrong-data-after-a-read) in the kernel. Update `ntoskrnl.exe` if you see it.

## Order that the firmware needs

1. Shared memory item 134 (Google's board information) before the modem starts. Without it the radio task crashes after 0.3 s.
2. Services 14 (storage), 64 (registry) and 4096 (files) for the modem. The registry has to name `msm/modem/wlan_pd`.
3. Service 69: memory, board file, calibration, then the pipes and the mode.
4. Control endpoint, services, ready event, then the data interface: version, send bank, receive ring. Without the receive ring no beacon arrives.
5. To connect: start the channel, add the access point as a peer, wait until the data interface knows it, authenticate, associate, describe the
   peer, up, keys, authorize.
