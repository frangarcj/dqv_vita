# DQV web data builder

A static web page that turns **your own** Dragon Quest V Android files (Google Play v1.0.3 APK + OBB `main.105`) into the `ux0:data/dqv/` folder of the native PS Vita port. It replaces `tools/make_data.py` + `tools/convert` for end users: nothing to install, nothing is uploaded (everything runs in the browser tab, in Web Workers), and the site contains no game data.

* `index.html` + `dist/app.js` is the whole site (the worker is inlined in `app.js`, no CDN, no other requests): serve this folder from any static host (GitHub Pages, `python3 -m http.server -d web`, ...) or open `index.html` from disk.
* Output goes either straight into a folder picked with the File System Access API (Chrome, Edge, Opera: e.g. a mounted memory card or a local folder) or, in every other browser (Firefox, Safari), into one store-only `dqv.zip` (about 400 MB, contains a `dqv/` folder).
* The converted pack is checked against the sha256 of the reference conversion (`PACK_SHA256` in `src/pipeline.ts`, the same constants as `tools/make_data.py`) and the page says "identical to the reference conversion" when it matches.

## What is produced

Exactly what `make_data.py` writes: `lib/` (libdq5core.so, libsdlib_android.so from the APK), `assets/` (filelist.bin, ct.inf), `main.obb` (your OBB, copied byte for byte), `pack/{index.bin,meta.pak,mesh.pak,tex.pak,blob.pak}`, `cg/*.bin` (precompiled GPU programs from `extras/cg`, embedded in the script at build time) and `config.txt` (language and, if not the default, `layout=`). The pack files are byte-identical to the Python converter's.

## Design

```
page (main thread)                        workers (N = cores, max 8)
  UI, MD5 early check       ---------->    md5 of a File (8 MB slices)
  pipeline.ts:                             init: open APK/OBB as zip (central directory only)
   1 check zip + md5                       enum:    inflate a Unity file, read its object table (+ Shader names)
   2 lib/ assets/ cg/ config.txt           convert: inflate, read objects with the TypeTree reader,
   3 enumerate all 21 608 serialized files           convert texture/mesh/material/shader/prefab/anim/font/text,
     -> registry (gid per exportable object)         SHA-1 each blob
   4 convert in parallel     <----------   blobs (transferred, not copied)
   5 pack.ts: sort by Resources path, dedupe by SHA-1, index.bin; sha256 (crypto.subtle) vs reference
   6 sink: folder (DirSink) or ZIP (ZipSink); main.obb is streamed from the user's File in parallel
```

* The inputs are never loaded whole: `source.ts` slices the `File` on demand, `zip.ts` reads the central directory and inflates single entries with the vendored [fflate](https://github.com/101arrowz/fflate) (`vendor/`, MIT). The OBB has 21 606 deflated Unity files (about 490 MB uncompressed); each worker holds one at a time.
* `unity.ts` is the Unity 4.7.2 serialized-file (format 9) reader plus a TypeTree value reader that mirrors UnityPy 1.25's. The game's files carry **no** type trees (stripped player build), so the trees of the 45 classes that occur come from `src/typetrees.ts`, dumped from UnityPy's class database by `tools/gen_typetrees.py` (only needed to regenerate it). `src/classids.ts` is the UnityPy class id table.
* `tex.ts` `mesh.ts` `material.ts` `misc.ts` `prefab.ts` `blob.ts` `pack.ts` are line-by-line ports of `tools/convert/dqvconv/*` and `write_pack`; the layouts are documented in `tools/convert/FORMAT.md`. Differences by design: only the options the make_data run uses (RGB24 to RGB565, RGBA32 kept as RGBA8888); DXT1/DXT5 textures are not supported (the game has none); the raw shader dumps (`pack_shaders`) are not written (they are not part of the output).
* `pipeline.ts` runs unchanged in the browser and in Node; `node-env.ts` / `node-run.ts` / `worker.node.ts` are the Node glue used by the test harness.
* MD5 (`md5.ts`) is incremental because the OBB cannot be hashed in one go; SHA-256 uses `crypto.subtle` on the finished pack files.

## Build

```sh
cd web
npm install          # esbuild, typescript (dev only; fflate is vendored)
npm run build        # -> dist/app.js (committed) and test/.dist/ (node harness, ignored); also regenerates src/cgdata.ts from ../extras/cg
npm run check        # same + tsc type check
```

`dist/app.js` is committed so the site can be served as is. Rebuild and commit it after changing `src/`.

## Test (headless, Node >= 20)

```sh
node web/test/convert_node.mjs DQ5.apk main.105.com.square_enix.android_googleplay.dq5.obb /tmp/dqv_data [--lang ja] [--layout split] [--jobs 8]
```

Runs the same pipeline with worker_threads and exits 0 only if the five pack files are byte-identical (sha256) to the reference conversion. The rest of the output (`lib/ assets/ cg/ main.obb`) can be compared with `python3 tools/make_data.py --no-pack ...` using `diff -r`.

## Browser support and limits

| | |
|---|---|
| Chrome / Edge / Opera | everything, including writing into a folder (File System Access API; pick an empty folder, then copy it to the card) |
| Firefox / Safari | everything except the folder picker: the result is a `dqv.zip` download (built as a Blob, so it is held by the browser, about 400 MB) |
| memory | roughly 1.5 GB (the 200 MB pack is assembled in memory, plus the workers) |
| not supported | other game versions (md5 is checked), zip64 archives |

The page was developed against Chrome (headless smoke test: select files, ZIP download and OPFS folder output); Firefox and Safari are untested.
