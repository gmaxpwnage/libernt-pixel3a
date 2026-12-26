#!/bin/bash
# With the phone in rooted Android on USB: copy the GPU firmware and basic GPU facts to device-dump/gpu (read only on the phone).
# Vendor files: keep them private, never add them to the repository or an image that is shared. WAIT=seconds
P=$(cd "$(dirname "$0")/.." && pwd)/device-dump/gpu; mkdir -p $P/firmware
timeout ${WAIT:-60} adb wait-for-device || { echo "phone not seen in Android"; exit 1; }
timeout 15 adb root >/dev/null 2>&1; sleep 2; timeout 20 adb wait-for-device
timeout 30 adb exec-out 'cd /vendor/firmware && tar cf - a630_sqe.fw a630_gmu.bin a615_zap.*' > $P/fw.tar && tar xf $P/fw.tar -C $P/firmware && rm $P/fw.tar
timeout 20 adb shell 'cd /sys/class/kgsl/kgsl-3d0 && for f in gpu_model gpu_available_frequencies gpuclk num_pwrlevels default_pwrlevel min_pwrlevel max_pwrlevel; do echo "$f: $(cat $f 2>/dev/null)"; done' > $P/kgsl.txt
ls -l $P/firmware; cat $P/kgsl.txt; (cd $P/firmware && sha256sum * > ../sha256.txt)
[ -s $P/firmware/a630_sqe.fw ] && [ -s $P/firmware/a630_gmu.bin ] && [ -s $P/firmware/a615_zap.mdt ] && echo "firmware complete"
