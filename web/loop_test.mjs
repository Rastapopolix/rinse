// SPDX-License-Identifier: GPL-3.0-only
// The break editor's loop finder (docs/editor/loopfind.js) on drums made here: long takes at known tempos, a little
// loose as a drummer is, and files that are a loop already.   node web/loop_test.mjs
import { analyse, findLoop, kindsAt } from "../docs/editor/loopfind.js";
let fails = 0, checks = 0;
const ok = (c, what) => { checks++; if (!c) { fails++; console.log("FAIL", what); } };
const R = 44100;
let seed = 1;
const rnd = () => ((seed = (seed * 1103515245 + 12345) & 0x7fffffff) / 0x7fffffff) * 2 - 1;
function hit(x, t, kind, v) {
  const i0 = Math.round(t * R);
  let hp = 0;
  for (let i = 0; i < R * 0.2 && i0 + i < x.length; i++) {
    const s = i / R, n = rnd(), h = n - hp; hp = n;
    if (i0 + i < 0) continue;
    x[i0 + i] += v * (kind === "K" ? Math.sin(2 * Math.PI * (55 * s + 1.5 * (1 - Math.exp(-s * 40)))) * Math.exp(-s * 18)
      : kind === "S" ? (0.5 * Math.sin(2 * Math.PI * 210 * s) + 0.5 * n) * Math.exp(-s * 22) : 0.25 * h * Math.exp(-s * 70));
  }
}
const BEATS = { funk: { K: [0, 2, 10, 16, 18, 26], S: [4, 12, 20, 28], g: [7, 9, 15, 23, 25] },
  plain: { K: [0, 10, 16, 26], S: [4, 12, 20, 28], g: [] } };
function take(bpm, bars, beat, lead, loose) {        // -> samples: `lead` s of quiet, then the bars
  const s16 = 15 / bpm, x = new Float32Array(Math.round((lead + bars * 16 * s16) * R)), b = BEATS[beat];
  for (let k = 0; k < bars * 16; k++) {
    const t = lead + k * s16 + (k ? rnd() * loose : 0), q = k % 32;
    if (k % 2 === 0) hit(x, t, "H", 0.6);
    if (b.K.includes(q)) hit(x, t, "K", 0.8);
    if (b.S.includes(q)) hit(x, t, "S", 0.8);
    if (b.g.includes(q)) hit(x, t, "S", 0.15);
  }
  return x;
}
for (const beat of ["funk", "plain"]) for (const bpm of [85, 98, 112, 131, 140, 165]) {
  const what = `${beat} at ${bpm}`, lead = 0.7, bar = 240 / bpm, a = analyse(take(bpm, 16, beat, lead, 0.008), R);
  const onBar = (l) => { const p = (l.from - lead) / bar; return Math.abs(p - Math.round(p)) * bar < 0.03; };
  const l = findLoop(a);
  ok(l && Math.abs(l.bpm / bpm - 1) < 0.02, `${what}: the tempo (${l && l.bpm.toFixed(1)})`);
  ok(l && onBar(l), `${what}: starts on a one (${l && ((l.from - lead) / bar).toFixed(2)} bars in)`);
  const t = findLoop(a, { bpm });
  ok(t && Math.abs(t.bpm / bpm - 1) < 0.02 && onBar(t), `${what}: told the tempo`);
  const o = findLoop(a, { bpm, bars: 1 });
  ok(o && o.bars === 1 && Math.abs(o.to - o.from - bar) < 0.03, `${what}: one bar`);
  const f = findLoop(a, { bpm, from: lead + bar });
  ok(f && f.from === lead + bar && Math.abs(f.bpm - bpm) < 0.01, `${what}: from a start given`);
  const four = findLoop(analyse(take(bpm, 4, beat, 0, 0.004), R), { either: true });
  ok(four && !four.whole && four.bars === 2 && Math.abs(four.bpm / bpm - 1) < 0.02, `${what}: two bars of a file of four (${four && [four.whole, four.bpm.toFixed(1)]})`);
  const b = BEATS[beat], want = [...Array(16).keys()].map((k) => b.S.includes(2 * k) ? 1 : b.K.includes(2 * k) ? 0 : 2);
  const got = kindsAt(a, want.map((_, k) => lead + 2 * bar + k * bar / 8));
  ok(String(got) === String(want), `${what}: kicks, snares, hats (${got} for ${want})`);
  for (const n of [1, 2]) {                          // (one slow bar is as well two at twice the tempo)
    const w = findLoop(analyse(take(bpm, n, beat, 0, 0.004), R), { either: true });
    ok(w && w.whole && Math.abs(w.bpm / bpm / (w.bars / n) - 1) < 0.04 && (w.bars === n || bpm < 90), `${what}: a file of ${n} bar(s) kept whole (${w && [w.whole, w.bars, w.bpm.toFixed(1)]})`);
  }
}
ok(findLoop(analyse(new Float32Array(R * 3), R)) === null, "silence: nothing found");
ok(findLoop(analyse(take(120, 1, "plain", 0, 0), R), { bpm: 60 }) === null, "too short for the tempo given");
console.log(`loop_test: ${checks} checks, ${fails} failed`);
process.exit(fails ? 1 : 0);
