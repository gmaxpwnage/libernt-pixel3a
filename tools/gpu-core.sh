#!/bin/bash
# In RAM U-Boot after gpu-power.sh and gpu-hfi.sh: GPU step G2b - secure (zap) image, SQE firmware, ring buffer, first command.
P=$(cd "$(dirname "$0")/.." && pwd); F=$P/device-dump/gpu/firmware; . $P/tools/ub.sh; T=$(mktemp -d); trap 'rm -r $T' EXIT
w() { ub_run "mw.l $1 $2"; }
r() { local v; v=$(ub_words $1 ${2:-1}) || exit 1; echo $v; }
wait_() { local i v; for i in $(seq 20); do v=$(r $1) || exit 1; [ $((0x$v & 0x$2)) = $((0x$3)) ] && { echo "$4: ok ($v)"; return 0; }; done; echo "$4: NO ($v)"; return 1; }
put() { fastboot stage $1 >/dev/null 2>&1 || { echo "sending $1 failed"; exit 1; }; ub_run "cp.b \$fastboot_addr_r $2 $(printf %x $(stat -c %s $1))"; }
smc() { local o; o=$(ub_con "smc $1") || exit 1; echo "$o" | grep -o '0x.*'; }
regs() { read SQE WPTR RPTR STAT INT HW CPI <<< "$(python3 -I $P/tools/gpu-core.py names CP_SQE_CNTL CP_RB_WPTR CP_RB_RPTR RBBM_STATUS RBBM_INT_0_STATUS CP_HW_FAULT CP_INTERRUPT_STATUS)"; }
state() { echo "   read pointer $(r $RPTR) busy $(r $STAT) interrupts $(r $INT) CP fault $(r $HW) CP interrupts $(r $CPI) SMMU $(r 5048058) at $(r 5048060)"; }
regs
[ "$(r 507e070)" = babeface ] || { echo "run gpu-power.sh and gpu-hfi.sh first"; exit 1; }
# Lowest GPU clock through the GMU, then keep the GPU awake
w 5072ff0 0; w 5072ff4 30000001; w 5072ff8 ff; w 507e650 800000; wait_ 507e648 80000000 80000000 "GPU clock request"; w 507e644 80000000; w 507e650 80000000
echo "   result $(r 5072ffc)"
w 507e650 10000; wait_ 507e648 1000000 1000000 "GPU kept awake" || exit 1; w 507e644 1000000
# Secure image: signature block at b0300000, code at b0400000
ub_run "mw.b b0300000 0 2000"; ub_run "mw.b b0400000 0 1000"
put $F/a615_zap.mdt b0300000; put $F/a615_zap.b02 b0400000; ub_run "dcache flush"
echo "secure world knows image 13: $(smc '42000207 1 d')"
A=$(smc '42000201 82 d b0300000'); echo "signature block: $A"; [ "${A%% *}" = 0x0 ] && [ "$(echo $A | cut -d' ' -f2)" = 0x0 ] || { echo "refused"; exit 1; }
A=$(smc '42000202 3 d b0400000 1000'); echo "memory: $A"; [ "${A%% *}" = 0x0 ] && [ "$(echo $A | cut -d' ' -f2)" = 0x0 ] || { echo "refused"; exit 1; }
A=$(smc '42000205 1 d'); echo "verify and start: $A"; [ "${A%% *}" = 0x0 ] && [ "$(echo $A | cut -d' ' -f2)" = 0x0 ] || { echo "refused"; exit 1; }
# GPU memory: ring at +40000, firmware (without its first word) at +50000, result at +60000
read E1 E2 E3 <<< "$(python3 -I $P/tools/gpu-core.py ring $T/ring.bin)"; tail -c +5 $F/a630_sqe.fw > $T/sqe.bin
put $T/ring.bin b0040000; put $T/sqe.bin b0050000; w b0060000 0; ub_run "dcache flush"
C=5048; w ${C}038 44; w ${C}03c 0; w ${C}030 00800019; w ${C}010 38001; w ${C}020 b0200000; w ${C}024 0; w ${C}058 ffffffff
w 5041800 1; w 5041000 1f300; w ${C}618 0; w ${C}000 127; w 5040c00 0; w 5040800 80000000
for x in $(python3 -I $P/tools/gpu-core.py regs); do w ${x%:*} ${x#*:}; done
echo "before start:"; state
w $SQE 1; w $WPTR $E1; wait_ $RPTR ffff $E1 "firmware start packet read"; state
w $WPTR $E2; wait_ $RPTR ffff $E2 "left secure mode"; state
w $WPTR $E3; wait_ $RPTR ffff $E3 "write command read"; state
ub_run "dcache flush"; echo "memory written by the GPU: $(r b0060000)  (cafe0615 expected)"
