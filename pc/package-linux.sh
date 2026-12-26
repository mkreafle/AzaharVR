#!/bin/bash
# Azahar Lightgun for PC VR on Linux x86-64: builds, tests, packs and checks it in the container that
# .github/workflows/pcvr.yml builds in, by the same steps.
#   pc/package-linux.sh VERSION [out dir]        (out dir: default ~/.cache/azaharframe/pcvr/release)
# Needs podman. The build tree and the compiler cache stay in ~/.cache/azaharframe/pcvr.
# AZAHARFRAME_JOBS: parallel jobs (default: all threads but four).
set -euo pipefail
REPO=$(cd "$(dirname "$0")/.." && pwd)
VERSION=${1:?usage: pc/package-linux.sh VERSION [out dir]}
[[ "$VERSION" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]] || { echo "not a version: $VERSION" >&2; exit 2; }
C=$HOME/.cache/azaharframe/pcvr
OUT=${2:-$C/release}
mkdir -p "$C/build" "$C/ccache" "$OUT"
# (the image as it was on 26 December 2026)
IMAGE=docker.io/opensauce04/azahar-build-environment@sha256:b62af13c7c6bf17bb530aa56ce67458f1cfba44379055865af0d12fbd060e2cd
. "$REPO/steam-frame/release/brand.sh"
N=$(nproc); JOBS=${AZAHARFRAME_JOBS:-$((N > 6 ? N - 4 : 2))}
# a worktree's history is in the main checkout
GITDIR=$(git -C "$REPO" rev-parse --path-format=absolute --git-common-dir)
# (the source as /src: its paths are in the program, and this machine's say whose it is)
podman run --rm --init --security-opt label=disable --user 0 \
  -v "$REPO:/src:ro" -v "$GITDIR:$GITDIR:ro" -v "$C/build:/b" -v "$C/ccache:/ccache" -v "$OUT:/out" -w /src \
  -e CCACHE_DIR=/ccache -e CCACHE_COMPILERCHECK=content -e CCACHE_SLOPPINESS=time_macros \
  -e NINJA_JOBS="$JOBS" -e V="$VERSION" -e ID="$BRAND_ID" -e HOME=/tmp "$IMAGE" bash -euo pipefail -c '
git config --global --add safe.directory "*"
pc/build-linux.sh /b -- -DCMAKE_C_COMPILER_LAUNCHER=ccache -DCMAKE_CXX_COMPILER_LAUNCHER=ccache \
  -DAZAHARFRAME_TEST_HOOKS=OFF -DGIT_TAG="$V"
export QT_QPA_PLATFORM=offscreen
# (at once, each in a folder of its own: some tests are in two of the groups, and write where they start)
pids=
for g in pcvr frame_xr frame_cores; do
  mkdir -p "/tmp/tests-$g/home"
  (cd "/tmp/tests-$g" && TMPDIR=$PWD HOME=$PWD/home exec /b/bin/Release/tests "[$g]" > log 2>&1) & pids="$pids $!"
done
failed=
for p in $pids; do wait "$p" || failed=1; done
for g in pcvr frame_xr frame_cores; do echo "== tests: $g"; if [ -n "$failed" ]; then cat "/tmp/tests-$g/log"; else tail -3 "/tmp/tests-$g/log"; fi; done
[ -z "$failed" ]
P=$(mktemp -d)/$ID
mkdir -p "$P/art" "$P/shaders"
cp /b/bin/Release/azahar LICENSE.txt THIRD_PARTY_NOTICES.md "$P/"
cp steam-frame/art/*.png steam-frame/art/CREDITS.md dist/pcvr/art/NotoSans-* "$P/art/"
cp steam-frame/shaders/*.slang steam-frame/shaders/*.slangp "$P/shaders/"
pc/stage-bundle.sh "$P"
pc/build-openxr-loader.sh "$P"
cp steam-frame/portable/licenses/*.txt "$P/licenses/"
pc/check-bundle.sh "$P"
if grep -rlaE "/home/[a-z]" "$P" --include=azahar --include="*.so*" | grep -v "/lib/" ; then
  echo "a home folder of the build machine is in the package" >&2; exit 1
fi
NAME="$ID-$V-linux-x86_64.tar.gz"
tar --owner=0 --group=0 --numeric-owner -C "$(dirname "$P")" -czf "/out/$NAME" "$ID"
cd /out && sha256sum "$NAME" | tee SHA256SUMS-linux.txt
'
echo "wrote $OUT/$BRAND_ID-$VERSION-linux-x86_64.tar.gz"
