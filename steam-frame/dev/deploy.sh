#!/bin/bash
# Sends a release tarball from a PC to a Steam Frame over SSH and runs its installer there, which
# also adds or updates the "Azahar Lightgun" entry in the Steam library.
#   steam-frame/dev/deploy.sh [options] [azaharlightgun-*-linux-arm64.tar.gz]
#   --host [USER@]ADDRESS   the headset; remembered in ~/.config/azaharframe-dev/frame-host
#   --rom FILE              also copy a game to ~/Games/roms on the headset (may be given again)
#   --cores                 only put the libretro cores on the headset (not part of any release): Genesis
#                           Plus GX (Genesis and Sega CD) and MAME 2003-Plus (arcade) from libretro's
#                           own server, and PicoDrive with a light gun, for 32X games (built here: build-cores.sh)
#   --logs                  only fetch the headset's latest logs, into ./frame-logs
#   --restore               only put back the program that was there before the first deploy
# Without a tarball: the newest in ~/.cache/azaharframe/pc/release (or $AZAHARFRAME_OUT).
# Games, saves and settings stay. Before the first deploy the installed program and all of its
# data (saves, save states, settings) are copied to ~/Games/AzaharLightgun/before-dev on the headset.
set -euo pipefail
CONF=${XDG_CONFIG_HOME:-$HOME/.config}/azaharframe-dev/frame-host
OUT=${AZAHARFRAME_OUT:-$HOME/.cache/azaharframe/pc/release}
HOST= TARBALL= MODE=deploy
ROMS=()
die() { echo "deploy: $*" >&2; exit 1; }
while [ $# -gt 0 ]; do
  case "$1" in
    --host) HOST=${2:?--host needs an address}; shift ;;
    --rom) ROMS+=("${2:?--rom needs a file}"); shift ;;
    --cores) MODE=cores ;;
    --logs) MODE=logs ;;
    --restore) MODE=restore ;;
    -h | --help) sed -n '2,/^set -e/p' "$0" | sed '$d; s/^# \{0,1\}//'; exit 0 ;;
    -*) die "unknown option $1 (--help)" ;;
    *) TARBALL=$1 ;;
  esac
  shift
done
if [ -n "$HOST" ]; then
  case "$HOST" in -*) die "not an address: $HOST" ;; esac
  mkdir -p "$(dirname "$CONF")"; printf '%s\n' "$HOST" > "$CONF"
elif [ -f "$CONF" ]; then
  HOST=$(head -n 1 "$CONF")
else
  die "which headset? Run once with --host USER@ADDRESS"
fi
for r in "${ROMS[@]}"; do [ -f "$r" ] || die "no such file: $r"; done
if [ "$MODE" = deploy ]; then
  [ -n "$TARBALL" ] || TARBALL=$(ls -t "$OUT"/azaharlightgun-*-linux-arm64.tar.gz 2> /dev/null | grep -v framedrop | head -n 1 || true)
  [ -n "$TARBALL" ] && [ -f "$TARBALL" ] || die "no release tarball (looked in $OUT); build one with steam-frame/dev/build-on-pc.sh"
fi

# One connection for every step, so a password is asked for once.
CTL=$(mktemp -d)
SSH=(ssh -o ControlMaster=auto -o ControlPath="$CTL/s" -o ControlPersist=60 -o ConnectTimeout=10)
trap '"${SSH[@]}" -O exit "$HOST" > /dev/null 2>&1 || true; rm -rf "$CTL"' EXIT
"${SSH[@]}" "$HOST" true || die "cannot reach $HOST over SSH (is the headset awake?)"
[ "$("${SSH[@]}" "$HOST" uname -m)" = aarch64 ] || die "$HOST is not a Steam Frame (not an ARM machine)"
running() { "${SSH[@]}" "$HOST" 'pgrep -f "^$HOME/Games/AzaharLightgun/app/azahar" > /dev/null'; }

case "$MODE" in
  cores)
    T=$CTL/cores; mkdir "$T"
    "$(dirname "$0")/build-cores.sh"
    cp "${AZAHARFRAME_PORTABLE_CACHE:-$HOME/.cache/azaharframe/pc}/cores/picodrive_libretro.so" "$T/"
    for c in genesis_plus_gx mame2003_plus; do
      echo "downloading $c"
      curl -fsSL --max-time 300 -o "$T/$c.zip" \
        "https://buildbot.libretro.com/nightly/linux/aarch64/latest/${c}_libretro.so.zip" || die "$c was not downloaded"
      unzip -q -o "$T/$c.zip" "${c}_libretro.so" -d "$T"
    done
    for c in genesis_plus_gx mame2003_plus picodrive; do
      [ "$(head -c 20 "$T/${c}_libretro.so" | od -An -tx1 -j18 -N1 | tr -d ' ')" = b7 ] || die "$c is not an ARM64 program"
      # beside it first: a game may have the old one open
      "${SSH[@]}" "$HOST" "D=\$HOME/.local/share/AzaharLightgun/user/cores; mkdir -p \"\$D\" && cat > \"\$D/$c.new\" && mv \"\$D/$c.new\" \"\$D/${c}_libretro.so\" && ls -l \"\$D/${c}_libretro.so\"" < "$T/${c}_libretro.so"
    done
    exit 0 ;;
  logs)
    mkdir -p frame-logs
    "${SSH[@]}" "$HOST" 'cd "$HOME/.local/share/AzaharLightgun" && find . -name "*.log*" -o -name "*log.txt*" | tar -czf - -T -' |
      tar -xzf - -C frame-logs
    echo "logs are in $PWD/frame-logs"
    exit 0 ;;
  restore)
    running && die "Azahar is running on the headset; quit it first"
    "${SSH[@]}" "$HOST" bash -s << 'REMOTE'
set -e
cd "$HOME/Games/AzaharLightgun"
[ -x before-dev/app/install.sh ] || { echo "there is no earlier program to put back" >&2; exit 1; }
# its own installer, so the files and the Steam entry are as that version makes them
bash before-dev/app/install.sh
echo "The saves and settings from before are in $PWD/before-dev/user (not put back by themselves)."
REMOTE
    exit 0 ;;
esac

running && die "Azahar is running on the headset; quit it first"
SUM=$(sha256sum "$TARBALL" | cut -d' ' -f1)
echo "sending $(basename "$TARBALL") ($(du -h "$TARBALL" | cut -f1)) to $HOST"
"${SSH[@]}" "$HOST" 'mkdir -p "$HOME/.cache/azaharframe-dev" && cat > "$HOME/.cache/azaharframe-dev/release.tar.gz"' < "$TARBALL"
"${SSH[@]}" "$HOST" bash -s -- "$SUM" << 'REMOTE'
set -e
C=$HOME/.cache/azaharframe-dev G=$HOME/Games/AzaharLightgun
echo "$1  $C/release.tar.gz" | sha256sum -c --quiet
if [ -d "$G/app" ] && [ ! -d "$G/before-dev" ]; then
  echo "keeping the installed program in $G/before-dev"
  rm -rf "$G/before-dev.new"; mkdir -p "$G/before-dev.new"
  cp -a "$G/app" "$G/before-dev.new/app"
  D=$HOME/.local/share/AzaharLightgun/user
  [ ! -d "$D" ] || cp -a "$D" "$G/before-dev.new/user"
  mv "$G/before-dev.new" "$G/before-dev"
fi
rm -rf "$C/release"; mkdir -p "$C/release"
tar -xzf "$C/release.tar.gz" -C "$C/release"
bash "$C/release/install.sh"
rm -rf "$C/release" "$C/release.tar.gz"
REMOTE
for r in "${ROMS[@]}"; do
  n=$(basename "$r")
  echo "sending $n to ~/Games/roms"
  "${SSH[@]}" "$HOST" "mkdir -p \"\$HOME/Games/roms\" && cat > \"\$HOME/Games/roms/\"$(printf %q "$n")" < "$r"
done
