// Output sinks: a folder picked with the File System Access API, or a streamed (store-only) ZIP built as a Blob.
import type { SourceHandle } from "./source";

export interface Sink {
  put(path: string, data: Uint8Array): Promise<void>;
  /** Copy a user file unchanged (never held in memory as a whole). */
  putFile(path: string, file: SourceHandle, onProgress?: (frac: number) => void): Promise<void>;
  close(): Promise<void>;
}

/** Serialises async operations (several files are produced concurrently, writes must not interleave in a zip). */
class Chain {
  private p: Promise<unknown> = Promise.resolve();
  run<T>(f: () => Promise<T>): Promise<T> {
    const r = this.p.then(f);
    this.p = r.catch(() => undefined);
    return r;
  }
}

export class DirSink implements Sink {
  constructor(private root: FileSystemDirectoryHandle) {}

  private async open(path: string): Promise<FileSystemWritableFileStream> {
    const parts = path.split("/");
    let d = this.root;
    for (const p of parts.slice(0, -1)) d = await d.getDirectoryHandle(p, { create: true });
    const fh = await d.getFileHandle(parts[parts.length - 1], { create: true });
    return fh.createWritable();
  }
  async put(path: string, data: Uint8Array) {
    const w = await this.open(path);
    const CH = 32 << 20;
    for (let o = 0; o < data.length; o += CH) await w.write(data.subarray(o, o + CH) as Uint8Array<ArrayBuffer>);
    await w.close();
  }
  async putFile(path: string, file: SourceHandle, onProgress?: (f: number) => void) {
    const b = file as Blob;
    const w = await this.open(path);
    const reader = b.stream().getReader();
    let done = 0;
    for (;;) {
      const r = await reader.read();
      if (r.done) break;
      await w.write(r.value as Uint8Array<ArrayBuffer>);
      done += r.value.length; onProgress?.(done / b.size);
    }
    await w.close();
  }
  async close() {}
}

// ------------------------------------------------------------------ ZIP
const crcTable = new Int32Array(256);
for (let n = 0; n < 256; n++) { let c = n; for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1; crcTable[n] = c; }
export function crc32(data: Uint8Array, crc = 0): number {
  let c = ~crc;
  for (let i = 0; i < data.length; i++) c = crcTable[(c ^ data[i]) & 255] ^ (c >>> 8);
  return ~c >>> 0;
}

/** Store-only ZIP writer using data descriptors. The archive is accumulated as a Blob (browsers keep large blobs outside the JS heap). */
export class ZipSink implements Sink {
  private blob = new Blob([]);
  private size = 0;
  private central: Uint8Array[] = [];
  private count = 0;
  private chain = new Chain();
  private enc = new TextEncoder();
  result: Blob | null = null;
  private dos: { time: number; date: number };

  constructor(private prefix = "") {
    const d = new Date();
    this.dos = { time: d.getHours() << 11 | d.getMinutes() << 5 | d.getSeconds() >> 1, date: (d.getFullYear() - 1980) << 9 | (d.getMonth() + 1) << 5 | d.getDate() };
  }

  private append(...parts: BlobPart[]) { this.blob = new Blob([this.blob, ...parts]); }

  private async entry(path: string, body: () => Promise<{ crc: number; size: number; part: Blob | Uint8Array }>) {
    const name = this.enc.encode(this.prefix + path);
    const lh = new Uint8Array(30 + name.length), v = new DataView(lh.buffer);
    v.setUint32(0, 0x04034b50, true); v.setUint16(4, 20, true); v.setUint16(6, 0x0808, true);      // data descriptor + utf-8 names
    v.setUint16(10, this.dos.time, true); v.setUint16(12, this.dos.date, true); v.setUint16(26, name.length, true);
    lh.set(name, 30);
    const offset = this.size;
    const { crc, size, part } = await body();
    if (size >= 0xffffffff || offset >= 0xffffffff) throw new Error("zip64 is not supported: split the output");
    const dd = new Uint8Array(16), dv = new DataView(dd.buffer);
    dv.setUint32(0, 0x08074b50, true); dv.setUint32(4, crc, true); dv.setUint32(8, size, true); dv.setUint32(12, size, true);
    this.append(lh, part as BlobPart, dd);
    this.size += lh.length + size + 16;
    const ch = new Uint8Array(46 + name.length), c = new DataView(ch.buffer);
    c.setUint32(0, 0x02014b50, true); c.setUint16(4, 20, true); c.setUint16(6, 20, true); c.setUint16(8, 0x0808, true);
    c.setUint16(12, this.dos.time, true); c.setUint16(14, this.dos.date, true);
    c.setUint32(16, crc, true); c.setUint32(20, size, true); c.setUint32(24, size, true); c.setUint16(28, name.length, true); c.setUint32(42, offset, true);
    ch.set(name, 46);
    this.central.push(ch); this.count++;
  }

  put(path: string, data: Uint8Array) {
    return this.chain.run(() => this.entry(path, async () => ({ crc: crc32(data), size: data.length, part: data })));
  }
  putFile(path: string, file: SourceHandle, onProgress?: (f: number) => void) {
    const b = file as Blob;
    return this.chain.run(() => this.entry(path, async () => {
      const reader = b.stream().getReader();
      let crc = 0, done = 0;
      for (;;) {
        const r = await reader.read();
        if (r.done) break;
        crc = crc32(r.value, crc); done += r.value.length; onProgress?.(done / b.size);
      }
      return { crc, size: b.size, part: b };      // the original File is referenced, not copied
    }));
  }
  close() {
    return this.chain.run(async () => {
      const cd = this.central.reduce((s, c) => s + c.length, 0);
      const end = new Uint8Array(22), v = new DataView(end.buffer);
      v.setUint32(0, 0x06054b50, true); v.setUint16(8, this.count, true); v.setUint16(10, this.count, true);
      v.setUint32(12, cd, true); v.setUint32(16, this.size, true);
      this.append(...(this.central as BlobPart[]), end as BlobPart);
      this.result = new Blob([this.blob], { type: "application/zip" });
    });
  }
}
