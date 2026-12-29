// SPDX-License-Identifier: GPL-3.0-only
// Rinse's break, in the browser: the block the firmware reads (dsp/rinse.h RinseBreak, made for the built-in break by
// tools/make_break.py) and how a break of your own takes the built-in one's place in a package. The editor makes the
// block; the install page puts it into the image before sending it. Both encoders here are make_break.py's, sample for
// sample (web/break_test.mjs checks them against dsp/break_data.h).
import { Package, crc16 } from "./install/fm1pkg.js";

export const MAGIC = "RINSE BREAK v1";
export const SLICES = 16, SLICE = 4864, N = SLICES * SLICE, BARS = 6, AD_N = 155 * 256, RATE = 22050;
const O_NAME = 16, O_BPM = 28, O_VER = 30, O_SLOT = 31, O_CLS = 32, O_RING = O_CLS + SLICES, O_MU = O_RING + SLICES * BARS, O_AD = O_MU + N;
export const SIZE = O_AD + AD_N;                     // 117,648 B
export const SLOTS = "ABC";                         // the breaks a build carries (one before 2026-12-29: A alone)
export const KINDS = ["KICK", "SNARE", "HAT"];       // what a slice starts with (the chopper swaps like for like)

export function mulaw(s) {                           // 16-bit sample -> mu-law byte
  const sign = s < 0 ? 0x80 : 0, m = Math.min(Math.abs(s | 0), 32635) + 0x84;
  const e = 31 - Math.clz32(m) - 7;
  return ~(sign | e << 4 | (m >> (e + 3) & 15)) & 0xFF;
}
export function unmu(u) {
  u = ~u & 0xFF;
  const v = ((((u & 15) << 3) + 0x84) << (u >> 4 & 7)) - 0x84;
  return u & 0x80 ? -v : v;
}
const STEP = [7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118,
  130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282,
  1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493,
  10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767];
const IDX = [-1, -1, -1, -1, 2, 4, 6, 8];
export function adpcm(pcm) {                         // Int16Array(N) -> 4-bit IMA ADPCM, blocks of 256 B (4 of head, 504 samples)
  const out = new Uint8Array(AD_N);
  let idx = 0, o = 0;
  for (let at = 0; at < pcm.length; at += 504) {
    let pred = pcm[at];
    out[o] = pred & 0xFF; out[o + 1] = (pred >> 8) & 0xFF; out[o + 2] = idx; out[o + 3] = 0;
    const nib = new Uint8Array(504);
    for (let i = 0; i < 504; i++) {
      const s = pcm[Math.min(at + i, at + Math.min(503, pcm.length - 1 - at))];
      const st = STEP[idx];
      let d = s - pred, n = d < 0 ? 8 : 0, q = st >> 3;
      d = Math.abs(d);
      for (const [bit, k] of [[4, st], [2, st >> 1], [1, st >> 2]]) if (d >= k) { n |= bit; d -= k; q += k; }
      pred = Math.max(-32768, Math.min(32767, n & 8 ? pred - q : pred + q));
      idx = Math.max(0, Math.min(88, idx + IDX[n & 7]));
      nib[i] = n;
    }
    for (let i = 0; i < 504; i += 2) out[o + 4 + i / 2] = nib[i] | nib[i + 1] << 4;
    o += 256;
  }
  return out;
}
export function ring(x) {                            // the loudness through each slice: 6 bars a slice, 0..255, as the screen draws it
  const n = SLICES * BARS, r = new Float64Array(n);
  for (let i = 0; i < n; i++) {
    const a = Math.floor(i * x.length / n), b = Math.floor((i + 1) * x.length / n);
    let s = 0;
    for (let k = a; k < b; k++) s += x[k] * x[k];
    r[i] = Math.sqrt(s / Math.max(1, b - a));
  }
  const top = Math.max(...r) || 1;
  return Uint8Array.from(r, (v) => Math.floor(Math.pow(v / top, 0.6) * 255));
}

// a break (Int16Array of N samples at 22.05 kHz, the 16 slices end to end) -> the block
export function makeBlock({ pcm, name = "MY BREAK", bpm = 136, kinds }) {
  if (pcm.length !== N) throw new Error(`a break is ${N} samples, not ${pcm.length}`);
  const b = new Uint8Array(SIZE);
  for (let i = 0; i < MAGIC.length; i++) b[i] = MAGIC.charCodeAt(i);
  const nm = name.toUpperCase().replace(/[^ -Z]/g, "").slice(0, 11);
  for (let i = 0; i < nm.length; i++) b[O_NAME + i] = nm.charCodeAt(i);
  bpm = Math.max(40, Math.min(300, Math.round(bpm)));
  b[O_BPM] = bpm & 0xFF; b[O_BPM + 1] = bpm >> 8; b[O_VER] = 1;
  for (let i = 0; i < SLICES; i++) b[O_CLS + i] = Math.max(0, Math.min(2, kinds ? kinds[i] : 2));
  const f = Float32Array.from(pcm, (s) => s / 32768);
  b.set(ring(f), O_RING);
  for (let i = 0; i < N; i++) b[O_MU + i] = mulaw(pcm[i]);
  b.set(adpcm(pcm), O_AD);
  return b;
}
export function readBlock(b) {                       // -> {name, bpm, kinds, mu} or throws
  if (!(b instanceof Uint8Array) || b.length !== SIZE) throw new Error("not a Rinse break (its size)");
  for (let i = 0; i < MAGIC.length; i++) if (b[i] !== MAGIC.charCodeAt(i)) throw new Error("not a Rinse break");
  let name = "";
  for (let i = 0; i < 12 && b[O_NAME + i]; i++) name += String.fromCharCode(b[O_NAME + i]);
  return { name, bpm: b[O_BPM] | b[O_BPM + 1] << 8, kinds: Array.from(b.subarray(O_CLS, O_CLS + SLICES)),
    ring: b.subarray(O_RING, O_RING + SLICES * BARS), mu: b.subarray(O_MU, O_MU + N) };
}
function findIn(app) {                               // where the blocks are in the app: [A's, B's, C's], or [A's] in an older build
  const m = Array.from(MAGIC + "\0\0", (c) => c.charCodeAt(0)), at = [];
  for (let i = app.indexOf(m[0]); i >= 0; i = app.indexOf(m[0], i + 1)) {
    if (!m.every((v, j) => app[i + j] === v)) continue;
    if (i + SIZE > app.length) throw new Error("the break block runs past the app");
    const n = app[i + O_SLOT];
    if (n >= SLOTS.length || at[n] !== undefined) throw new Error("two break blocks for one place in this package");
    at[n] = i;
  }
  if (!at.length) throw new Error("this package has no break block (a Rinse build before the break editor?)");
  for (let n = 0; n < at.length; n++) if (at[n] === undefined) throw new Error(`break ${SLOTS[n]} is missing from this package`);
  return at;
}
/* ---- the commit marker: near the app's end, the CRC-32 of all that follows the boot stub. The stub checks it at every
 * start and boots nothing that doesn't match, so an app with a byte changed needs a new one (tessera/tools/fm1pkg_make.py
 * commit(); tessera/firmware/stub/stub_core.h). Offsets in app.bin. ---- */
const STUB_LEN = 0xEE0, MARK = 0x91FE0 - 0x4120, COMP = MARK + 20, APP_CRC = 0x4352;
const CRC32 = Uint32Array.from({ length: 256 }, (_, i) => { for (let k = 0; k < 8; k++) i = i & 1 ? (i >>> 1) ^ 0xEDB88320 : i >>> 1; return i >>> 0; });
function crc32(d) { let c = 0xFFFFFFFF; for (let i = 0; i < d.length; i++) c = (c >>> 8) ^ CRC32[(c ^ d[i]) & 0xFF]; return ~c >>> 0; }
const get32 = (b, o) => (b[o] | b[o + 1] << 8 | b[o + 2] << 16 | b[o + 3] << 24) >>> 0;
const put32 = (b, o, v) => { for (let i = 0; i < 4; i++) b[o + i] = v >>> (8 * i) & 0xFF; };
const hasStub = (app) => "CRSTUB".split("").every((c, i) => app[8 + i] === c.charCodeAt(0));
export function markerOk(app) {                      // would the boot stub start this app? (true too without a stub: nothing checks it)
  if (!hasStub(app)) return true;
  const len = get32(app, MARK + 8);
  return get32(app, MARK) === 0x4D425243 && get32(app, MARK + 4) === 1 && len > 0 && len % 4 === 0 && STUB_LEN + len <= MARK
    && get32(app, MARK + 16) === crc32(app.subarray(MARK, MARK + 16)) && get32(app, MARK + 12) === crc32(app.subarray(STUB_LEN, STUB_LEN + len));
}
export function commit(app) {                        // the marker made again, in place, and four bytes that keep the app's own CRC-16 what
  if (!hasStub(app)) return app;                     // it is in every build (so the directory and the stub's sector stay as they are)
  const len = get32(app, MARK + 8);
  if (get32(app, MARK) !== 0x4D425243 || !len || len % 4 || STUB_LEN + len > MARK) throw new Error("this package has no commit marker");
  put32(app, MARK + 12, crc32(app.subarray(STUB_LEN, STUB_LEN + len)));
  put32(app, MARK + 16, crc32(app.subarray(MARK, MARK + 16)));
  put32(app, COMP, 0);
  let need = crc16(app) ^ APP_CRC, v = 0;            // the CRC is linear: 16 equations in 32 bits, solved by elimination
  const rows = [], tail = new Uint8Array(app.length - COMP);
  for (let k = 0; k < 32; k++) {
    tail.fill(0, 0, 4); put32(tail, 0, 2 ** k);
    let e = crc16(tail), m = 2 ** k;
    for (const [pe, pm] of rows) if ((e ^ pe) < e) { e ^= pe; m = (m ^ pm) >>> 0; }
    if (e) { rows.push([e, m]); rows.sort((a, b) => b[0] - a[0]); }
  }
  for (const [pe, pm] of rows) if ((need ^ pe) < need) { need ^= pe; v = (v ^ pm) >>> 0; }
  put32(app, COMP, v);
  if (need || crc16(app) !== APP_CRC || !markerOk(app)) throw new Error("the package's commit marker couldn't be made");
  return app;
}
export function boots(fwsc) {                        // a whole package: would the FM-1 start it?
  const pkg = new Package(fwsc);
  return markerOk(pkg.dec.subarray(pkg.appOff, pkg.appOff + pkg.app.size));
}
// a Rinse .fwsc with your breaks in the built-in ones' places: a new, checked package. blocks: [A's, B's, C's], null
// where the built-in one stays (or one block: A's)
export function bakeIn(fwsc, blocks) {
  if (blocks instanceof Uint8Array) blocks = [blocks];
  const pkg = new Package(fwsc), app = pkg.dec.slice(pkg.appOff, pkg.appOff + pkg.app.size), at = findIn(app);
  const put = blocks.map((b, n) => {
    if (!b) return null;
    readBlock(b);
    if (at[n] === undefined) throw new Error(`this build has no place for break ${SLOTS[n]}`);
    const c = b.slice(); c[O_SLOT] = n; app.set(c, at[n]); return c;
  });
  pkg.setApp(commit(app));
  const out = pkg.serialize(), back = new Package(out);
  const a = back.dec.subarray(back.appOff, back.appOff + back.app.size), now = findIn(a);
  put.forEach((c, n) => { if (c) for (let i = 0; i < SIZE; i++) if (a[now[n] + i] !== c[i]) throw new Error("the break didn't go into the package intact"); });
  if (!markerOk(a)) throw new Error("the FM-1 wouldn't start this package");
  return out;
}
export function breaksIn(fwsc) {                     // the breaks a package carries now: three, or one
  const pkg = new Package(fwsc), app = pkg.dec.subarray(pkg.appOff, pkg.appOff + pkg.app.size);
  return findIn(app).map((o) => readBlock(app.slice(o, o + SIZE)));
}
/* ---- between the pages: your breaks for A, B and C, kept for this tab ---- */
const keyOf = (n) => "rinse-break" + (n ? "-" + SLOTS[n].toLowerCase() : "");
export function keep(n, block) {                     // block null: the built-in one again
  if (!block) { sessionStorage.removeItem(keyOf(n)); return; }
  let s = ""; for (let i = 0; i < block.length; i += 0x8000) s += String.fromCharCode(...block.subarray(i, i + 0x8000));
  sessionStorage.setItem(keyOf(n), btoa(s));
}
export function kept(n) {
  const s = sessionStorage.getItem(keyOf(n));
  if (!s) return null;
  const b = Uint8Array.from(atob(s), (c) => c.charCodeAt(0)); readBlock(b); return b;
}
