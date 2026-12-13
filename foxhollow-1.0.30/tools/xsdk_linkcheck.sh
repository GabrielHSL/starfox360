#!/usr/bin/env bash
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
build="${FH_BUILD_DIR:-${root}/build-xsdk-xen}"
sdk="${XSDK_DIR:-${HOME}/tools/x360-sdk-xen}"
gcc="${HOME}/xsdk-gcc/bin/powerpc-xsdk-elf-gcc"
out="${build}/linkcheck"

if [ ! -f "${build}/libgame.a" ]; then
  echo "build first: cmake --build ${build} --target game" >&2
  exit 1
fi

"${gcc}" -mcpu=cell -fno-pic -std=gnu11 \
  -I"${sdk}/include" -I"${root}/port/include" -I"${root}/extern/aurora/include" \
  -I"${root}/game/include" -I"${root}/game" -I"${root}/port/src" \
  -DFOXHOLLOW_VERSION=\"1.0.19\" -DTARGET_PC -DAURORA \
  -c "${root}/src/xsdk_main.c" -o "${build}/linkcheck_main.o"

"${gcc}" -mcpu=cell -fno-pic -static -nostdlib -T "${sdk}/src/xsdk.ld" \
  "${build}/linkcheck_main.o" \
  -Wl,--start-group \
  -Wl,--whole-archive "${build}/libgame.a" -Wl,--no-whole-archive \
  "${build}/libfoxhollow_port.a" "${build}/extern/musyx/libmusyxRD.a" "${sdk}/build/libxsdk.a" \
  -lstdc++ -lc -lm -lgcc \
  -Wl,--end-group \
  -o "${out}" 2> "${build}/linkcheck.log" || true

if grep -q 'undefined reference' "${build}/linkcheck.log"; then
  echo "unresolved:"
  grep -oE "undefined reference to \`[^']+'" "${build}/linkcheck.log" | sed "s/undefined reference to \`//; s/'//" | sort -u
  exit 1
fi

echo "link ok: ${out}"
