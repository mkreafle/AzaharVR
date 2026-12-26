#!/bin/bash
# Builds the portable release for the Steam Frame on an x86-64 Linux PC, in the project's own ARM64 build
# image under QEMU, with the compiler run by the PC itself (Containerfile.pc), and packs and checks it there.
#   steam-frame/dev/build-on-pc.sh [--deploy] [version]        (version: default "dev-<commit>")
#   --deploy   then send it to the headset (deploy.sh)
# Needs podman and QEMU's user emulation for ARM64 (qemu-user-static, qemu-aarch64 in binfmt_misc).
# The build tree and the compiler cache stay in ~/.cache/azaharframe/pc, so a later build does only
# what changed.  AZAHARFRAME_JOBS: parallel jobs (default: all threads but four).
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$HERE/../.." && pwd)
DEPLOY=
[ "${1:-}" != --deploy ] || { DEPLOY=1; shift; }
VERSION=${1:-dev-$(git -C "$REPO" rev-parse --short HEAD)}
export AZAHARFRAME_PORTABLE_CACHE=${AZAHARFRAME_PORTABLE_CACHE:-$HOME/.cache/azaharframe/pc}
C=$AZAHARFRAME_PORTABLE_CACHE
[ -e /proc/sys/fs/binfmt_misc/qemu-aarch64 ] || { echo "build-on-pc: no QEMU for ARM64 programs (install qemu-user-static)" >&2; exit 1; }
mkdir -p "$C"
# SELinux would keep the containers out of the checkout; relabelling it would change the user's files
printf '[containers]\nlabel = false\n' > "$C/containers.conf"
export CONTAINERS_CONF_OVERRIDE=$C/containers.conf
T0=$(date +%s)

P=$REPO/steam-frame/portable
BASE=azaharframe-portable:$(sha256sum "$P/Containerfile" | cut -c1-12)
podman image inspect "$BASE" > /dev/null 2>&1 ||
  podman build --platform linux/arm64 -t "$BASE" -f "$P/Containerfile" "$P"
IMAGE=azaharframe-pc:$(cat "$P/Containerfile" "$HERE/Containerfile.pc" | sha256sum | cut -c1-12)
podman image inspect "$IMAGE" > /dev/null 2>&1 ||
  podman build --pull=never --build-arg BASE="localhost/$BASE" -t "$IMAGE" -f "$HERE/Containerfile.pc" "$HERE"

# Another checkout or branch can bring files older than the build tree's objects, which ninja would then
# take for current.  So each file whose content is new here since the last build gets the time of now.
SEEN=$C/seen.sha256
( cd "$REPO" && find . \( -name .git -o -path ./build -o -path './steam-frame/release/*.tar.gz' \) -prune -o -type f -print0 |
    sort -z | xargs -0 -P 8 -n 500 sha256sum | sort -k2 ) > "$SEEN.new"
if [ -f "$SEEN" ]; then
  comm -13 <(sort "$SEEN") <(sort "$SEEN.new") | cut -c67- | ( cd "$REPO" && tr '\n' '\0' | xargs -0 -r touch -c )
fi
rm -f "$SEEN"   # an interrupted build leaves none: see below
if [ -d "$C/work/build" ] && [ ! -f "$C/tree-ok" ]; then
  echo "build-on-pc: the last build did not finish; the tree is made again (from the compiler cache)"
  rm -rf "$C/work/build"
fi
rm -f "$C/tree-ok"; mv "$SEEN.new" "$SEEN"

rm -rf "$C/out"
J=${AZAHARFRAME_JOBS:-$(( $(nproc) > 6 ? $(nproc) - 4 : 2 ))}
LOG=$C/build.log
echo "building $VERSION with $J jobs (log: $LOG)"
rc=0
AZAHARFRAME_NO_LOCK=1 AZAHARFRAME_NO_PACK=1 AZAHARFRAME_JOBS=$J AZAHARFRAME_PORTABLE_IMAGE=$IMAGE \
  "$REPO/steam-frame/build-portable.sh" "$VERSION" > "$LOG" 2>&1 || rc=$?
# a compile error leaves a good tree (ninja goes on from there)
if [ "$rc" = 0 ] || grep -q '^ninja stopped or failed' "$LOG"; then touch "$C/tree-ok"; fi
if [ "$rc" != 0 ]; then
  grep -nE 'error:|FAILED|CMake Error|undefined' "$LOG" | head -20 >&2 || true
  tail -5 "$LOG" >&2; echo "build-on-pc: the build failed" >&2; exit 1
fi
T1=$(date +%s)
mkdir -p "$C/release"
podman run --rm --init -v "$REPO:/src:ro" -v "$C/out:/out:ro" -v "$C/release:/release" \
  -e AZAHARFRAME_BUNDLE=/out/bundle -e AZAHARFRAME_REQUIRE_PORTABLE=1 -e ALLOW_MISSING_HOST=1 \
  "$IMAGE" /src/steam-frame/release/make-release.sh "$VERSION" /out/bin /release
T2=$(date +%s)
echo "built in $((T1 - T0)) s, packed and checked in $((T2 - T1)) s: $C/release/azaharlightgun-$VERSION-linux-arm64.tar.gz"
[ -z "$DEPLOY" ] || exec "$HERE/deploy.sh" "$C/release/azaharlightgun-$VERSION-linux-arm64.tar.gz"
