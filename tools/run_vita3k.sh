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

# NOTE: other agents run Vita3K concurrently (TITLEID DQVN00001): never pkill by name, only our own PID.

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
MARK=$(mktemp); sleep 1   # screenshots dir may be shared: only keep files created by this run

# own stdout is the authoritative log (portable/vita3k.log is shared with other runs)
(cd "$V3K" && VITA3K_MUTE=1 VITA3K_JIT_CACHE_MB=${VITA3K_JIT_CACHE_MB:-32} VITA3K_AUTO_SCREENSHOT="$SHOTS" exec -a v3k-dqv "$BIN" -w -r "$TITLEID" > "$HERE/build/vita3k-stdout.log" 2>&1) &
PID=$!
for ((i=0;i<DUR;i++)); do kill -0 $PID 2>/dev/null || break; sleep 1; done
kill -9 $PID 2>/dev/null; wait $PID 2>/dev/null
echo "ran ~${i}s (pid $PID)"

cp "$HERE/build/vita3k-stdout.log" "$HERE/build/vita3k-run.log" 2>/dev/null
cp "$FS/ux0/data/dqv/dqv.log" "$HERE/build/dqv.log" 2>/dev/null
rm -rf "$HERE/build/shots"; mkdir -p "$HERE/build/shots"
find "$SHOTDIR" -type f -newer "$MARK" -exec cp {} "$HERE/build/shots/" \; 2>/dev/null; rm -f "$MARK"
echo "vita3k log: $HERE/build/vita3k-run.log ($(wc -l < "$HERE/build/vita3k-run.log") lines)"
echo "loader log: $HERE/build/dqv.log ($(wc -l < "$HERE/build/dqv.log" 2>/dev/null) lines)"
echo "shots:"; ls -1 "$HERE/build/shots"
