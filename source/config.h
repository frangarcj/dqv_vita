/*
 * config.h -- single place for every path / address / size the loader depends on.
 *
 * DATA_PATH comes from CMake (-DDATA_PATH="ux0:data/dqv/", with trailing '/'); the rest is derived
 * here so the layout can be changed in one spot.
 *
 * Data layout on the Vita (all under DATA_PATH):
 *   lib/libmono.so libmain.so libunity.so libdq5core.so libdq5core_n.so libsdlib_android.so libsqmkex.so
 *                                    the ARMv7 libs from the APK's lib/armeabi-v7a (flat, original names)
 *   main.obb                         the untouched OBB expansion (TODO: owned by the data agent)
 *   assets/                          the APK's assets/ directory (AAssetManager root)
 *   root/                            sandbox for absolute Android paths (/data/data/<pkg>/..., /sdcard/...)
 *   files/ cache/                    Application.persistentDataPath / cacheDir (see java.c)
 *   dqv.log                          loader log (truncated on every boot)
 */
#ifndef DQV_CONFIG_H
#define DQV_CONFIG_H

#ifndef DATA_PATH
#define DATA_PATH "ux0:data/dqv/"
#endif

#define LIB_PATH         DATA_PATH "lib/"
#define OBB_PATH         DATA_PATH "main.obb"
#define APK_PATH         DATA_PATH "base.apk"
#define ASSETS_PATH      DATA_PATH "assets/"
#define ROOT_PATH        DATA_PATH "root"          /* no trailing '/': prefix for absolute Android paths */
#define FILES_PATH       DATA_PATH "files"
#define CACHE_PATH       DATA_PATH "cache"
#define MAPS_PATH        DATA_PATH "maps"          /* generated /proc/self/maps (loader.c) */
#define LOG_FILE_PATH    DATA_PATH "dqv.log"

#define ANDROID_PACKAGE  "com.square_enix.android_googleplay.dq5"

/* Where the loaded .so images live (fixed addresses, via kubridge). Each module takes
 *   [load_addr - 64 KiB patch arena | text | data+bss]   and the next one starts right after.
 * Modules total ~35 MiB; the newlib heap (see main.c) sits below (0x82000000..0x91000000 in Vita3K,
 * measured with heman), vitaGL's blocks are allocated by the system elsewhere. */
#define MODULES_BASE_ADDR  0x98010000
#define MODULE_PATCH_SIZE  0x10000
/* "kuser helpers" page (__kuser_cmpxchg / __kuser_memory_barrier emulation, see patch.c). */
#define KUSER_BLOCK_ADDR   0x9D000000

/* newlib heap (malloc/memalign, made RWX at boot, see main.c). ATTRIBUTE2=12 (extended memory) in the SFO.
 * Vita3K aligns a block to the lowest set bit of its size, so keep it a multiple of 16 MiB and below the
 * modules at MODULES_BASE_ADDR (the free window starts ~0x82000000). */
#ifndef DQV_HEAP_MB
#define DQV_HEAP_MB 336
#endif

/* Stack of the thread that runs the whole boot sequence (Unity/Mono init are stack hungry). */
#define BOOT_THREAD_STACK  (8 * 1024 * 1024)

/* ---- Java side (java.c, io.c): Android identity and surface size ---- */
#ifndef ANDROID_PACKAGE
#define ANDROID_PACKAGE "com.square_enix.android_googleplay.dq5"
#endif

/* Android-style ABSOLUTE paths handed to Unity/Mono.  Mono resolves relative paths against the cwd
 * ("ux0:..." would be considered relative and mangled), so everything Mono/Unity see must start
 * with '/'.  The loader's io path-mapper (reimpl/io.c) turns them into the real ux0: files:
 *     *.apk                       -> DATA_PATH "base.apk"
 *     *.obb                       -> DATA_PATH "main.obb"          (already in io.c)
 *     /data/data/<pkg>/files...   -> DATA_PATH "files..."
 *     /data/data/<pkg>/cache...   -> DATA_PATH "cache..."
 *     anything else absolute      -> DATA_PATH "root" + path
 */
#define ANDROID_APK_PATH   "/data/app/" ANDROID_PACKAGE "-1/base.apk"
#define ANDROID_OBB_PATH   "/storage/emulated/0/Android/obb/" ANDROID_PACKAGE "/main.105." ANDROID_PACKAGE ".obb"
#define ANDROID_FILES_DIR  "/data/data/" ANDROID_PACKAGE "/files"   /* = Application.persistentDataPath = save dir */
#define ANDROID_CACHE_DIR  "/data/data/" ANDROID_PACKAGE "/cache"
#define ANDROID_EXT_DIR    "/storage/emulated/0"

/* Surface/display size.  THE GAME IS PORTRAIT-ONLY (manifest screenOrientation=1, camera ortho size
 * = 225/aspect, UI laid out for aspect <= 0.75).  9:16 at the Vita's full height = 306x544; the
 * graphics side blits it pillar-boxed into 960x544.  (408x544 = 3:4 also works: the game has an
 * "aspect > 0.74 => tablet layout" branch.)  Landscape 960x544 would crop the UI vertically. */
#ifndef DQV_SCREEN_W
#define DQV_SCREEN_W 306
#endif
#ifndef DQV_SCREEN_H
#define DQV_SCREEN_H 544
#endif
/* Where the portrait surface sits on the 960x544 screen (centred, pillar-boxed). */
#define DQV_SCREEN_X0   ((960 - DQV_SCREEN_W) / 2)
#define DQV_SCREEN_Y0   ((544 - DQV_SCREEN_H) / 2)
#define DQV_DENSITY_DPI 220          /* 5" 960x544 */

/* Locale.getDefault().toString(): GetLangages.cs only knows ko / zh_* ; anything else => ENGLISH(1).
 * "ja_JP" would NOT give Japanese (no such branch).  Use "ko_KR" / "zh_TW" / "zh_CN" for the other
 * three available languages (msg/ko, msg/tl = Traditional, msg/sl = Simplified). */
#ifndef DQV_LOCALE
#define DQV_LOCALE "en_US"
#endif

#endif
