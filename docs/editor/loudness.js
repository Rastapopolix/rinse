// SPDX-License-Identifier: GPL-3.0-only
// How loud a break is to the ear (ITU-R BS.1770: K-weighted, in blocks of 0.4 s, the quiet ones left out), measured
// round the loop; and the gain that makes it as loud as the breaks made for Rinse.
export const TARGET = -10.0;                         // LUFS: the middle of the built-in three (web/loud_test.mjs measures them)
export const TOP = 0.97;                             // no peak above this: there is no limiter, so a very spiky break stays quieter

function biquad(x, [b0, b1, b2, a1, a2]) {           // twice round, the second kept: a loop has no beginning
  const y = new Float64Array(x.length);
  let x1 = 0, x2 = 0, y1 = 0, y2 = 0;
  for (let r = 0; r < 2; r++) for (let i = 0; i < x.length; i++) {
    const v = b0 * x[i] + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
    x2 = x1; x1 = x[i]; y2 = y1; y1 = v; y[i] = v;
  }
  return y;
}
function weights(rate) {                             // the standard's two filters, at any rate: a high shelf, then a high-pass
  let k = Math.tan(Math.PI * 1681.974450955533 / rate), q = 0.7071752369554196;
  const vh = Math.pow(10, 3.999843853973347 / 20), vb = Math.pow(vh, 0.4996667741545416), a = 1 + k / q + k * k;
  const shelf = [(vh + vb * k / q + k * k) / a, 2 * (k * k - vh) / a, (vh - vb * k / q + k * k) / a, 2 * (k * k - 1) / a, (1 - k / q + k * k) / a];
  k = Math.tan(Math.PI * 38.13547087602444 / rate); q = 0.5003270373238773;
  const d = 1 + k / q + k * k;
  return [shelf, [1, -2, 1, 2 * (k * k - 1) / d, (1 - k / q + k * k) / d]];
}
export function loudness(x, rate) {                  // a mono loop, -1 .. 1 -> LUFS (-Infinity: silence)
  const [shelf, high] = weights(rate), y = biquad(biquad(x, shelf), high), n = y.length;
  const len = Math.min(n, Math.round(0.4 * rate)), hop = Math.max(1, len >> 2), p = [];
  for (let at = 0; at < n; at += hop) { let s = 0; for (let i = 0; i < len; i++) { const v = y[(at + i) % n]; s += v * v; } p.push(s / len); }
  const lufs = (v) => v > 0 ? -0.691 + 10 * Math.log10(v) : -Infinity, mean = (a) => a.length ? a.reduce((s, v) => s + v, 0) / a.length : 0;
  const heard = p.filter((v) => lufs(v) > -70), gate = lufs(mean(heard)) - 10;
  return lufs(mean(heard.filter((v) => lufs(v) > gate)));
}
export function match(x, rate) {                     // -> {gain, short: how many dB under the target its peaks keep it (0: matched)}
  let peak = 0; for (const v of x) peak = Math.max(peak, Math.abs(v));
  const l = loudness(x, rate);
  if (!peak || l === -Infinity) return { gain: 1, short: 0 };
  const want = Math.pow(10, (TARGET - l) / 20), gain = Math.min(want, TOP / peak);
  return { gain, short: 20 * Math.log10(want / gain) };
}
