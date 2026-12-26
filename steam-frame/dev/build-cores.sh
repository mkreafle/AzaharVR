#!/bin/bash
# Builds PicoDrive for the Steam Frame on an x86-64 Linux PC, with a light gun in its libretro port
# (steam-frame/cores/picodrive-light-gun.patch): for games that need the 32X. A file of its own, never
# part of a release: PicoDrive's licence forbids commercial use. deploy.sh --cores sends it.
#   steam-frame/dev/build-cores.sh
# Needs the build image build-on-pc.sh makes (run that once). The core: ~/.cache/azaharframe/pc/cores.
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
COMMIT=dbdec263599e9aed2a845899ee7e2c32ee74ef0c
PATCH=$HERE/../cores/picodrive-light-gun.patch
C=${AZAHARFRAME_PORTABLE_CACHE:-$HOME/.cache/azaharframe/pc}
IMAGE=azaharframe-pc:$(cat "$HERE/../portable/Containerfile" "$HERE/Containerfile.pc" | sha256sum | cut -c1-12)
podman image inspect "$IMAGE" > /dev/null 2>&1 || { echo "build-cores: no build image; run steam-frame/dev/build-on-pc.sh once" >&2; exit 1; }
STAMP=$(printf '%s ' "$COMMIT" "$IMAGE" "$(sha256sum < "$PATCH")")
OUT=$C/cores
if [ -f "$OUT/picodrive_libretro.so" ] && [ "$(cat "$OUT/picodrive.stamp" 2> /dev/null)" = "$STAMP" ]; then
  echo "picodrive is up to date"; exit 0
fi
D=$(mktemp -d "$C/picodrive.XXXXXX"); trap 'rm -rf "$D"' EXIT
git -C "$D" init -q
git -C "$D" fetch -q --depth 1 https://github.com/libretro/picodrive.git "$COMMIT"
git -C "$D" -c advice.detachedHead=false checkout -q FETCH_HEAD
git -C "$D" submodule update -q --init --recursive --depth 1
git -C "$D" apply --whitespace=nowarn "$PATCH"
echo "building picodrive"
podman run --rm --init --security-opt label=disable -v "$D:/src" -w /src "$IMAGE" \
  bash -c 'make -f Makefile.libretro platform=aarch64 -j"$(($(nproc) > 6 ? $(nproc) - 4 : 2))" && strip picodrive_libretro.so' > "$C/picodrive.log" 2>&1 ||
  { grep -E 'error|Error' "$C/picodrive.log" | head >&2; echo "build-cores: failed (log: $C/picodrive.log)" >&2; exit 1; }
mkdir -p "$OUT"; mv "$D/picodrive_libretro.so" "$OUT/"; printf '%s' "$STAMP" > "$OUT/picodrive.stamp"
ls -l "$OUT/picodrive_libretro.so"
