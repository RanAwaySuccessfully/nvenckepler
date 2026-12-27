#!/usr/bin/env bash
# Exercise the actual CMake finder without OBS, GPUs or network access.
set -euo pipefail

if [[ $# -ne 2 ]]; then
  echo "Usage: $0 SDK_11_0_INCLUDE SDK_11_1_INCLUDE" >&2
  exit 2
fi

root=$(cd "$(dirname "$0")/../.." && pwd)
sdk110=$(realpath "$1")
sdk111=$(realpath "$2")
cmake_bin=${CMAKE:-cmake}
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT

cat >"$work/CMakeLists.txt" <<'CMAKE'
cmake_minimum_required(VERSION 3.28...3.30)
project(nvenc_selection LANGUAGES C)
list(PREPEND CMAKE_MODULE_PATH "${NVCODEC_FINDER_DIR}")
# Emulate a pre-existing dependency exporting a different header version.
add_library(other_deps INTERFACE IMPORTED)
set_target_properties(other_deps PROPERTIES INTERFACE_INCLUDE_DIRECTORIES "${OTHER_HEADERS}")
find_package(FFnvcodec 11 REQUIRED)

add_executable(check_api check_api.c)
target_link_libraries(check_api PRIVATE other_deps FFnvcodec::FFnvcodec)
target_include_directories(check_api BEFORE PRIVATE "${FFnvcodec_INCLUDE_DIR}")
string(REPLACE "." ";" api "${NVENCKEPLER_NVENC_API}")
list(GET api 0 major)
list(GET api 1 minor)
target_compile_definitions(check_api PRIVATE EXPECTED_MAJOR=${major} EXPECTED_MINOR=${minor})
CMAKE

cat >"$work/check_api.c" <<'SOURCE'
#include <ffnvcodec/nvEncodeAPI.h>
#if NVENCAPI_MAJOR_VERSION != EXPECTED_MAJOR || NVENCAPI_MINOR_VERSION != EXPECTED_MINOR
#error Wrong NVENC SDK headers selected
#endif
int main(void) { return 0; }
SOURCE

configure() {
  "$cmake_bin" -S "$work" -B "$work/build" -DNVCODEC_FINDER_DIR="$root/cmake/finders" "$@"
}

check() {
  local api=$1 headers=$2 other=$3
  configure -DNVENCKEPLER_NVENC_API="$api" \
    -DNVENCKEPLER_NV_CODEC_HEADERS_INCLUDE_DIR="$headers" \
    -DFFnvcodec_INCLUDE_DIR="$other" -DOTHER_HEADERS="$other"
  "$cmake_bin" --build "$work/build"
  printf 'PASS: SDK %s selected despite conflicting dependency and stale cache\n' "$api"
}

check 11.0 "$sdk110" "$sdk111"
check 11.1 "$sdk111" "$sdk110"
check 11.0 "$sdk110" "$sdk111"

reject() {
  local label=$1 expected_error=$2
  shift 2
  if configure "$@" >"$work/rejected.log" 2>&1; then
    printf 'FAIL: %s\n' "$label" >&2
    exit 1
  fi
  # A failure from a different cause must not count as a successful rejection.
  tr -s '[:space:]' ' ' <"$work/rejected.log" | grep -F "$expected_error" >/dev/null || {
    cat "$work/rejected.log" >&2
    exit 1
  }
  printf 'PASS: %s\n' "$label"
}

reject "mismatched headers rejected" "contains API 11.1" \
  -DNVENCKEPLER_NVENC_API=11.0 -DNVENCKEPLER_NV_CODEC_HEADERS_INCLUDE_DIR="$sdk111"
reject "missing headers rejected" "Missing ffnvcodec/nvEncodeAPI.h" \
  -DNVENCKEPLER_NV_CODEC_HEADERS_INCLUDE_DIR="$work/nonexistent"
reject "unsupported API rejected" "NVENCKEPLER_NVENC_API must be 11.0 or 11.1" \
  -DNVENCKEPLER_NVENC_API=12.0
