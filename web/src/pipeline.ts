// The whole conversion: check inputs, extract APK files, convert the Unity assets in a worker pool, write everything to a sink.
// Equivalent of tools/make_data.py + tools/convert/dqv_convert.py; runs unchanged in the browser and in Node.
import * as B from "./blob";
import { openHandle, type SourceHandle } from "./source";
import { ZipReader } from "./zip";
import { UnitySource, HEX32 } from "./unitysrc";
import { Registry, EXPORT_KIND, SCENE_FILES } from "./registry";
import { CLASS_NAMES } from "./classids";
import { Pool } from "./pool";
import type { Sink } from "./sinks";
import type { EnumResult, ConvOut } from "./convert";
import { writePack, type PackObj, type PackFiles } from "./pack";
import { hex } from "./util";
import { CG_FILES } from "./cgdata";

export const KNOWN_MD5 = {
  apk: "c2d52842b467815c2f1f36ece53e151f",     // Dragon Quest V v1.0.3 APK (com.square_enix.android_googleplay.dq5)
  obb: "dd15c635f179d7cbf1deca1263313c16",     // main.105.com.square_enix.android_googleplay.dq5.obb
};
/** sha256 of the pack produced from the supported APK/OBB by tools/make_data.py (the conversion is deterministic). */
export const PACK_SHA256: Record<string, string> = {
  "index.bin": "f545c720de3fd605762e8f4b9368afac7a13109b6b2a1e5473e049975e38271d",
  "meta.pak": "56cac028071c9146217ba60d3e64899beb553d0e3a364c932798e4d410143a64",
  "mesh.pak": "c467d7f28000a0dc1e5c497826adcd3bcdbdf0eee3b6109d45f88ed3fc704449",
  "tex.pak": "9becf4f626f50408bbe66cf4379ad81d5a5e6a62f169cee75b820e1fab33c189",
  "blob.pak": "5fd6ae21586b87d8ae65ad7f41da03e0253bcec6b6fa92d49d6b120ad4b51cc8",
};
export const LANGS = ["en", "ja", "ko", "zh-tw", "zh-cn"];
export const LAYOUTS = ["landscape", "split", "portrait"];
const LIBS = ["libdq5core.so", "libsdlib_android.so"];

export type InputErrorCode = "bad_zip" | "md5" | "wrong_apk" | "wrong_obb";
/** A problem with the files the user selected (as opposed to an internal failure). */
export class InputError extends Error {
  constructor(public code: InputErrorCode, public which: "apk" | "obb", message: string, public got?: string) { super(message); }
}

export interface Options { lang: string; layout: string; skipMd5?: boolean; }
export interface Progress { phase: Phase; frac: number; detail?: string; }
export type Phase = "check" | "extract" | "enumerate" | "convert" | "pack" | "write";
export interface Report {
  seconds: Record<string, number>;
  sha256: Record<string, string>;
  identical: boolean;               // pack files == the reference conversion
  objects: number; failures: string[]; warnings: number;
  sizes: Record<string, number>;
}

const log = (...a: any[]) => (globalThis as any).DQV_LOG?.(...a);

async function sha256(b: Uint8Array) { return hex(new Uint8Array(await crypto.subtle.digest("SHA-256", b as BufferSource))); }

export function configText(lang: string, layout: string): string {
  let t = "# Dragon Quest V (native port) -- ux0:data/dqv/config.txt, one key=value per line\n";
  t += `# lang: en (default) | ja | ko | zh-tw | zh-cn\nlang=${lang}\n`;
  t += "# confirm=circle   swap Cross/Circle (Japanese layout)\n# layout=landscape|split|portrait   screen layout (default landscape)\n";
  if (layout !== "landscape") t += `layout=${layout}\n`;
  return t;
}

export async function convertAll(inputs: { apk: SourceHandle; obb: SourceHandle }, opts: Options, sink: Sink, pool: Pool,
                                 progress: (p: Progress) => void): Promise<Report> {
  const seconds: Record<string, number> = {};
  let t = performance.now();
  const lap = (k: string) => { const n = performance.now(); seconds[k] = (n - t) / 1000; t = n; };

  // ---- 1. check the inputs: zip structure, then md5 (like make_data.check_inputs)
  progress({ phase: "check", frac: 0 });
  const apkSrc = await openHandle(inputs.apk), obbSrc = await openHandle(inputs.obb);
  let apkZip: ZipReader, obbZip: ZipReader;
  try { apkZip = await ZipReader.open(apkSrc); } catch (e: any) { throw new InputError("bad_zip", "apk", "APK is not a valid zip file: " + e.message); }
  try { obbZip = await ZipReader.open(obbSrc); } catch (e: any) { throw new InputError("bad_zip", "obb", "OBB is not a valid zip file: " + e.message); }
  if (!apkZip.has("lib/armeabi-v7a/libdq5core.so") || !apkZip.has("assets/bin/Data/mainData")) throw new InputError("wrong_apk", "apk", "this APK does not look like Dragon Quest V (libdq5core.so / mainData missing)");
  if (obbZip.entries.filter(e => HEX32.test(e.name)).length < 21000) throw new InputError("wrong_obb", "obb", "this OBB does not hold the Dragon Quest V assets");
  const frac = [0, 0];
  const sums = await Promise.all((["apk", "obb"] as const).map((k, i) =>
    pool.run<string>({ t: "md5", file: inputs[k] }, { onProgress: p => { frac[i] = p; progress({ phase: "check", frac: (frac[0] * apkSrc.size + frac[1] * obbSrc.size) / (apkSrc.size + obbSrc.size) }); } })));
  (["apk", "obb"] as const).forEach((k, i) => {
    if (sums[i] !== KNOWN_MD5[k] && !opts.skipMd5)
      throw new InputError("md5", k, `${k.toUpperCase()} md5 mismatch: expected ${KNOWN_MD5[k]}, got ${sums[i]}`, sums[i]);
  });
  progress({ phase: "check", frac: 1 });
  lap("check");

  // ---- 2. files that are copied/extracted as they are
  progress({ phase: "extract", frac: 0 });
  for (const lib of LIBS) await sink.put("lib/" + lib, await apkZip.read("lib/armeabi-v7a/" + lib));
  for (const a of ["filelist.bin", "ct.inf"]) await sink.put("assets/" + a, await apkZip.read("assets/" + a));
  for (const [name, data] of Object.entries(CG_FILES)) await sink.put("cg/" + name, data);
  await sink.put("config.txt", new TextEncoder().encode(configText(opts.lang, opts.layout)));
  // main.obb is the user's own file, copied byte for byte; runs in the background while the workers convert
  let obbProgress = 0;
  const obbCopy = sink.putFile("main.obb", inputs.obb, f => { obbProgress = f; });
  obbCopy.catch(() => undefined);
  progress({ phase: "extract", frac: 1 });
  lap("extract");

  // ---- 3. enumerate every serialized file (gid assignment needs all of them)
  const src = new UnitySource(apkZip, obbZip);
  await pool.broadcast({ t: "init", apk: inputs.apk, obb: inputs.obb });
  const { names, sizes } = src.listFiles();
  const enumRes: EnumResult[] = new Array(names.length);
  const CH = 48;
  let done = 0;
  const jobs: Promise<void>[] = [];
  for (let i = 0; i < names.length; i += CH) {
    jobs.push(pool.run<EnumResult[]>({ t: "enum", names: names.slice(i, i + CH) }).then(r => {
      r.forEach((x, k) => { enumRes[i + k] = x; });
      done += r.length; progress({ phase: "enumerate", frac: done / names.length });
    }));
  }
  await Promise.all(jobs);

  const reg = new Registry();
  reg.files = new Set(names); reg.fileList = names;
  const classOf = new Map<string, Map<number, number>>();       // for the container check
  for (const r of enumRes) {
    const m = new Map<number, number>();
    const shaders = new Map(r.shaders);
    r.pids.forEach((pid, i) => {
      m.set(pid, r.classes[i]);
      const k = EXPORT_KIND[CLASS_NAMES[r.classes[i]]];
      if (k) {
        const g = reg.add(r.name, pid, k);
        if (k === B.K_SHADER) reg.shaderNames.set(g, shaders.get(pid) || "");
      }
    });
    classOf.set(r.name, m);
  }
  // prefab roots = GameObjects named by the Resources container; the two player scenes
  const container = await loadContainer(src);
  for (const [, fname, pid] of container) {
    const cn = classOf.get(fname)?.get(pid);
    if (cn !== undefined && CLASS_NAMES[cn] === "GameObject") reg.add(fname, pid, B.K_PREFAB);
  }
  for (const s of SCENE_FILES) reg.sceneGid.set(s, reg.add(s, 0, B.K_PREFAB));
  classOf.clear();
  lap("enumerate");

  // ---- 4. convert in parallel
  await pool.broadcast({ t: "reg", data: reg.toData() });
  const work = names.filter(n => reg.byFile.has(n)).sort((a, b) => sizes.get(b)! - sizes.get(a)! || (a < b ? -1 : 1));
  const results = new Map<number, PackObj>();
  const shaderDumps = new Map<string, number>();
  const failures: string[] = [];
  let warnings = 0, filesDone = 0;
  const groups: string[][] = [];
  for (let i = 0; i < work.length;) {
    const g: string[] = [];
    let bytes = 0;
    while (i < work.length && g.length < 8 && (g.length === 0 || bytes + sizes.get(work[i])! < (3 << 20))) { bytes += sizes.get(work[i])!; g.push(work[i++]); }
    groups.push(g);
  }
  await Promise.all(groups.map(g => pool.run<{ out: ConvOut[]; warns: string[]; fails: [string, number, string][] }>({ t: "convert", names: g }).then(r => {
    for (const o of r.out) {
      results.set(o.gid, { kind: o.kind, name: o.name, aux: o.aux, blob: o.blob, sha1: o.sha1 });
      if (o.shader) {       // two different shader texts with the same dump name would need the Python ".N.txt" disambiguation
        const prev = shaderDumps.get(o.shader.dump);
        if (prev !== undefined && prev !== o.shader.textLen) failures.push(`shader dump name clash: ${o.shader.dump}`);
        shaderDumps.set(o.shader.dump, o.shader.textLen);
      }
    }
    warnings += r.warns.length;
    for (const f of r.fails) failures.push(`${f[0]}:${f[1]} ${f[2]}`);
    filesDone += g.length; progress({ phase: "convert", frac: filesDone / work.length, detail: `${results.size}` });
  })));
  lap("convert");

  // ---- 5. lay out the pack, verify it against the reference hashes, write it
  progress({ phase: "pack", frac: 0 });
  const pack: PackFiles = writePack(reg, results, container);
  const sha: Record<string, string> = {}, psizes: Record<string, number> = {};
  let identical = true;
  let k = 0;
  for (const [f, data] of Object.entries(pack)) {
    sha[f] = await sha256(data); psizes[f] = data.length;
    if (sha[f] !== PACK_SHA256[f]) identical = false;
    progress({ phase: "pack", frac: ++k / 5 });
  }
  lap("pack");
  progress({ phase: "write", frac: 0 });
  k = 0;
  for (const [f, data] of Object.entries(pack)) { await sink.put("pack/" + f, data); progress({ phase: "write", frac: ++k / 6 + 0 }); }
  await obbCopy;
  progress({ phase: "write", frac: 1 });
  await sink.close();
  lap("write");
  log("obb copy fraction", obbProgress);
  return { seconds, sha256: sha, identical, objects: results.size, failures, warnings, sizes: psizes };
}

/** ResourceManager.m_Container of mainData: Resources.Load key -> (file, path id). */
async function loadContainer(src: UnitySource): Promise<[string, string, number][]> {
  const sf = await src.load("mainData");
  const rm = [...sf.objects.values()].find(o => CLASS_NAMES[o.classId] === "ResourceManager");
  if (!rm) throw new InputError("wrong_apk", "apk", "no ResourceManager in mainData");
  const t = rm.read();
  return t.m_Container.map(([key, pp]: [string, any]) => [key, pp.m_FileID === 0 ? "mainData" : sf.externals[pp.m_FileID - 1], pp.m_PathID]);
}
