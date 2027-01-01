#!/bin/bash
# The phone's own firmware as SWAP entries, for test images that run from memory: fwimport.exe cannot import there, because a restart loses the files.
# usage: SWAP="$(tools/private-firmware.sh) $SWAP" tools/auto-image.sh ...
# Private: never share an image made with this. It holds files that belong to others, and the IMEI and calibration of the phone.
set -e
D=$(cd "$(dirname "$0")/.." && pwd)/device-dump; T=Windows/system32/drivers
put() { local folder=$1 f; shift; for f in "$@"; do [ -f "$f" ] || continue; [ -s "$f" ] || [[ $folder = qcom/sensors* ]] || continue; printf '%s/%s/%s=%s\n' "$T" "$folder" "${f##*/}" "$f"; done; }
put qcom "$D"/gpu/firmware/{a630_sqe.fw,a630_gmu.bin,a615_zap.mdt} "$D"/gpu/firmware/a615_zap.b*
put qcom/video "$D"/venus/venus.{mdt,b0*}
put qcom/modem "$D"/modem-fw/{mba.mbn,version.cfg,wlanmdsp.mbn,bdwlan.bin} "$D"/modem-fw/{modem*,ipa_fws.*,adsp.*}
put qcom/fingerprint "$D"/fingerprint/fpctzappfingerprint.{mdt,b0*}
put qcom/sensors "$D"/sensors/*
put qcom/sensors/registry "$D"/sensors/registry/*
put qca "$D"/bt/{crbtfw21.tlv,crnv21.bin}
