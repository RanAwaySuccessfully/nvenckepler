#!/usr/bin/env bash
# Run without OBS installed or a GPU. Requires source/header directories below.
set -euo pipefail

if [[ $# -ne 4 ]]; then
  echo "Usage: $0 OBS_SOURCE NV_CODEC_HEADERS_INCLUDE SIMDE_ROOT UTHASH_INCLUDE" >&2
  exit 2
fi
root=$(cd "$(dirname "$0")/../.." && pwd)
obs=$(realpath "$1")
nvinc=$(realpath "$2")
simde=$(realpath "$3")
uthash=$(realpath "$4")
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT

cat >"$work/obsconfig.h" <<'CONFIG'
#pragma once
#define OBS_RELEASE_CANDIDATE 0
#define OBS_BETA 0
CONFIG

cc_opts=(-std=gnu17 -ffunction-sections -fdata-sections -I"$obs/libobs" -I"$work" -I"$simde" -I"$nvinc" -I"$uthash" -I"$root/src")
objects=()
for source in "$root/src/nvenc-helpers.c" "$root/tests/nvenc-detection/probe.c" \
              "$obs"/libobs/util/{pipe,pipe-posix,config-file,dstr,lexer,bmem,base}.c; do
  object="$work/$(basename "$source" .c).o"
  "${CC:-cc}" "${cc_opts[@]}" -c "$source" -o "$object"
  objects+=("$object")
done
"${CC:-cc}" -Wl,--gc-sections -o "$work/probe" "${objects[@]}" -pthread -ldl

dir="$work/plugin directory with spaces"
mkdir -p "$dir"
module="$dir/nvenckepler.so"
tester="$dir/nvenckepler-test"

check() {
  local expected=$1 label=$2
  timeout 10s "$work/probe" "$module" "$expected"
  printf 'PASS: %s\n' "$label"
}

check 0 "missing tester"

printf '#!/bin/sh\nexit 0\n' >"$tester"
chmod 644 "$tester"
check 0 "tester exists but cannot be executed"

chmod +x "$tester"
check 0 "empty stdout"

cat >"$tester" <<'CHILD'
#!/bin/sh
printf '[general]\nnvenc_supported=false\nreason=nvenc_lib\n'
exit 1
CHILD
check 0 "unsupported hardware or driver"

cat >"$tester" <<'CHILD'
#!/bin/sh
printf '[general]\nnvenc_supported=true\n'
CHILD
check 0 "incomplete success response"

cat >"$tester" <<'CHILD'
#!/bin/sh
cat <<'INI'
[general]
nvenc_supported=true
nvenc_devices=1
nvenc_ver=11.1
cuda_ver=11.4
driver_ver=471.41

[h264]
codec_supported=1
bframes=2

[hevc]
codec_supported=0
INI
exit 1
CHILD
check 0 "positive stdout with nonzero exit code"

sed -i 's/^exit 1$/kill -TERM $$/' "$tester"
check 0 "positive stdout followed by signal termination"

sed -i 's/^kill -TERM \$\$$/exit 0/' "$tester"
check 1 "valid response in a plugin path containing spaces"

sed -i 's/^codec_supported=1$/codec_supported=0/' "$tester"
check 0 "no supported H264 or HEVC codec"

timeout 10s "$work/probe" "-" 0
printf 'PASS: unavailable module path\n'
timeout 10s "$work/probe" "nvenckepler.so" 0
printf 'PASS: module path without directory\n'

"${CXX:-c++}" -std=c++17 -pthread -I"$nvinc" "$root/tests/nvenc-detection/tester.cpp" -ldl -o "$work/tester-regression"
timeout 10s "$work/tester-regression"

"${CC:-cc}" "${cc_opts[@]}" -O2 -I"$root/shared/opts-parser" -I"$root/deps/glad/include" \
  -Wl,--gc-sections "$root/tests/nvenc-detection/runtime-options.c" -o "$work/runtime-options"
timeout 10s "$work/runtime-options"
