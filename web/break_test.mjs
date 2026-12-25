// SPDX-License-Identifier: GPL-3.0-only
// The browser's break (docs/rinsebreak.js) against the firmware's: the built-in break encoded here must give the
// bytes tools/make_break.py wrote into dsp/break_data.h, and a block baked into a package must come out whole.
//   python3 tools/make_break.py --wav build && node web/break_test.mjs [a .fwsc to bake into]
import { readFileSync } from "node:fs";
import * as RB from "../docs/rinsebreak.js";
import { Package } from "../docs/install/fm1pkg.js";
let fails = 0, checks = 0;
const ok = (c, what) => { checks++; if (!c) { fails++; console.log("FAIL", what); } };
const h = readFileSync("dsp/break_data.h", "utf8");
const body = h.slice(h.indexOf("RINSE_BREAK = {"));
const groups = [...body.matchAll(/\{([\d,\s]+)\}/g)].map((m) => m[1].split(",").map((v) => v.trim()).filter(Boolean).map(Number));
const [cls, ring, mu, ad] = groups;
ok(cls.length === 16 && ring.length === 96 && mu.length === RB.N && ad.length === RB.AD_N, "the header's four tables");
const wav = readFileSync("build/break_src.wav"), pcm = new Int16Array(wav.buffer.slice(wav.byteOffset + 44, wav.byteOffset + 44 + RB.N * 2));
const b = RB.makeBlock({ pcm, name: "built in", bpm: 136, kinds: cls });
const blk = RB.readBlock(b);
ok(blk.name === "BUILT IN" && blk.bpm === 136, "name and tempo");
ok(blk.kinds.every((v, i) => v === cls[i]), "the slices' kinds");
let mud = 0; for (let i = 0; i < RB.N; i++) mud += b[144 + i] !== mu[i];
ok(mud === 0, `8-bit: ${mud} bytes differ`);
let add = 0; for (let i = 0; i < RB.AD_N; i++) add += b[144 + RB.N + i] !== ad[i];
ok(add === 0, `4-bit: ${add} bytes differ`);
let rd = 0; for (let i = 0; i < 96; i++) rd = Math.max(rd, Math.abs(blk.ring[i] - ring[i]));
ok(rd <= 1, `the ring: at most 1 off (${rd})`);
ok(RB.SIZE === 117648, "the block's size, as the C struct's");
// baking in: a package with a stand-in block in its app (the real one comes from CI's build)
const f = process.argv[2] || "tessera/releases/melodee-tess.fwsc";
const raw = new Uint8Array(readFileSync(f)), pkg = new Package(raw);
const app = pkg.dec.slice(pkg.appOff, pkg.appOff + pkg.app.size);
const at = 200000;
if (process.argv[2] === undefined) { const old = b.slice(); old[20] = 0x41; app.set(old, at); pkg.setApp(app); }
const withOld = process.argv[2] === undefined ? pkg.serialize() : raw;
const mine = RB.makeBlock({ pcm: pcm.map((s) => s >> 1), name: "half", bpm: 170, kinds: cls.map(() => 1) });
const baked = RB.bakeIn(withOld, mine), back = RB.builtIn(baked);
ok(back.name === "HALF" && back.bpm === 170 && back.kinds.every((v) => v === 1), "baked in: the new break is the package's");
ok(new Package(baked).product === new Package(withOld).product, "the package's identity kept");
const a0 = new Package(withOld), a1 = new Package(baked);
const x0 = a0.dec.subarray(a0.appOff, a0.appOff + a0.app.size), x1 = a1.dec.subarray(a1.appOff, a1.appOff + a1.app.size);
let diff = 0, first = -1, last = -1; for (let i = 0; i < x0.length; i++) if (x0[i] !== x1[i]) { diff++; if (first < 0) first = i; last = i; }
ok(diff > 0 && last - first < RB.SIZE, `only the block changed (${diff} bytes, ${first}..${last})`);
console.log(`break_test: ${checks} checks, ${fails} failed`);
process.exit(fails ? 1 : 0);
