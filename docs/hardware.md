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
| USB | DWC3 a600000, SPI 133, high speed only | `drivers/usb/qcomdwc3` |
| Touch | Synaptics RMI4 on GENI I2C a84000, address 20, interrupt GPIO 125, reset GPIO 99 | `drivers/hid/qcomtouch`, polls |
| eMMC | SDHCI-MSM v5 7c4000, SPI 641 | none; the SD core lacks Qualcomm's part |
| Pins | TLMM 3400000 | none |
| Clocks and regulators | GCC, RPMh | none; LiberNT keeps what U-Boot left on |
| Modem | 4080000, status 4180000, SPI 266, 449, 451; memory 8b000000 to 94800000; shared memory 86000000 | `drivers/bus/qcmodem` |
| Wi-Fi | WCN3990 at 18800000, SPI 414 to 425, firmware memory 94d00000, stream 40 of the system SMMU | `drivers/network/dd/qcomwlan` |
| SMMU of the system | 15000000 | none; the mappings of U-Boot stay in place, the Wi-Fi and cellular drivers open their own streams |
| Packet engine | IPA 3.5.1 at 1e40000, GSI 1e04000, SPI 311 and 432, streams 720 to 722 of the system SMMU | `drivers/bus/qcmodem`, `drivers/network/dd/qcomcell` |
| Audio processor | PAS 1, memory 95800000, SPI 170 and 172 | `drivers/bus/qcmodem`, for calls only |
| Call sound | CS35L36 amplifiers (40 earpiece, 41 loudspeaker) and RT5514 microphone converter (57) on GENI I2C a88000 | `drivers/bus/qcmodem`; the loudspeaker stays off |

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
