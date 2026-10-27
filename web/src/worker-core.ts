// Worker-side request handler, shared by the browser Worker and the Node worker_threads entry points.
import { openHandle, type SourceHandle } from "./source";
import { ZipReader } from "./zip";
import { UnitySource } from "./unitysrc";
import { Registry, type RegData } from "./registry";
import { enumFile, convertFile } from "./convert";
import { Md5 } from "./md5";

let src: UnitySource | null = null;
let reg: Registry | null = null;

export type Request =
  | { t: "md5"; file: SourceHandle }
  | { t: "init"; apk: SourceHandle; obb: SourceHandle }
  | { t: "reg"; data: RegData }
  | { t: "enum"; names: string[] }
  | { t: "convert"; names: string[] };

export interface Reply { result: any; transfer?: ArrayBuffer[]; }

export async function handle(m: Request, progress: (p: any) => void): Promise<Reply> {
  switch (m.t) {
    case "md5": {
      const s = await openHandle(m.file);
      const h = new Md5();
      const CH = 8 << 20;
      for (let o = 0, last = 0; o < s.size; o += CH) {
        h.update(await s.read(o, Math.min(CH, s.size - o)));
        if (o - last > (32 << 20)) { progress(o / s.size); last = o; }
      }
      return { result: h.hex() };
    }
    case "init":
      src = new UnitySource(await ZipReader.open(await openHandle(m.apk)), await ZipReader.open(await openHandle(m.obb)));
      return { result: true };
    case "reg":
      reg = Registry.fromData(m.data);
      return { result: true };
    case "enum": {
      const out = [];
      for (const n of m.names) out.push(await enumFile(n, src!));
      const transfer: ArrayBuffer[] = [];
      for (const r of out) transfer.push(r.pids.buffer as ArrayBuffer, r.classes.buffer as ArrayBuffer);
      return { result: out, transfer };
    }
    case "convert": {
      const res = { out: [] as any[], warns: [] as string[], fails: [] as any[] };
      const transfer: ArrayBuffer[] = [];
      for (const n of m.names) {
        const r = await convertFile(n, reg!, src!);
        res.out.push(...r.out); res.warns.push(...r.warns); res.fails.push(...r.fails);
      }
      for (const o of res.out) transfer.push(o.blob.buffer);
      return { result: res, transfer };
    }
  }
}
