#!/bin/bash
# Puts Khronos's OpenXR loader into a staged Linux PC package (after pc/stage-bundle.sh), so that VR starts
# on a system that has none; the loader finds SteamVR, or another runtime, by itself. The same version as
# the Windows package's (.github/workflows/pcvr.yml).
#   pc/build-openxr-loader.sh <package dir>
# Runs where the program was built (CMake, Ninja, a C++ compiler, curl).
set -euo pipefail
VERSION=1.1.49
SHA256=74e9260a1876b0540171571a09bad853302ec68a911200321be8b0591ca94111
OUT=$(cd "${1:?usage: pc/build-openxr-loader.sh <package dir>}" && pwd)
[ -d "$OUT/lib" ] || { echo "no lib/ in $OUT: run pc/stage-bundle.sh first" >&2; exit 1; }
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
curl -fsSL --max-time 300 -o "$T/sdk.tar.gz" "https://github.com/KhronosGroup/OpenXR-SDK/archive/refs/tags/release-$VERSION.tar.gz"
echo "$SHA256  $T/sdk.tar.gz" | sha256sum -c --quiet
mkdir "$T/sdk"; tar -xzf "$T/sdk.tar.gz" -C "$T/sdk" --strip-components 1
# (its own jsoncpp, and no name of a system library in it)
cmake -S "$T/sdk" -B "$T/b" -G Ninja -DCMAKE_BUILD_TYPE=Release -DDYNAMIC_LOADER=ON -DBUILD_TESTS=OFF \
  -DBUILD_CONFORMANCE_TESTS=OFF -DBUILD_WITH_SYSTEM_JSONCPP=OFF -DCMAKE_SKIP_RPATH=ON > "$T/log" 2>&1 &&
  ninja -C "$T/b" openxr_loader >> "$T/log" 2>&1 || { tail -30 "$T/log" >&2; exit 1; }
cp -L "$(find "$T/b" -name libopenxr_loader.so.1 | head -1)" "$OUT/lib/libopenxr_loader.so.1"
strip "$OUT/lib/libopenxr_loader.so.1"; chmod 755 "$OUT/lib/libopenxr_loader.so.1"
cp "$T/sdk/LICENSES/Apache-2.0.txt" "$OUT/licenses/OpenXR-Loader-LICENSE.txt"
echo "OpenXR loader $VERSION in $OUT/lib"
