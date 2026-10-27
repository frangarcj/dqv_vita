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
#define ASSETS_PATH      DATA_PATH "assets/"
#define ROOT_PATH        DATA_PATH "root"          /* no trailing '/': prefix for absolute Android paths */
#define FILES_PATH       DATA_PATH "files"
#define CACHE_PATH       DATA_PATH "cache"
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

/* Stack of the thread that runs the whole boot sequence (Unity/Mono init are stack hungry). */
#define BOOT_THREAD_STACK  (8 * 1024 * 1024)

#endif
