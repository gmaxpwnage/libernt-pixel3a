#!/bin/bash
# In RAM U-Boot after gpu-power.sh: GPU step G2a - map memory for the GMU, start it, turn on GX and exchange messages.
P=$(cd "$(dirname "$0")/.." && pwd); . $P/tools/ub.sh; T=$(mktemp -d); trap 'rm -r $T' EXIT
w() { ub_run "mw.l $1 $2"; }
r() { local v; v=$(ub_words $1 ${2:-1}) || exit 1; echo $v; }
wait_() { local i v; for i in $(seq 20); do v=$(r $1) || exit 1; [ $((0x$v & 0x$2)) = $((0x$3)) ] && { echo "$4: ok ($v)"; return 0; }; done; echo "$4: NO ($v)"; return 1; }
[ "$(r 507e000)" = 00000001 ] || { echo "GMU must be powered and held in reset: restart U-Boot, run gpu-power.sh"; exit 1; }
ENDS=$(python3 -I $P/tools/gpu-hfi.py $T/hfi.bin) || exit 1
fastboot stage $T/hfi.bin >/dev/null 2>&1; ub_run "cp.l \$fastboot_addr_r b0000000 80800"; ub_run "dcache flush"
fastboot stage $P/device-dump/gpu/firmware/a630_gmu.bin >/dev/null 2>&1; ub_run "cp.l \$fastboot_addr_r 506d000 2000"
echo "table in memory: $(r b0010000 4)"
# SMMU context bank 1 for stream 5 (GMU)
C=5049; w ${C}038 44; w ${C}03c 0; w ${C}030 00800019; w ${C}010 38001; w ${C}020 b0200000; w ${C}024 0; w ${C}058 ffffffff
w 5041804 1; w 5041004 1f300; w ${C}618 0; w ${C}000 127; w 5040c04 1; w 5040804 80000005
echo "SMMU: match $(r 5040804) route $(r 5040c04) bank control $(r ${C}000)"
# RSCC and PDC sequences
R=508d; for x in 010:1000000 02c:1 038:0 034:0 040:0 03c:0 048:80000000 044:0 400:0 020:4520 024:4510 028:4514 \
  600:a7a506a0 604:a1e6a6e7 608:a2e081e1 60c:e9a982e2 610:0020e8a8; do w $R${x%:*} ${x#*:}; done
i=0; for v in febea1e1 a5a4a3a2 8382a6e0 bce3e284 002081fc; do w $(printf %x $((0xb480000+4*i))) $v; i=$((i+1)); done
D=b28; for x in 55cc:7 55d0:0 55c8:0 55d4:10108 55d8:30010 55dc:1 55e4:10108 55e8:30000 55ec:0 55f4:10108 55f8:30080 55fc:0 \
  575c:7 5760:0 5758:0 5764:10108 5768:30010 576c:2 5774:10108 5778:30000 577c:3 5784:10108 5788:30080 578c:3 4520:0 4500:80000001; do w $D${x%:*} ${x#*:}; done
echo "power sequencer: $(r b284500)"
# Start the firmware
for x in 507e730:1 507e070:0 507e004:2 507e614:60010000 507e610:1 508ec44:800280a0 507e0b4:4052 507e608:06015100 507e400:60020003 \
  507d03c:1 507d000:1 507d004:1 507e300:09c40400 507e3a0:f11 507e404:0 507e000:0; do w ${x%:*} ${x#*:}; done
wait_ 507e070 ffffffff babeface "GMU started" || exit 1
# GX rail through the GMU, then the shader power block
w 5072fe0 0; w 5072fe4 5; w 5072fe8 3; w 507e650 400000
wait_ 507e648 40000000 40000000 "GX rail request answered"; w 507e644 40000000; w 507e650 40000000
w 506a204 778000; wait_ 507e340 38 28 "shader power"
echo "GX domain: $(r 509100c) $(r 5091010), RPMh state $(r 507e3b0)"
w 507e618 1; wait_ 507e600 1 1 "message queues accepted"
n=0; for e in $ENDS; do n=$((n+1)); w b0010044 $e; ub_run "dcache flush"; w 507e650 1
  wait_ 507e648 1 1 "message $n answered"; w 507e644 1; ub_run "dcache flush"
  echo "   command queue read/write $(r b0010040 2), response queue read/write $(r b0010070 2)"; done
echo "responses: $(r b0012000 20)"
echo "SMMU fault: $(r ${C}058) at $(r ${C}060)"
