#!/usr/bin/env bash
# Compiles tests against actual plugin sources, OBS headers and NVENC headers.
# No GPU, CUDA driver or installed OBS required.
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
for name in cuda lifecycle encoder; do
  "${CC:-cc}" "${flags[@]}" -Wl,--gc-sections "$root/tests/stability/$name.c" -o "$work/$name"
  timeout 15s "$work/$name"
done
sed -n '/^bool d3d11_encode(/,$p' "$root/src/nvenc-d3d11.c" >"$work/d3d11-callback.inc"
"${CC:-cc}" "${flags[@]}" "$root/tests/stability/d3d11.c" -o "$work/d3d11"
timeout 15s "$work/d3d11"
# Export only the fake OBS symbols, not the entire test program.
for variant in modern legacy absent; do
  modern=0; legacy=0
  case "$variant" in modern) modern=1; legacy=1;; legacy) legacy=1;; esac
  "${CC:-cc}" "${flags[@]}" -DTEST_MODERN="$modern" -DTEST_LEGACY="$legacy" \
    -Wl,--gc-sections,--export-dynamic-symbol=obs_encoder_video_tex_active,--export-dynamic-symbol=obs_nv12_tex_active,--export-dynamic-symbol=obs_p010_tex_active \
    "$root/tests/stability/texture-api.c" "$root/src/nvenc-texture.c" -pthread -ldl -o "$work/texture-api"
  timeout 15s "$work/texture-api"
  # Verify the executable does not require any optional OBS symbol at load time.
  if nm -u "$work/texture-api" | grep -E 'obs_(encoder_video|nv12|p010)_tex_active'; then
    echo "Unexpected hard import of optional texture API" >&2
    exit 1
  fi
done
