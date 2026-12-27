#!/usr/bin/env bash
# Exercise the production portable packaging script without a GPU or OBS.
set -euo pipefail

root=$(cd "$(dirname "$0")/../.." && pwd)
stage_script="$root/.github/scripts/stage-linux-portable.sh"
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT

stage="$work/staging with spaces"
bin="$stage/lib/x86_64-linux-gnu/obs-plugins"
data="$stage/share/obs/obs-plugins/nvenckepler"
mkdir -p "$bin" "$data"
printf 'plugin fixture\n' > "$bin/nvenckepler.so"
printf '#!/usr/bin/env sh\nexit 0\n' > "$bin/nvenckepler-test"
chmod +x "$bin/nvenckepler-test"
cp -a "$root/data/locale" "$data/locale"

check_package() {
    local destination=$1
    bash "$stage_script" "$stage" "$destination"
    cmp "$bin/nvenckepler.so" "$destination/bin/64bit/nvenckepler.so"
    cmp "$bin/nvenckepler-test" "$destination/bin/64bit/nvenckepler-test"
    test -x "$destination/bin/64bit/nvenckepler-test"
    diff -r "$data" "$destination/data"
    cmp "$root/LICENSE" "$destination/LICENSE"
    local restored
    restored=$(mktemp -d "$work/restored.XXXXXX")
    tar -xJf "${destination}-portable.tar.xz" -C "$restored"
    local package="$restored/$(basename "$destination")"
    cmp "$bin/nvenckepler.so" "$package/bin/64bit/nvenckepler.so"
    cmp "$bin/nvenckepler-test" "$package/bin/64bit/nvenckepler-test"
    test -x "$package/bin/64bit/nvenckepler-test"
    diff -r "$data" "$package/data"
    cmp "$root/LICENSE" "$package/LICENSE"
    echo "PASS: archive round-trip preserves binaries, tester permissions and locales"
    # The staging tree must remain available for package/archive creation.
    test -f "$bin/nvenckepler.so"
    test -x "$bin/nvenckepler-test"
    test -f "$data/locale/en-US.ini"
}

check_package "$work/archive-only/nvenckepler"
echo "PASS: portable stage does not require a .deb"

# Presence of a Debian archive must not affect portable staging.
touch "$work/nvenckepler-0.4.0-x86_64.deb"
check_package "$work/debian-mode/nvenckepler"
echo "PASS: same portable files and resources with Debian archive present"

reject() {
    local destination=$1 expected=$2
    if bash "$stage_script" "$stage" "$destination" >"$work/rejected.log" 2>&1; then
        echo "FAIL: expected rejection: $expected" >&2
        exit 1
    fi
    grep -F "$expected" "$work/rejected.log" >/dev/null
    echo "PASS: $expected"
}

reject "$work/archive-only/nvenckepler" "Portable destination already exists"
touch "$work/existing-portable.tar.xz"
reject "$work/existing" "Portable archive already exists"
test ! -e "$work/existing"
mv "$bin/nvenckepler.so" "$bin/plugin.bak"
reject "$work/missing-plugin" "Missing staged plugin"
test ! -e "$work/missing-plugin"
mv "$bin/plugin.bak" "$bin/nvenckepler.so"

mv "$bin/nvenckepler-test" "$bin/tester.bak"
reject "$work/missing-tester" "Missing or non-executable staged tester"
test ! -e "$work/missing-tester"
mv "$bin/tester.bak" "$bin/nvenckepler-test"

chmod -x "$bin/nvenckepler-test"
host=$(uname -s)
if [[ -x "$bin/nvenckepler-test" && ( "$host" == MINGW* || "$host" == MSYS* || "$host" == CYGWIN* ) ]]; then
    # Windows-backed filesystems may not implement POSIX execute bits.
    echo "SKIP: non-executable tester rejection (Windows filesystem retains execute access)"
else
    reject "$work/nonexecutable-tester" "Missing or non-executable staged tester"
    test ! -e "$work/nonexecutable-tester"
fi
chmod +x "$bin/nvenckepler-test"

mv "$data/locale/en-US.ini" "$data/locale/en-US.bak"
reject "$work/missing-locale" "Missing staged plugin resources"
test ! -e "$work/missing-locale"
echo "PASS: all Linux portable packaging checks passed"
