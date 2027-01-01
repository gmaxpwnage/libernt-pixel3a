#!/bin/bash
# In RAM U-Boot after gpu-power.sh and gpu-hfi.sh: the GPU's sleep and the ways to wake it, one after another. Nothing is stored.
# usage: gpu-sleep.sh STEP ...
#   sleep       shaders off, slumber, power sequencer asleep; the management processor (GMU) keeps running
#   halt        GMU into reset            domain      its power domain (CX) off and on, with the clocks and translations
#   graphics    the 3D part's power domain (GX) off, without asking the GMU
#   sequencer   power sequencer awake     firmware    firmware into the GMU once more
#   sequences   RSCC and PDC sequences once more
#   start       GMU out of reset with empty queues, rail, shaders, messages     rail    only rail and shaders (GMU was not reset)
#   stopbus     memory accesses of the GPU stopped, as before a reset     freebus     and allowed again
#   load        clock change and keep awake      state      registers
P=$(cd "$(dirname "$0")/.." && pwd); . $P/tools/ub.sh; T=$(mktemp -d); trap 'rm -r $T' EXIT; FAILED=0
w() { ub_run "mw.l $1 $2"; }
r() { local v; v=$(ub_words $1 ${2:-1}) || exit 1; echo $v; }
wait_() { local i v; for i in $(seq 8); do v=$(r $1) || exit 1; [ $((0x$v & 0x$2)) = $((0x$3)) ] && { echo "  $4: ok ($v)"; return 0; }; done
  echo "  $4: NO ($v)"; FAILED=$((FAILED+1)); return 1; }
ask() { w 507e650 $1; wait_ 507e648 $2 $2 "$3"; local s=$?; w 507e644 $2; [ "$4" ] || w 507e650 $2; return $s; }
state() {
  echo "  reset $(r 507e000) result $(r 507e070) RPMh state $(r 507e3b0) queues $(r 507e600) fence $(r 508ec40) $(r 508ec4c)"
  echo "  doorbells: raw $(r 507e658) enabled $(r 507e65c 4) pending $(r 507e66c 4) answers $(r 507e648)"
  echo "  sequencer: request $(r 508ec1c) answer $(r 508ec20) status $(r 508d010) busy $(r 508d404) votes $(r 508dd18) $(r 508dfb8) $(r 508e258) $(r 508e4f8)"
  echo "  domains: CX $(r 509106c) $(r 5091540) GX $(r 509100c) $(r 5091010) shaders $(r 507e340) busy $(r 508ec30) $(r 508ec34) host interrupts $(r 508ec14)"; }
banks() { local C=5049; w ${C}038 44; w ${C}03c 0; w ${C}030 00800019; w ${C}010 38001; w ${C}020 b0200000; w ${C}024 0; w ${C}058 ffffffff
  w 5041804 1; w 5041004 1f300; w ${C}618 0; w ${C}000 127; w 5040c04 1; w 5040804 80000005; }
rail() { w 5072fe0 0; w 5072fe4 5; w 5072fe8 3; ask 400000 40000000 "rail" || return 1
  w 506a204 778000; wait_ 507e340 38 28 "shaders"; }
step() { local x i v n e
  case $1 in
  state) state;;
  sleep) w 507e650 1000000; v=$(r 509100c); w 509100c $(printf %x $((0x$v | 0x800))); w 506a204 778001; wait_ 507e340 4 4 "shaders off"
    w 5072fe0 1; ask 400000 40000000 "slumber"; wait_ 507e3b0 ffffffff f "slumber state"; w 508ec40 0
    wait_ 508ec30 800000 0 "nothing busy"
    w 508ec1c 1; wait_ 508d010 10000 10000 "sequencer asleep"; w 508ec1c 0;;
  halt) w 507e000 1;;
  graphics) v=$(r 509100c); w 509100c $(printf %x $((0x$v & ~6 | 1))); wait_ 509100c 80000000 0 "graphics domain off";;
  domain) echo "  before: memory kept $(r 507e730), code $(r 506d000 4), bank $(r 5049000)"
    v=$(r 5091098); w 5091098 $(printf %x $((0x$v & ~1)))
    v=$(r 509106c); w 509106c $(printf %x $((0x$v & ~7 | 1))); echo "  off: control $(r 509106c) status $(r 5091540)"
    w 509106c $(printf %x $((0x$v & ~7))); wait_ 5091540 80000000 80000000 "domain on"
    w 5091098 $(printf %x $((0x$(r 5091098) | 0xff1)))
    echo "  after: memory kept $(r 507e730), code $(r 506d000 4), bank $(r 5049000), reset $(r 507e000), sequence $(r 508d600 4)"; banks;;
  sequencer) w 507e730 1; w 508ec1c 2; wait_ 508ec20 2 2 "sequencer awake"; wait_ 508d404 ffffffff 0 "sequence done"; w 508ec1c 0;;
  firmware) fastboot stage $P/device-dump/gpu/firmware/a630_gmu.bin >/dev/null 2>&1; ub_run "cp.l \$fastboot_addr_r 506d000 2000";;
  sequences) for x in 010:1000000 02c:1 038:0 034:0 040:0 03c:0 048:80000000 044:0 400:0 020:4520 024:4510 028:4514 \
      600:a7a506a0 604:a1e6a6e7 608:a2e081e1 60c:e9a982e2 610:0020e8a8; do w 508d${x%:*} ${x#*:}; done
    i=0; for v in febea1e1 a5a4a3a2 8382a6e0 bce3e284 002081fc; do w $(printf %x $((0xb480000+4*i))) $v; i=$((i+1)); done
    for x in 55cc:7 55d0:0 55c8:0 55d4:10108 55d8:30010 55dc:1 55e4:10108 55e8:30000 55ec:0 55f4:10108 55f8:30080 55fc:0 \
      575c:7 5760:0 5758:0 5764:10108 5768:30010 576c:2 5774:10108 5778:30000 577c:3 5784:10108 5788:30080 578c:3 4520:0 4500:80000001; do w b28${x%:*} ${x#*:}; done;;
  start) e=$(python3 -I $P/tools/gpu-hfi.py $T/hfi.bin) || exit 1
    fastboot stage $T/hfi.bin >/dev/null 2>&1; ub_run "cp.l \$fastboot_addr_r b0000000 80800"; ub_run "dcache flush"
    for x in 507e730:1 507e070:0 507e004:2 507e614:60010000 507e610:1 508ec44:800280a0 507e0b4:4052 507e608:06015100 507e400:60020003 \
      507d03c:1 507d000:1 507d004:1 507e300:09c40400 507e3a0:f11 507e404:0 507e000:0; do w ${x%:*} ${x#*:}; done
    wait_ 507e070 ffffffff babeface "GMU started" && rail || { state; return 1; }
    w 507e618 1; wait_ 507e600 1 1 "message queues"; n=0
    for x in $e; do n=$((n+1)); w b0010044 $x; ub_run "dcache flush"; w 507e650 1; wait_ 507e648 1 1 "message $n" || { state; return 1; }; w 507e644 1; done
    ub_run "dcache flush"; echo "  answers: $(r b0012000 20)";;
  stopbus) w 5000058 1; wait_ 500005c 1 1 "graphics side stopped"; w 500f114 1; wait_ 500f118 1 1 "clients stopped"
    w 500f114 2; wait_ 500f118 2 2 "bus stopped";;
  freebus) w 500f114 0; echo "  bus $(r 500f114) $(r 500f118)";;
  rail) rail || { state; return 1; };;
  load) for n in 4 1; do w 5072ff0 0; w 5072ff4 3000000$n; w 5072ff8 ff; ask 800000 80000000 "clock level $n" || { state; return 1; }
      echo "  result $(r 5072ffc)"; done; ask 10000 1000000 "kept awake" hold;;
  *) echo "no step $1"; exit 1;;
  esac; }
fastboot getvar version-bootloader 2>&1 | grep -q U-Boot || { echo "phone is not in U-Boot"; exit 1; }
for s; do echo "$s:"; step $s; done
echo "$FAILED waits failed"; [ $FAILED = 0 ]
