// SPDX-License-Identifier: GPL-3.0-only
// Finding the loop in a recording of drums: its hits, its tempo, and the one or two bars that make the best break (a
// kick on the one, snares on two and four, no hole in it). No browser needed: web/loop_test.mjs runs it in Node.

export const SLOW = 65, FAST = 190;                  // the tempos looked for, when none is given
const HOP = 0.005;                                   // s a frame

/* ---- the hits: where the sound jumps (a peak of the rise in loudness, 40 ms apart at least) ---- */
export function findHits(x, rate) {
  const hop = Math.round(rate * HOP), n = Math.floor(x.length / hop), flux = new Float32Array(n);
  let prev = 0;
  for (let f = 0; f < n; f++) {
    let s = 0;
    for (let i = f * hop; i < (f + 1) * hop; i++) { const d = x[i] - (i ? x[i - 1] : 0); s += d * d + x[i] * x[i] * 0.3; }
    const e = Math.log1p(1000 * s / hop);
    flux[f] = Math.max(0, e - prev); prev = e;
  }
  let mean = 0; for (const v of flux) mean += v; mean /= n || 1;
  let sd = 0; for (const v of flux) sd += (v - mean) ** 2; sd = Math.sqrt(sd / (n || 1));
  const out = [], gap = Math.round(0.04 / HOP);
  for (let f = 0; f < n; f++) {
    if (flux[f] > mean + 1.2 * sd && flux[f] >= (flux[f - 1] || 0) && flux[f] >= (flux[f + 1] || 0)) {
      if (out.length && f - out[out.length - 1].f < gap) { if (flux[f] > out[out.length - 1].v) out[out.length - 1] = { f, v: flux[f] }; }
      else out.push({ f, v: flux[f] });
    }
  }
  return out.map((o) => ({ t: (o.f * hop) / rate, v: o.v }));
}

/* ---- how much each band rises at each frame: kick, snare's body, snare's noise, hats (1 = a loud hit) ---- */
function band(x, rate, lo, hi) {                     // a second-order high-pass, then a low-pass, then the loudness a frame
  const co = (f, high) => {
    const w = 2 * Math.PI * Math.min(f, rate * 0.45) / rate, c = Math.cos(w), al = Math.sin(w) / Math.SQRT2, a0 = 1 + al;
    const b = high ? (1 + c) / 2 : (1 - c) / 2;
    return [b / a0, (high ? -2 : 2) * b / a0, b / a0, -2 * c / a0, (1 - al) / a0];
  };
  const p = co(lo, true), q = co(hi, false), hop = Math.round(rate * HOP), n = Math.floor(x.length / hop), e = new Float32Array(n);
  let a1 = 0, a2 = 0, b1 = 0, b2 = 0;
  for (let f = 0; f < n; f++) {
    let s = 0;
    for (let i = f * hop; i < (f + 1) * hop; i++) {
      const u = p[0] * x[i] + a1; a1 = p[1] * x[i] - p[3] * u + a2; a2 = p[2] * x[i] - p[4] * u;
      const v = q[0] * u + b1; b1 = q[1] * u - q[3] * v + b2; b2 = q[2] * u - q[4] * v;
      s += v * v;
    }
    e[f] = Math.sqrt(s / hop);
  }
  const m = e.map((v, f) => (v + (e[f - 1] || 0) + (e[f + 1] || 0)) / 3), r = m.map((v, f) => Math.max(0, v - (m[f - 4] || 0)));
  const top = Float32Array.from(r).sort()[Math.floor(n * 0.995)] || 1;
  return r.map((v) => Math.min(1.2, v / top));
}
export function analyse(x, rate) {
  const K = band(x, rate, 40, 110), B = band(x, rate, 180, 450), W = band(x, rate, 1500, 5000), H = band(x, rate, 7000, 10500);
  const all = K.map((v, f) => v + B[f] + W[f] + H[f]);
  let end = x.length - 1;
  while (end > 0 && Math.abs(x[end]) < 0.003) end--;
  return { hits: findHits(x, rate), K, B, W, all, end: Math.min(x.length, end + 1) / rate, len: x.length / rate, fps: rate / Math.round(rate * HOP) };
}

/* ---- the tempos worth trying: the hits against themselves, a beat, two, a bar and two bars later ---- */
export function tempos(a, slow = SLOW, fast = FAST) {
  const n = a.all.length;
  let mean = 0; for (const v of a.all) mean += v; mean /= n || 1;
  const o = a.all.map((v) => v - mean), top = Math.min(n - 1, Math.ceil(8 * 60 / slow * a.fps) + 2), ac = new Float32Array(top + 1);
  for (let l = 0; l <= top; l++) { let s = 0; for (let i = l; i < n; i++) s += o[i] * o[i - l]; ac[l] = s; }
  const at = (l) => { const i = Math.floor(l); return i + 1 <= top ? ac[i] + (ac[i + 1] - ac[i]) * (l - i) : 0; };
  const c = [];
  for (let b = slow; b <= fast; b += 0.25) {
    let s = 0; for (const k of [1, 2, 4, 8]) s += at(k * 60 / b * a.fps) / (ac[0] || 1);
    c.push({ bpm: b, v: s });
  }
  const pk = c.filter((p, i) => (!i || p.v >= c[i - 1].v) && (i === c.length - 1 || p.v > c[i + 1].v)).sort((p, q) => q.v - p.v), out = [];
  for (const p of pk) if (out.every((q) => Math.abs(q.bpm / p.bpm - 1) > 0.02)) out.push(p);
  return out.slice(0, 8);
}

/* ---- the best loop: {from, to, bpm, bars, whole} or null. bpm: a tempo known already; from: a start chosen already;
   either: a file that is a loop already may be one bar or two, whatever bars says ---- */
export function findLoop(a, { bars = 2, bpm = 0, from = null, either = false } = {}) {
  const first = a.hits.length ? Math.max(0, a.hits[0].t - 0.004) : 0;
  const peak = (e, t) => { const f = Math.round(t * a.fps); let m = 0; for (let i = f - 2; i <= f + 4; i++) if (e[i] > m) m = e[i]; return m; };
  const near = (t, w) => { let b = null; for (const h of a.hits) if (Math.abs(h.t - 0.004 - t) <= w && (!b || Math.abs(h.t - 0.004 - t) < Math.abs(b.t - 0.004 - t))) b = h; return b; };
  // the end from the start: a hit there if there is one, else as the tempo has it
  const close = (s, len) => { const h = near(s + len, len * 0.01); return h ? h.t - 0.004 : s + len; };
  const done = (s, e, n, whole = false) => ({ from: s, to: e, bpm: n * 240 / (e - s), bars: n, whole });

  if (from !== null && bpm) { const len = bars * 240 / bpm; return from + len <= a.len + 0.02 ? done(from, Math.min(a.len, from + len), bars) : null; }

  const cand = bpm ? [{ bpm, v: 1 }] : tempos(a), best = cand.length ? cand[0].v : 0;
  if (!cand.length) return null;

  // how well the bars from s (a beat every p s) make a break
  const score = (s, p, n) => {
    let kick = 0, snare = 0, off = 0, even = 0;
    for (let b = 0; b < n; b++) {
      const t = s + b * 4 * p;
      kick += peak(a.K, t) / n;
      for (const k of [1, 3]) snare += (peak(a.B, t + k * p) + peak(a.W, t + k * p)) / 2 / (2 * n);
      for (const k of [0, 2]) off += peak(a.W, t + k * p) / (2 * n);
    }
    for (let k = 0; k < n * 8; k++) even += Math.min(1, peak(a.all, s + k * p / 2)) / (n * 8);
    return kick + 2 * snare + even - 0.8 * off;
  };
  let top = null;
  for (const c of cand) {
    const p = 60 / c.bpm, len = bars * 4 * p, slack = 0.03;
    for (const h of a.hits) {
      const s = Math.max(0, h.t - 0.004);
      if (s + len > a.len + slack) break;
      const e = Math.min(a.len, close(s, len)), q = (e - s) / (bars * 4);
      const v = score(s, q, bars) + (bpm ? 0 : 1.5 * c.v / (best || 1) - 0.8 * Math.abs(Math.log2(c.bpm / 115)));
      if (!top || v > top.v) top = { v, s, e, bpm: c.bpm };
    }
  }
  // a file cut to its loop already (to its last sample, or with some quiet round it): keep all of it
  let all = null;
  for (const [s, e] of [[0, a.len], [first, a.len], [first, a.end]]) for (const n of either ? [bars, 3 - bars] : [bars]) {
    const w = n * 240 / (e - s), c = cand.slice(0, 4).find((d) => Math.abs(w / d.bpm - 1) < 0.03);
    if (!c || (s === 0 && first > 0.03)) continue;
    if (!bpm && top && Math.abs(top.bpm / w / 2 - 1) < 0.03) continue;   // (twice as many bars as that, at twice the tempo)
    const v = score(s, (e - s) / (n * 4), n) + c.v / (best || 1);
    if (!all || v > all.v + 0.05) all = { v, s, e, n };
  }
  if (all) return done(all.s, all.e, all.n, true);
  return top ? done(top.s, top.e, bars) : null;
}

/* ---- what starts at each of these times: 0 kick, 1 snare, 2 hat or ghost (rinsebreak.js KINDS) ---- */
export function kindsAt(a, times) {
  const peak = (e, t) => { const f = Math.round(t * a.fps); let m = 0; for (let i = Math.max(0, f - 2); i <= f + 5; i++) if (e[i] > m) m = e[i]; return m; };
  return times.map((t) => {
    const k = peak(a.K, t), s = (peak(a.B, t) + peak(a.W, t)) / 2;
    return s > 0.7 && s > k ? 1 : k > 0.45 ? 0 : 2;
  });
}
