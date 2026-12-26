#!/bin/bash
# With the phone in RAM U-Boot: power the Synaptics touch chip and read its RMI4 function table over I2C.
# Lines per the phone's device tree: reset gpio99, irq gpio125, bus switch gpio135 low, 1.8 V via ts_1p8_supply.
c() { # run one U-Boot command (64 characters at most) and print what it wrote
  timeout 60 fastboot oem console >/dev/null 2>&1; echo "=> $1"
  timeout 60 fastboot oem "run:$1" 2>&1 | grep FAILED
  timeout 60 fastboot oem console 2>&1 | tr -d '\r' | sed -n 's/^(bootloader) //p' | grep -v '^$'
}
c "i2c bus"
c "regulator dev ts_1p8_supply"; c "regulator enable"; c "regulator info"
c "gpio status -a" | grep -iE 'Bank|gpio12:|99|125|135' | head -40
c "gpio clear 135"; c "gpio set 99"; sleep 1
# pin registers (config, in/out): I2C data/clock gpio6 gpio7, reset gpio99, irq gpio125, switch gpio135
for a in 3906000 3907000 3963000 397d000 3587000; do c "md.l $a 2"; done
c "i2c dev 0"; c "i2c probe"; c "i2c probe 20"
c "i2c mw 20 ff 0"; c "i2c md 20 a0 60"; c "i2c md 20 0 80"
