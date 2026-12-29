// SPDX-License-Identifier: GPL-3.0-only
// The break editor's MATCHED (docs/editor/loudness.js): the measure against the standard's own sine, the target against
// the three built-in breaks, and breaks of any level coming out alike.   node web/loud_test.mjs
import { readFileSync } from "node:fs";
import { loudness, match, TARGET, TOP } from "../docs/editor/loudness.js";
import { makeBlock, readBlock, unmu, N, RATE, SLICE } from "../docs/rinsebreak.js";
let fails = 0, checks = 0;
const ok = (c, what) => { checks++; if (!c) { fails++; console.log("FAIL", what); } };
for (const rate of [48000, 22050]) {                 // (BS.1770: a full-scale 997 Hz sine in one channel is -3.01)
  const l = loudness(Float32Array.from({ length: rate * 2 }, (_, i) => Math.sin(2 * Math.PI * 997 * i / rate)), rate);
  ok(Math.abs(l + 3.01) < 0.1, `a sine at ${rate} Hz: ${l.toFixed(2)}`);
}
ok(loudness(new Float32Array(N), RATE) === -Infinity && match(new Float32Array(N), RATE).gain === 1, "silence is left alone");
const h = readFileSync("dsp/break_data.h", "utf8"), built = ["RINSE_BREAK =", "RINSE_BREAK_B =", "RINSE_BREAK_C ="].map((s) => {
  const g = [...h.slice(h.indexOf(s)).matchAll(/\{([\d,\s]+)\}/g)][2][1].split(",").map((v) => v.trim()).filter(Boolean).map(Number);
  ok(g.length === N, `${s} its 8-bit samples`); return Float32Array.from(g, (u) => unmu(u) / 32768);
});
const ls = built.map((x) => loudness(x, RATE)), mid = (Math.max(...ls) + Math.min(...ls)) / 2;
console.log(`built in: ${ls.map((l) => l.toFixed(1)).join(", ")} LUFS; the target ${TARGET}`);
ok(Math.abs(mid - TARGET) < 0.3, `the target is the middle of them (${mid.toFixed(2)})`);
const heard = (x) => { const m = match(x, RATE), b = makeBlock({ pcm: Int16Array.from(x, (v) => Math.round(v * m.gain * 32767)) }); return { m, l: loudness(Float32Array.from(readBlock(b).mu, (u) => unmu(u) / 32768), RATE) }; };
for (const x of built) for (const g of [1, 0.5, 0.05]) { const { m, l } = heard(x.map((v) => v * g)); ok(Math.abs(l - TARGET + m.short) < 0.2 && m.short < 3, `a break at ${g}: ${l.toFixed(2)}, short ${m.short.toFixed(1)}`); }
const spiky = Float32Array.from({ length: N }, (_, i) => Math.sin(i / 3) * Math.exp(-(i % SLICE) / 60)), s = heard(spiky);
let top = 0; for (const v of spiky) top = Math.max(top, Math.abs(v * s.m.gain));
ok(top <= TOP + 1e-6 && s.m.short > 3 && Math.abs(s.l - TARGET + s.m.short) < 0.3, `a spiky one stops at its peak and says how far under (${s.m.short.toFixed(1)} dB)`);
console.log(`loud_test: ${checks} checks, ${fails} failed`);
process.exit(fails ? 1 : 0);
