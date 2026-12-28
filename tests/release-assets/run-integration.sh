#!/usr/bin/env bash
# Offline end-to-end collector test using CPack archives and fixture binaries.
set -euo pipefail
repo=$(cd "$(dirname "$0")/../.." && pwd)
cd "$repo"
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
version=$(python3 -c 'import json; print(json.load(open("buildspec.json"))["version"])')
sha=0123456789abcdef0123456789abcdef01234567
short=${sha:0:9}
prefix="nvenckepler-$version"
windows="$work/artifacts/$prefix-windows-x64-$short"
ubuntu="$work/artifacts/$prefix-ubuntu-24.04-x86_64-$short"
portable="$work/artifacts/$prefix-ubuntu-24.04-x86_64-portable-$short"
sources="$work/artifacts/$prefix-ubuntu-24.04-sources-$short"
mkdir -p "$work/src" "$work/build" "$ubuntu" "$portable" "$sources" "$work/stage/nvenckepler/bin/64bit"
cp buildspec.json LICENSE "$work/src/"
cp -a data "$work/src/data"
printf 'fixture plugin\n' > "$work/src/nvenckepler.so"
printf '#!/bin/sh\nexit 0\n' > "$work/src/nvenckepler-test"
chmod +x "$work/src/nvenckepler-test"
cat > "$work/src/CMakeLists.txt" <<'CMAKE'
cmake_minimum_required(VERSION 3.28)
project(nvenckepler VERSION ${FIXTURE_VERSION} LANGUAGES NONE)
install(FILES nvenckepler.so DESTINATION lib/x86_64-linux-gnu/obs-plugins)
install(PROGRAMS nvenckepler-test DESTINATION lib/x86_64-linux-gnu/obs-plugins)
install(DIRECTORY data/ DESTINATION share/obs/obs-plugins/nvenckepler)
install(FILES LICENSE DESTINATION share/doc/nvenckepler)
set(CPACK_SOURCE_GENERATOR TXZ)
set(CPACK_SOURCE_PACKAGE_FILE_NAME "nvenckepler-${FIXTURE_VERSION}-source")
set(CPACK_GENERATOR DEB)
set(CPACK_SET_DESTDIR ON)
set(CPACK_DEBIAN_PACKAGE_MAINTAINER test)
set(CPACK_PACKAGE_FILE_NAME "nvenckepler-${FIXTURE_VERSION}-x86_64-linux-gnu")
include(CPack)
CMAKE
cmake -S "$work/src" -B "$work/build" -DCMAKE_INSTALL_PREFIX=/usr "-DFIXTURE_VERSION=$version"
(cd "$work/build" && cpack --config CPackSourceConfig.cmake && cpack)
cp "$work/build/$prefix-source.tar.xz" "$sources/"
cp "$work/build/$prefix-x86_64-linux-gnu.deb" "$ubuntu/"
cmake --install "$work/build" --prefix "$work/linux"
bash .github/scripts/stage-linux-portable.sh "$work/linux" "$portable/nvenckepler"
for binary in nvenckepler.dll nvenckepler-test.exe nvenckepler.pdb; do
    printf 'fixture %s\n' "$binary" > "$work/stage/nvenckepler/bin/64bit/$binary"
done
cp -a data "$work/stage/nvenckepler/data"
python3 -B .github/scripts/release_assets.py package-windows "$work/stage" "$windows"
python3 -B .github/scripts/release_assets.py collect "$work/artifacts" "$work/out" "v$version" "$sha"
bash .github/scripts/check-release-deb.sh "$work/out/"*.deb
(cd "$work/out" && sha256sum -c SHA256SUMS.txt)
echo "PASS: complete release fixture through both Windows ZIPs, real CPack archives, portable and checksums"
