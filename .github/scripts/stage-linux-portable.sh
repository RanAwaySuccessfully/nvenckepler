#!/usr/bin/env bash
# Assemble and archive the existing portable layout from the CMake install tree.
# This works for both archive-only and Debian-package workflows.
set -euo pipefail

if [[ $# -ne 2 ]]; then
    echo "Usage: $0 STAGING_ROOT PORTABLE_PLUGIN_DIRECTORY" >&2
    exit 2
fi

root=$(cd "$(dirname "$0")/../.." && pwd)
staging=$1
destination=$2
archive="${destination}-portable.tar.xz"
bin="$staging/lib/x86_64-linux-gnu/obs-plugins"
data="$staging/share/obs/obs-plugins/nvenckepler"

if [[ ! -f "$bin/nvenckepler.so" ]]; then
    echo "Missing staged plugin: $bin/nvenckepler.so" >&2
    exit 1
fi
if [[ ! -f "$bin/nvenckepler-test" || ! -x "$bin/nvenckepler-test" ]]; then
    echo "Missing or non-executable staged tester: $bin/nvenckepler-test" >&2
    exit 1
fi
if [[ ! -f "$data/locale/en-US.ini" ]]; then
    echo "Missing staged plugin resources: $data/locale/en-US.ini" >&2
    exit 1
fi
if [[ -e "$destination" || -L "$destination" ]]; then
    echo "Portable destination already exists: $destination" >&2
    exit 1
fi

if [[ -e "$archive" || -L "$archive" ]]; then
    echo "Portable archive already exists: $archive" >&2
    exit 1
fi

mkdir -p "$destination/bin/64bit"
cp -a "$bin/nvenckepler.so" "$bin/nvenckepler-test" "$destination/bin/64bit/"
cp -a "$data" "$destination/data"
cp "$root/LICENSE" "$destination/LICENSE"
# GitHub's ZIP artifact upload does not retain executable permissions.
tar -C "$(dirname "$destination")" -cJf "$archive" "$(basename "$destination")"
echo "PASS: portable Linux plugin and executable tester staged together with resources and archived"
