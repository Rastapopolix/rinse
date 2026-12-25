/* SPDX-License-Identifier: GPL-3.0-only
 * The install's picture: Rinse's logo (img/icon.svg, the power-on's: app/boot.c), its sixteen slices filled one after the
 * other from the middle out. 120 x 120 cells, a tone each: 0 clear, 1 the ink, 2 its dim, 3 hot. */
const FONT = { "%": [24, 25, 2, 4, 8, 19, 3], "0": [14, 17, 19, 21, 25, 17, 14], "1": [4, 12, 4, 4, 4, 4, 14], "2": [14, 17, 1, 2, 4, 8, 31], "3": [31, 2, 4, 2, 1, 17, 14], "4": [2, 6, 10, 18, 31, 2, 2], "5": [31, 16, 30, 1, 1, 17, 14], "6": [6, 8, 16, 30, 17, 17, 14], "7": [31, 1, 2, 4, 8, 8, 8], "8": [14, 17, 17, 14, 17, 17, 14], "9": [14, 17, 17, 15, 1, 2, 12], E: [31, 16, 16, 30, 16, 16, 31], I: [14, 4, 4, 4, 4, 4, 14], N: [17, 17, 25, 21, 19, 17, 17], O: [14, 17, 17, 17, 17, 17, 14], P: [30, 17, 17, 30, 16, 16, 16], R: [30, 17, 17, 30, 20, 18, 17], S: [15, 16, 16, 14, 1, 1, 30], T: [31, 4, 4, 4, 4, 4, 4] };
/* a slice's bands, in the logo's 32 units: a kick solid, a snare in three, a hat short; the third jumps out of line */
const BANDS = Array.from({ length: 16 }, (_, s) => ([4, 7, 9, 12].includes(s) ? [[4.6, 6.6], [8.1, 10.1], [11.6, 13.6]] : [0, 2, 10, 11].includes(s) ? [[4.6, 13.6]] : [[9.4, 13.6]]));
export const JUMPS = 2, OUT = 2;
/* pct: how much is written; jump: how far the third slice is out (0 .. OUT); stopped: the install failed there, blink its slice lit */
export function logo({ pct, jump = 0, stopped = false, blink = false, word = "" }) {
  const f = new Uint8Array(14400), at = (Math.min(100, pct) / 100) * 16, cur = Math.floor(at);
  for (let s = 0; s < 16; s++) {
    const mid = (s * Math.PI) / 8, o = s === JUMPS ? jump : 0, ox = o * Math.sin(mid), oy = -o * Math.cos(mid);
    for (let y = 0; y < 120; y++) for (let x = 0; x < 120; x++) {
      const u = (x + 0.5) / 3.75 - 16 - ox, v = (y + 0.5) / 3.75 - 16 - oy, r = Math.hypot(u, v);
      if (r < 4.6 || r > 13.6) continue;
      let a = Math.atan2(u, -v) - mid; a -= 2 * Math.PI * Math.round(a / (2 * Math.PI));
      if (Math.abs(a) > 0.1527 || !BANDS[s].some(([p, q]) => r >= p && r <= q)) continue;
      const done = s < cur ? 1 : s === cur ? at - cur : 0, q = (r - 4.6) / 9, dot = !(x % 3 || y % 3);
      f[y * 120 + x] = stopped ? (s < cur ? 2 : s === cur && blink ? 3 : dot ? 2 : 0) : q <= done ? (done < 1 && q > done - 0.1 ? 3 : 1) : dot ? 2 : 0;
    }
  }
  const x0 = 61 - word.length * 3;
  [...word].forEach((ch, n) => FONT[ch].forEach((r, j) => { for (let b = 0; b < 5; b++) if (r & (16 >> b)) f[(57 + j) * 120 + x0 + n * 6 + b] = stopped ? 3 : 1; }));
  return f;
}
/* onto a 120 x 120 canvas; inks: [the ink, its dim, hot], "#rrggbb" */
export function paint(c, f, inks) {
  const tone = [[0, 0, 0, 0], ...inks.map((h) => [1, 3, 5].map((i) => parseInt(h.slice(i, i + 2), 16)).concat(255))], im = c.createImageData(120, 120);
  f.forEach((t, i) => im.data.set(tone[t], i * 4));
  c.putImageData(im, 0, 0);
}
