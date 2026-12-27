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
for name in cuda lifecycle; do
  "${CC:-cc}" "${flags[@]}" -Wl,--gc-sections "$root/tests/stability/$name.c" -o "$work/$name"
  timeout 15s "$work/$name"
done
