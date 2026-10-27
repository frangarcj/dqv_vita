# Dragon Quest V (PS Vita)

<p align="center"><img src="extras/livearea/pic0.png" width="480"></p>

A native PS Vita port of the Android version of *Dragon Quest V: Hand of the Heavenly Bride* (Square Enix, v1.0.3). The Android game logic (`libdq5core.so`) and audio engine
(`libsdlib_android.so`) are loaded in memory and run unchanged; everything that Unity did (scenes, sprites, UI, effects) is a C++ re-implementation on top of vitaGL.
**No Unity runtime is involved and no game data is included**: you convert your own copy of the game once, on a PC.

* All five shipped languages: English (default), Japanese, Korean, Traditional and Simplified Chinese.
* Landscape display (the original is portrait-only; `layout=portrait` restores it). Physical controls plus touch, as on Android. Saves are the original format (`data1..5.dat`).
* Cloud Save / Google Drive and the online present-code features are not available (the game shows its normal "connection failed" message).

Status: playable up to the title screen, new game, intro and the menu system; field/battle/world-map rendering is still being completed (see [DEVELOPERS.md](DEVELOPERS.md)).

## Setup (end users)

### 1. Vita requirements
* A hacked PS Vita with [taiHEN](https://github.com/yifanlu/taiHEN). Install **kubridge**: copy `kubridge.skprx` ([releases](https://github.com/bythos14/kubridge/releases/)) to `ux0:tai/` and add it under `*KERNEL` in `ux0:tai/config.txt`:
  ```
  *KERNEL
  ux0:tai/kubridge.skprx
  ```
  (reboot afterwards).
* `libshacccg.suprx` is **not needed** as long as `ux0:data/dqv/cg/*.bin` exists (prepared by step 3): the only programmable shaders are shipped precompiled. If you delete `cg/` the game falls back to compiling them
  and then needs `libshacccg.suprx` ([guide](https://samilops2.gitbook.io/vita-troubleshooting-guide/shader-compiler/extract-libshacccg.suprx)).

### 2. Get the game files (legally, from your own Google Play purchase)
You need exactly these two files (the script checks their md5):

| file | version | md5 |
|---|---|---|
| `DRAGON QUEST V` APK | v1.0.3 (`com.square_enix.android_googleplay.dq5`) | `c2d52842b467815c2f1f36ece53e151f` |
| `main.105.com.square_enix.android_googleplay.dq5.obb` | main.105 | `dd15c635f179d7cbf1deca1263313c16` |

The OBB is in `/sdcard/Android/obb/com.square_enix.android_googleplay.dq5/` on your phone; the APK can be extracted with any APK extractor app or `adb pull $(adb shell pm path com.square_enix.android_googleplay.dq5 | cut -d: -f2) dq5.apk`.

### 3. Prepare the data on a PC (Windows, macOS or Linux)
Needs Python 3.10+ (3.12 recommended), about 2 GB of free RAM and 1.5 GB of free disk, and internet access on first run (it creates `tools/.venv` and installs the pinned packages of `tools/requirements.txt`).

```sh
python3 tools/make_data.py DQ5.apk main.105.com.square_enix.android_googleplay.dq5.obb dqv_data        # add --lang ja|ko|zh-tw|zh-cn if you want another language
```

It takes a few minutes (the asset conversion is the long part) and produces `dqv_data/`:

```
lib/        libdq5core.so, libsdlib_android.so   (taken unchanged from the APK)
assets/     filelist.bin, ct.inf
main.obb    your OBB, unchanged
pack/       index.bin + 4 .pak files             (converted Unity assets, ~200 MB)
cg/         3 precompiled shader blobs
config.txt  user settings
```

Copy **the contents** of `dqv_data/` to `ux0:data/dqv/` on the Vita (FTP via VitaShell, or USB). Total size ~400 MB.

### 4. Install the app
Install `dqvn.vpk` (from the [Releases](../../releases) page, or build it yourself, see below) with VitaShell. The bubble is "Dragon Quest V". The first launch takes a little longer.

### config.txt
`ux0:data/dqv/config.txt`, one `key=value` per line (`#` = comment):

| key | values | meaning |
|---|---|---|
| `lang` | `en` (default), `ja`, `ko`, `zh-tw`, `zh-cn` | game language (menus, native text, fonts). Changing it does not touch your saves. |
| `confirm` | `circle` | swap Cross/Circle (Japanese layout) |
| `layout` | `landscape` (default), `split`, `portrait` | screen layout: full 960x544 world with the UI panel on the right / world beside the panel / the original portrait pillar-box. `ui_side=left` puts the panel on the left. |

## Controls
| Button | Field | Menus |
|---|---|---|
| D-pad / left stick | move | move the cursor |
| Cross | confirm / talk-check (A) | confirm |
| Circle | cancel / talk (B) | cancel / back |
| Triangle | command menu | |
| Square | area map | |
| L / R (or right stick) | rotate the camera; L+R or R3 = reset north | |
| Start | quit dialog | |
| touch screen | everything that was touch-only on Android (name entry, shops, battle commands ...) | |

<<<<<<< HEAD
## Saves
Written by the game itself to `ux0:data/dqv/saves1/` (`data1..5.dat` = adventure logs/autosave, `data9.dat` = system data), in the original Android format. Back that folder up before updating.
Logs: `ux0:data/dqv/dqvn1.log` (errors only in the release build).
=======
`ux0:data/dqv/battletest<slot>.on` (`game/BattleTest`): the game boots normally (title), then after `delay` frames the driver calls libdq5core's own debug entry points, as the original debug menu did: `DebugSetMapName("B-<short battle map>")`, optional `DebugSetValue(12, id, 0)`... `(12,-1,0)` (party; the default debug party is the hero LV14 + Harry), `DebugSetValue(8, g, monster<<16 | count)` for groups 0..3, then `DebugSetValue(8, 4, 0)` = `setTileId` + `Encount::brew` + `Global::startBattle()` (game part 5). File lines: `map btlca1` (the SHORT native name; `unity_load_fld` copies it into a 16-byte stack buffer and builds `map/btl/btlca/stage/btlca1`, so a full path smashes the stack), `mon <id> <count>` (up to 4), `party <id>`, `delay N`, `repeat N`.
Then drive the existing battle screens with `INPUT_SCRIPT` touches (logical coords, origin bottom-left; Fight (224,165), Attack (104,165), Magic (297,165), target list rows (104,166)/(104,120), spell Cast button (204,97)); pad buttons do not move the MenuPort cursor yet. Verified: map `btlca1` + burr babies (fight to victory, return to the title), `btl_pl_d` + Healslime x2/Gourdzilla/Samigina (attack, spell Woosh with its wind effect, damage numbers, aura effect, party HP/MP updates).
Battle layout (portrait): `Global.CameraInitParams[1]` view rect (0,0.275,1,0.42) scaled by aspect: the 3D view is the middle band, `SceneCamera.s_clearPlane` blacks the rest.
Battle layout (landscape, cfg in `config.txt`): `battle_layout=large|panorama|panel|band` (default `large`): `large` = whole surface, zoom auto-fitted to the monsters (measured from their mesh vertices while the battle opens, eased 0.02/frame, <= 1.75), `panorama` = whole surface, `battle_zoom=100..175` (default 150), `panel` = whole surface at 100 %, `band` = the original 4:3 band with black bars (drawn on `Fade::FullCamera(1)`). The scene is zoomed about the monsters' feet; the world is slid left by half a panel while the command/status windows are shown. `battle_speed=1..4` (any layout, default 1) runs the whole host frame (GameUpdate, coroutines, MenuPort, fades) N times per displayed frame while a battle stage is loaded (`NativeManager::InBattleStage`; extra iterations skip Render/Present and advance Time by 1/30 s). Verified: update counter runs 3x at battle_speed=3 with a stable 27 Hz in Vita3K and working menus; attack animations at speed > 1 not inspected.
>>>>>>> 75cf14a (Landscape battles: whole-surface 3D view (battle_layout=large|panorama|panel|band, battle_zoom), battle_speed=1..4, README/07 docs)

## Troubleshooting
| symptom | cause / fix |
|---|---|
| crash at launch / "kubridge" in the log | kubridge is not loaded: check `ux0:tai/config.txt` (`*KERNEL` section) and reboot |
| black screen, log says `cannot open the asset pack` | `ux0:data/dqv/pack/` missing or incomplete: redo step 3 and copy **all** files |
| log: `DevInit ... -> 0` or `cannot open main.obb` | `main.obb` missing/renamed, or it is not the main.105 OBB |
| `make_data.py` says "md5 mismatch" | wrong game version; this port supports Google Play v1.0.3 / main.105 only (`--skip-md5` at your own risk) |
| `make_data.py` fails in `pip install` | use Python 3.12 (`py -3.12`/`python3.12`); behind a proxy set `HTTPS_PROXY`; or install `tools/requirements.txt` yourself and pass `--no-venv` |
| error about shaders / `libshacccg` | `ux0:data/dqv/cg/` missing (re-run step 3) or install libshacccg.suprx (see above) |
| wrong language | edit `lang=` in `config.txt` |
| out of memory on load | close other apps; the game needs ~250 MB; the app uses the extended memory mode (SFO ATTRIBUTE2) |

## Build (developers)
You need a standard (hardfp) [vitasdk](https://github.com/vitasdk) and these packages (`vdpm`):
```sh
vdpm opensles libsndfile lame mpg123 opus libvorbis libogg flac libmathneon vitaShaRK kubridge taihen SceShaccCgExt zlib
git clone --recurse-submodules <this repository>      # vitaGL (lib/vitaGL) is built from the submodule, the SDK one lacks GL_COMBINE
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target dqvn.vpk-vpk -j8         # -> build/dqvn.vpk
```
or use the container: see [.github/workflows/compilation.yml](.github/workflows/compilation.yml) (`vitasdk/vitasdk`).

| CMake option | default | meaning |
|---|---|---|
| `CMAKE_BUILD_TYPE` | - | `Release` = optimised, errors-only log, no developer tools. `Debug` = full log + developer tools |
| `DQV_DEV_TOOLS` | ON for Debug, OFF for Release | test scenes (`*test<slot>.on`), engine self tests, scripted UI (`ui_*` keys) |
| `DQVN_SLOT` | 1 | install slot 1-9 (title id `DQVN0000<slot>`, `saves<slot>`, `dqvn<slot>.log`): lets several builds coexist (development) |
| `DQV_FAST_BOOT` | ON for Debug, OFF for Release | shortened boot logos (development) |
| `VITA_VERSION` (edit CMakeLists) | `01.00` | version shown in the LiveArea / SFO |

LiveArea images (`extras/livearea/*.png`) are generated from the game's own launcher icon by `extras/livearea/src/make_art.py <apk>`; they remain Square Enix artwork, replace them if you redistribute a VPK.

## On-Vita data preparation instead of a PC step? (evaluated, not implemented)
The converter (`tools/convert`) is Python + UnityPy + texture decoders. A first-boot converter on the Vita would remove the PC step, but:

| | PC script (current) | converter inside the VPK |
|---|---|---|
| effort for the user | one command, 5 min, needs Python | none |
| implementation | done (~1k lines Python, reuses UnityPy) | needs a C++ port of: Unity 4.7 serialized-file + TypeTree reader, LZ4/deflate handling, ETC/PVRTC/DXT/ASTC texture decoders -> RGB565/RGBA4444, mesh/material/animation/shader conversion, prefab flattening (~5-8k lines, no UnityPy equivalent exists in C) |
| speed | ~25 s on 8 cores | 4-core 444 MHz ARM + memory-card IO: estimated 1-3 hours for 21 600 files / 390 MB of serialized data (and it would have to be redone for every converter bug fix) |
| memory | ~2 GB RAM | 512 MB total: needs a streaming converter, no global object graph |
| risk | low, testable in CI, reproducible | high; every format bug is a crash on device |

A cheaper middle road if the PC step turns out to be a barrier: keep the converter on the PC but publish a tiny desktop GUI/exe wrapper (PyInstaller, one click, drag & drop the APK+OBB) - the script is already self-contained and cross-platform. A lazy "convert on first use" scheme inside the game would still need the full C++ converter. Recommendation: stay with `make_data.py`.

## Credits
TheFloW (so_util), gl33ntwine (soloader-boilerplate, FalsoJNI), Rinnegatamante (vitaGL, vitaShaRK), frangarcj (opensles), bythos14 (kubridge), the vitasdk team; UnityPy (K0lb3) for the converter.
Dragon Quest is a trademark of Square Enix. This project contains no Square Enix game data.
