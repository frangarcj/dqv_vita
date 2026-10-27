#!/bin/bash
# Populate the Vita3K emulated memory card with the game's native libraries (idempotent).
#
# Layout (see source/config.h; all under ux0:data/dqv/):
#   lib/*.so          the 7 ARMv7 libs from the APK's lib/armeabi-v7a (flat, original file names)
#   main.obb          (optional, DQV_COPY_DATA=1) untouched OBB            [TODO: data agent]
#   assets/           (optional, DQV_COPY_DATA=1) APK assets/              [TODO: data agent]
#
# Env overrides: DQV_ROOT, DQV_LIBS, DQV_APK, DQV_OBB, DQV_COPY_DATA
set -euo pipefail

ROOT="${DQV_ROOT:-/Users/frangar/Fun/vita3k/build/macos/bin/portable/fs/ux0/data/dqv}"
LIBS="${DQV_LIBS:-/Users/frangar/Fun/dqv/re/bin}"
APK="${DQV_APK:-/Users/frangar/Fun/dqv/extract/apk}"
OBB="${DQV_OBB:-/Users/frangar/Fun/dqv/extract/cache/com.square_enix.android_googleplay.dq5/main.105.com.square_enix.android_googleplay.dq5.obb}"

mkdir -p "$ROOT/lib"
echo "[1] libs -> $ROOT/lib"
for f in libmono.so libmain.so libunity.so libdq5core.so libdq5core_n.so libsdlib_android.so libsqmkex.so; do
  [ -f "$LIBS/$f" ] || { echo "missing $LIBS/$f" >&2; exit 1; }
  cmp -s "$LIBS/$f" "$ROOT/lib/$f" || cp -f "$LIBS/$f" "$ROOT/lib/$f"
done

if [ "${DQV_COPY_DATA:-0}" = "1" ]; then
  echo "[2] OBB -> $ROOT/main.obb"
  [ -f "$OBB" ] && { cmp -s "$OBB" "$ROOT/main.obb" || cp -f "$OBB" "$ROOT/main.obb"; }
  echo "[3] APK assets -> $ROOT/assets"
  [ -d "$APK/assets" ] && rsync -a "$APK/assets/" "$ROOT/assets/"
fi
ls -la "$ROOT" "$ROOT/lib"
