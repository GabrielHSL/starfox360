#!/usr/bin/env bash
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
iso="${FOXHOLLOW_ISO:-${root}/../Star Fox Adventures (USA) (v1.00).iso}"
out="${root}/build-xsdk/dvd_host_test"

if [ ! -f "${iso}" ]; then
  echo "iso not found: ${iso}" >&2
  exit 1
fi

mkdir -p "${root}/build-xsdk"
cc -std=gnu11 -O1 -DTARGET_PC -DAURORA -DFH_DVD_HOST_TEST \
  -I"${root}/port/include" -I"${root}/extern/aurora/include" \
  "${root}/tools/dvd_host_test.c" "${root}/port/src/xsdk/dvd_iso.c" \
  -o "${out}"

FOXHOLLOW_ISO="${iso}" "${out}"
