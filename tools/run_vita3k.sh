#!/bin/bash
# Install the freshly built VPK into Vita3K's portable fs and run it, taking screenshots at the
# given times, then kill the emulator. Reads the loader log ux0:data/dqv/dqv.log afterwards.
#
# Usage: tools/run_vita3k.sh [duration_s=60] [shot_times="15,30,45"]
# Output: build/vita3k-run.log (Vita3K log), build/dqv.log (loader log), build/shots/
set -u
DUR=${1:-60}
SHOTS=${2:-15,30,45}
HERE=$(cd "$(dirname "$0")/.." && pwd)
V3K=/Users/frangar/Fun/vita3k/build/macos/bin
BIN=$V3K/Vita3K.app/Contents/MacOS/Vita3K
FS=$V3K/portable/fs
TITLEID=DQVV00001
VPK=${VPK:-$HERE/build/dqv.vpk}
APPTITLE="Dragon Quest V"

[ -f "$VPK" ] || { echo "missing $VPK (build first)"; exit 1; }

pkill -9 -f "MacOS/Vita3K" 2>/dev/null; sleep 1

# (Re)install the app by unpacking the VPK (it is a zip).
rm -rf "$FS/ux0/app/$TITLEID"
mkdir -p "$FS/ux0/app/$TITLEID"
unzip -q -o "$VPK" -d "$FS/ux0/app/$TITLEID"

# kubridge must be loaded through taiHEN's config.txt or the loader aborts.
if ! grep -q "kubridge.skprx" "$FS/ux0/tai/config.txt" 2>/dev/null; then
  mkdir -p "$FS/ux0/tai"
  printf '*KERNEL\nux0:tai/kubridge.skprx\n' > "$FS/ux0/tai/config.txt"
fi
[ -f "$FS/ux0/tai/kubridge.skprx" ] || { echo "missing $FS/ux0/tai/kubridge.skprx"; exit 1; }

# Game libs must already be in $FS/ux0/data/dqv/lib (see tools/setup_data.sh).
[ -f "$FS/ux0/data/dqv/lib/libunity.so" ] || echo "WARNING: no libunity.so in ux0:data/dqv/lib (run tools/setup_data.sh)"
rm -f "$FS/ux0/data/dqv/dqv.log"

SHOTDIR="$V3K/portable/screenshots/$APPTITLE"
rm -rf "$SHOTDIR"
: > "$V3K/portable/vita3k.log"

(cd "$V3K" && VITA3K_AUTO_SCREENSHOT="$SHOTS" timeout -s KILL "$DUR" "$BIN" -w -r "$TITLEID" > "$HERE/build/vita3k-stdout.log" 2>&1)
echo "exit: $?"
pkill -9 -f "MacOS/Vita3K" 2>/dev/null

cp "$V3K/portable/vita3k.log" "$HERE/build/vita3k-run.log" 2>/dev/null
cp "$FS/ux0/data/dqv/dqv.log" "$HERE/build/dqv.log" 2>/dev/null
rm -rf "$HERE/build/shots"; mkdir -p "$HERE/build/shots"
cp "$SHOTDIR"/* "$HERE/build/shots/" 2>/dev/null
echo "vita3k log: $HERE/build/vita3k-run.log ($(wc -l < "$HERE/build/vita3k-run.log") lines)"
echo "loader log: $HERE/build/dqv.log ($(wc -l < "$HERE/build/dqv.log" 2>/dev/null) lines)"
echo "shots:"; ls -1 "$HERE/build/shots"
