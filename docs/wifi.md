# Wi-Fi

The WCN3990 radio has its firmware inside the modem processor. So LiberNT first starts the modem, and then talks to the radio.

The code is in the branch `sargo-wifi` of the LiberNT fork, on top of `sargo-round34`.

| Part | Does |
|---|---|
| `drivers/bus/qcmodem` | starts the modem, serves its files from memory, sets the Wi-Fi firmware up |
| `drivers/network/dd/qcomwlan` | the network adapter: scan, connect, keys, data |
| `submodules/host-tests/qcomwlan` | tests that run on the PC, against a simulated firmware |

## State

Tested on one phone (G020G) with one home network on 2.4 GHz, WPA2 with AES on a 20 MHz channel: scan, connect, DHCP, IPv4 and IPv6 pings,
disconnect and connect again. The scan also finds networks on 5 GHz.

Not tested: connecting on 5 GHz, transfer speed, long connections, a lost access point, and restarting the radio after its firmware fails.

Not there yet: channels of 40 and 80 MHz, power saving, hidden networks, TKIP, WPA3, and following an access point to another channel.
The driver does not read the phone's own MAC address. It makes up a new one at each start.

## Firmware

The files come from your own phone while it runs rooted Android. Put them into one folder and configure with
`-DQCOM_MODEM_FIRMWARE_DIR=<folder>`:

| File | From |
|---|---|
| `mba.mbn`, `modem.mdt`, `modem.b*`, `modemr.jsn`, `version.cfg` | modem partition |
| `wlanmdsp.mbn` | the vendor's firmware folder |
| `bdwlan.bin` | `bdwlan-sargo-<region>.bin`; the region is `ro.boot.hardware.radio.subtype`: 0 JPN, 1 ROW, 2 VZW, 3 USA |
| `modem_fs1`, `modem_fs2`, `modem_fsg`, `modem_fsc` | copies of the partitions `modemst1`, `modemst2`, `fsg`, `fsc` |

**The last four hold the IMEI and the radio calibration.** Never publish them or an image that contains them, and never write to those
partitions. LiberNT works on the copies in memory and throws the modem's changes away.

U-Boot has to describe the modem and the radio in its device tree: use `u-boot/sdm670-google-sargo-u-boot.dtsi` from this repository.

## Things that stop the phone

- Reading a section of the shared memory (86000000) that belongs to other processors, also through prefetching. Map it uncached.
- Reading the first registers of the system's SMMU (one of 15000000 + 0, 40, 44, 48, 54).
- Giving the radio a buffer before its SMMU stream is open.

## Order that the firmware needs

1. Shared memory item 134 (Google's board information) before the modem starts. Without it the radio task crashes after 0.3 s.
2. Services 14 (storage), 64 (registry) and 4096 (files) for the modem. The registry has to name `msm/modem/wlan_pd`.
3. Service 69: memory, board file, calibration, then the pipes and the mode.
4. Control endpoint, services, ready event, then the data interface: version, send bank, receive ring. Without the receive ring no beacon arrives.
5. To connect: start the channel, add the access point as a peer, wait until the data interface knows it, authenticate, associate, describe the
   peer, up, keys, authorize.
