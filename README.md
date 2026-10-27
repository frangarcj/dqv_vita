# Dragon Quest V (Android, Unity 4.7.2 / Mono 2.6.5) -- PS Vita so-loader port (skeleton)

Loads the ARMv7 libs of `com.square_enix.android_googleplay.dq5` v1.0.3 (`libmono.so`, `libmain.so`,
`libunity.so`, `libdq5core.so`, `libdq5core_n.so`, `libsdlib_android.so`, `libsqmkex.so`) into the Vita
with [so_util](lib/so_util) (kubridge, fixed addresses), links their imports against the other
loaded modules and our own libc/libm/EGL/GLES2/OpenSLES/NDK layer (`source/dynlib.cpp`), runs the
constructors and `JNI_OnLoad` of every module through [FalsoJNI](lib/falso_jni).
Same toolchain/idioms as the He-Man port (standard hardfp VitaSDK, softfp wrappers through C++ `WRAP()`).

Status (Vita3K): loads the 7 libs, runs ctors + all JNI_OnLoad, runs UnityPlayer's Java boot sequence
(`java.c`: nativeFile(apk), nativeFile(obb), initJni, ..., nativeResume) and then `nativeRender()` on the 16 MiB
"UnityMain" thread (`unity_boot.c`). `nativeRender #0` boots Mono (mono_jit_init, mscorlib/System/UnityEngine
from base.apk), creates the EGL/GLES2 context through vitaGL and compiles Unity's built-in shaders;
then the managed side runs (Boot.cs, MainLoop, level0/sharedassets from the OBB, map ev17 = opening event) and
Unity renders the opening castle scene at ~30 fps in Vita3K (re/screens/mono_first_frame_castle.jpg).
Portrait game: 306x544 surface centred in 960x544 (nativeResize must be repeated after the first frames).
Known gaps: UI/title text not seen yet, audio untested, touch/pad untested in-game, shader cache not shipped.

## Debugging notes
- `tools/br.sh [secs] [shots]`: build + run in Vita3K; `tools/sym.py 0x81xxxxxx`: map eboot addresses of Vita3K
  thread dumps (`VITA3K_THREAD_DUMP=...`) to symbols. libs of the game: address - text base from `dqv.log`
  ("loaded libX text=...") = file offset (Ghidra = +0x10000).
- Emulated signals / GC stop-the-world: `source/reimpl/vsig.c` (see re/REPORT_MONO.md); the 2 s watchdog dumps the
  thread table (`vsig thread table`) when a signal stays pending while a libgc thread waits.
- Heap: 336 MiB newlib heap made RWX at boot (`main.c`), mmap == memalign (`reimpl/mem.c`).
- GL: `reimpl/egl.c` wraps the vitaGL calls that need game-rectangle offsets / sanitising (uniform locations are
  small ids, glGetString is curated, ES3 contexts are refused so Unity uses its ES2 path).
- CMake: `-DDQV_TRACE_IO=ON` logs fread/fseek/inflate.

## Build

```sh
export VITASDK=/usr/local/vitasdk PATH=$VITASDK/bin:$PATH
git submodule update --init            # lib/vitaGL (built by CMake as part of the project)
mkdir build && cd build
cmake -DCMAKE_BUILD_TYPE=Debug ..      # Debug: l_debug/l_info compiled in, log file re-opened per line
make -j10                              # -> build/dqv.vpk   (VPK TITLEID DQVV00001)
```
Needs the `vdpm` packages listed in the He-Man README (opensles, libsndfile, lame, mpg123, opus, vorbis, ogg,
flac, libmathneon, vitaShaRK, kubridge, taihen, SceShaccCgExt, zlib).
CMake options: `-DDQV_TRACE_LINK=ON` (log cross-module link decisions), `-DDQV_TRACE_STUBS=ON` (log every
stub call instead of once).

## Data layout (all paths live in `source/config.h`, root = `ux0:data/dqv/`)

```
ux0:data/dqv/lib/*.so      the 7 libs, flat, original names (from APK lib/armeabi-v7a)
ux0:data/dqv/main.obb      OBB (TODO data agent; io_map_path maps any *.obb here)
ux0:data/dqv/base.apk      APK (TODO data agent; io_map_path maps any *.apk here)
ux0:data/dqv/assets/       extracted APK assets (AAssetManager root)
ux0:data/dqv/root/         sandbox for absolute Android paths (/data/data/<pkg>/... -> root/data/data/...)
ux0:data/dqv/dqv.log       loader log (truncated on boot)
```
Also needs `kubridge.skprx` (taiHEN `*KERNEL`) and, later for GL, `ur0:data/libshacccg.suprx`.

## Run in Vita3K (macOS)

```sh
tools/setup_data.sh              # copies the .so files into Vita3K's ux0:data/dqv/lib (DQV_COPY_DATA=1 also OBB+assets)
tools/run_vita3k.sh 60 20,40     # installs build/dqv.vpk, runs 60 s, copies logs to build/vita3k-run.log + build/dqv.log
python3 tools/check_imports.py   # diff source/dynlib_table.inc against the real imports of the 7 libs
```
Always read `build/dqv.log` (our log) and grep `|E|`/`|C|` in `build/vita3k-run.log`.

## Source layout

```
source/main.c            boot thread (8 MiB stack): init -> loader -> JNI_OnLoad -> mono/unity stubs -> SKELETON OK
source/loader.c/.h       module table, load (fixed addrs), relocate, cross-module link, ctors, dlopen/dlsym/dl_unwind_find_exidx
source/dynlib.cpp/.inc   import table (561+ symbols); WRAP() for every float/double signature
source/softfp_wrappers.hpp
source/java.c            FalsoJNI stub (RegisterNatives are recorded in fjni_natives[])
source/patch.c           kuser helper patch for all modules, hook point for code patches
source/mono_glue.c       STUB (Mono agent)      source/unity_boot.c  STUB (Unity agent)
source/reimpl/           bionic compat: errno (per-thread cell), pthread (bionic 4-byte mutex/cond), io (path mapping,
                         stat/dirent conversion, FILE via SceLibc, __sF fake), mem (mmap family), sys (env, sysconf,
                         signals=logged no-ops, time), cxa (guards), misc (SHA1, aeabi, getauxval), stubs (UNIMPLEMENTED once),
                         egl (vitaGL-backed), gl_stubs, asset_manager (AAssetManager over assets/)
source/utils/            logger (console + dqv.log), init, glutil (vitaGL init, GLSL shader hook), dialog, utils
lib/                     so_util, falso_jni (RegisterNatives registry + log to file), falso_ndk, libc_bridge, sha1, kubridge, vitaGL (submodule)
```
