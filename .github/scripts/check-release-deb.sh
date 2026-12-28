#!/usr/bin/env bash
# Inspect the real Debian archive before a draft can be created.
set -euo pipefail
if [[ $# -ne 1 ]]; then
    echo "Usage: $0 PACKAGE.deb" >&2
    exit 2
fi
root=$(cd "$(dirname "$0")/../.." && pwd)
archive=$1
version=$(python3 -c 'import json,sys; print(json.load(open(sys.argv[1]))["version"])' "$root/buildspec.json")
name=$(python3 -c 'import json,sys; print(json.load(open(sys.argv[1]))["name"])' "$root/buildspec.json")
fail() { echo "Invalid Debian package: $*" >&2; exit 1; }
[[ $(dpkg-deb -f "$archive" Package) == "$name" ]] || fail "unexpected package name"
[[ $(dpkg-deb -f "$archive" Version) == "$version" ]] || fail "unexpected version"
[[ $(dpkg-deb -f "$archive" Architecture) == amd64 ]] || fail "expected amd64"
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
dpkg-deb -x "$archive" "$work"
bin="$work/usr/lib/x86_64-linux-gnu/obs-plugins"
test -s "$bin/$name.so" || fail "missing or empty plugin"
test -s "$bin/$name-test" || fail "missing or empty tester"
test -x "$bin/$name-test" || fail "tester is not executable"
diff -r "$root/data" "$work/usr/share/obs/obs-plugins/$name"
cmp "$root/LICENSE" "$work/usr/share/doc/$name/LICENSE"
echo "PASS: Debian x64 package version, plugin, executable tester, resources and license"
