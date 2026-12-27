#!/usr/bin/env bash
# Exercise the real Debian archive gate on Linux without a GPU or OBS.
set -euo pipefail
root=$(cd "$(dirname "$0")/../.." && pwd)
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
stage="$work/stage"
bin="$stage/usr/lib/x86_64-linux-gnu/obs-plugins"
data="$stage/usr/share/obs/obs-plugins/nvenckepler"
doc="$stage/usr/share/doc/nvenckepler"
mkdir -p "$stage/DEBIAN" "$bin" "$doc" "$data"
printf 'fixture plugin\n' > "$bin/nvenckepler.so"
printf '#!/bin/sh\nexit 0\n' > "$bin/nvenckepler-test"
chmod +x "$bin/nvenckepler-test"
cp -a "$root/data/." "$data/"
cp "$root/LICENSE" "$doc/LICENSE"
version=$(python3 -c 'import json,sys; print(json.load(open(sys.argv[1]))["version"])' "$root/buildspec.json")
control() {
    printf 'Package: nvenckepler\nVersion: %s\nArchitecture: %s\nMaintainer: Test <test@example.invalid>\nDescription: test fixture\n' "$1" "$2" > "$stage/DEBIAN/control"
}
build() {
    dpkg-deb --build --root-owner-group "$stage" "$work/fixture.deb" >/dev/null
}
reject() {
    if bash "$root/.github/scripts/check-release-deb.sh" "$work/fixture.deb" >"$work/error" 2>&1; then
        echo "FAIL: expected rejection: $1" >&2
        exit 1
    fi
    grep -F "$1" "$work/error" >/dev/null
    echo "PASS: Debian gate rejects $1"
}
control "$version" amd64
build
bash "$root/.github/scripts/check-release-deb.sh" "$work/fixture.deb"
control 0.0.1 amd64
build
reject "unexpected version"
control "$version" i386
build
reject "expected amd64"
control "$version" amd64
chmod -x "$bin/nvenckepler-test"
build
reject "tester is not executable"
