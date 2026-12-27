#!/usr/bin/env bash
# Exercise HEVC-enabled/disabled builds without OBS installed or a GPU.
set -euo pipefail
if [[ $# != 4 ]]; then
  echo "Usage: $0 OBS_SOURCE NV_CODEC_HEADERS_INCLUDE SIMDE_ROOT UTHASH_INCLUDE" >&2
  exit 2
fi
root=$(cd "$(dirname "$0")/../.." && pwd)
obs=$(realpath "$1"); nvinc=$(realpath "$2"); simde=$(realpath "$3"); uthash=$(realpath "$4")
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
printf '#pragma once\n#define OBS_RELEASE_CANDIDATE 0\n#define OBS_BETA 0\n' >"$work/obsconfig.h"
flags=(-std=gnu17 -O2 -ffunction-sections -fdata-sections -I"$obs/libobs" -I"$work" -I"$simde" -I"$nvinc" -I"$uthash" -I"$root/src" -I"$root/shared/opts-parser" -I"$root/deps/glad/include")

# Simulate an OBS dependency that defines ENABLE_HEVC even when our option is OFF.
for enable in 0 1; do
  defs=(-DNVENCKEPLER_ENABLE_HEVC="$enable" -DENABLE_HEVC)
  for src in nvenc nvenc-compat nvenc-properties nvenc-registration obs-nvenc; do
    "${CC:-cc}" "${flags[@]}" "${defs[@]}" -c "$root/src/$src.c" -o "$work/$src.o"
  done
  for symbol in hevc_nvenc_info hevc_nvenc_soft_info compat_hevc_nvenc_info compat_hevc_nvenc_soft_info hevc_nvenc_defaults hevc_nvenc_properties; do
    if nm --defined-only "$work"/{nvenc,nvenc-compat,nvenc-properties}.o | awk '{print $NF}' | grep -Fx "$symbol" > /dev/null; then
      [[ $enable == 1 ]] || { echo "Unexpected HEVC symbol: $symbol" >&2; exit 1; }
    else
      [[ $enable == 0 ]] || { echo "Missing HEVC symbol: $symbol" >&2; exit 1; }
    fi
  done
  printf 'PASS: HEVC=%s compiles actual sources with expected encoder symbols\n' "$enable"

  for aliases in 0 1; do
    alias_defs=()
    if [[ $aliases == 1 ]]; then alias_defs=(-DREGISTER_FFMPEG_IDS); fi
    "${CC:-cc}" "${flags[@]}" "${defs[@]}" "${alias_defs[@]}" \
      -Wl,--gc-sections "$root/src/nvenc-registration.c" "$root/src/obs-nvenc.c" \
      "$root/tests/nvenc-detection/registration.c" -o "$work/registration"
    "$work/registration"
  done
  "${CC:-cc}" "${flags[@]}" "${defs[@]}" -Wl,--gc-sections \
    "$root/tests/nvenc-detection/reroute.c" -o "$work/reroute"
  "$work/reroute"

  # Exercise the actual module probe and OBS config/process helpers with a fake tester.
  "${CC:-cc}" "${flags[@]}" "${defs[@]}" -Wl,--gc-sections \
    "$root/src/nvenc-helpers.c" "$root/tests/nvenc-detection/probe.c" \
    "$obs"/libobs/util/{pipe,pipe-posix,config-file,dstr,lexer,bmem,base}.c \
    -pthread -ldl -o "$work/probe"
  for h264 in 0 1; do
    for hevc in 0 1; do
      cat >"$work/nvenckepler-test" <<CHILD
#!/bin/sh
cat <<'INI'
[general]
nvenc_supported=true
nvenc_devices=1
nvenc_ver=11.1
cuda_ver=11.4
driver_ver=471.41
[h264]
codec_supported=$h264
bframes=2
[hevc]
codec_supported=$hevc
INI
exit 0
CHILD
      chmod +x "$work/nvenckepler-test"
      expected=0
      if [[ $h264 == 1 || ( $enable == 1 && $hevc == 1 ) ]]; then expected=1; fi
      timeout 10s "$work/probe" "$work/nvenckepler.so" "$expected" "$h264" "$hevc"
      printf 'PASS: module probe HEVC=%s H264=%s HEVC hardware=%s\n' "$enable" "$h264" "$hevc"
      if [[ $expected == 1 ]]; then
        timeout 10s "$work/probe" "$work/nvenckepler.so" "$expected" "$h264" "$hevc" "$work/missing/module.so"
        printf 'PASS: failed repeat probe clears previous codec capabilities\n'
      fi
    done
  done
done

"${CC:-cc}" "${flags[@]}" -Wl,--gc-sections "$root/tests/nvenc-detection/session-codec.c" -o "$work/session-codec"
timeout 10s "$work/session-codec"
