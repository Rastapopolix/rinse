/* SPDX-License-Identifier: GPL-3.0-only
 * The project page's ring, playing: app/screen.c's draw_chop drawn cell for cell in the browser, the built-in break through
 * eight of the firmware's own chops (its first eight seeds, CHOP 9, ROLLS 8, GAPS 5), one a bar, at half speed so the
 * eye can follow. It starts as img/hero.png, which stays where there is no script or the reader wants less motion. A press
 * stops it. (Its first drawing is that picture, but for a few cells of the line that moves.) */
"use strict";
(function (root) {
const RING = [251, 221, 206, 180, 163, 129, 110, 85, 54, 212, 191, 173, 232, 223, 213, 204, 190, 172, 158, 129, 97, 145, 145, 126, 130, 110, 87, 161, 162, 146, 242, 220, 199, 175, 157, 124, 230, 221, 210, 201, 186, 169, 150, 119, 92, 130, 131, 117, 255, 220, 206, 179, 162, 127, 220, 203, 182, 166, 134, 108, 232, 222, 215, 207, 188, 172, 169, 150, 129, 168, 169, 153, 147, 120, 92, 154, 151, 137, 239, 213, 194, 168, 152, 114, 228, 221, 211, 220, 206, 183, 171, 146, 122, 191, 187, 174];
const CLS = "0212201200122012";                          /* a slice: 0 a kick, 1 a snare, 2 a hat */
const PLANS = [                                         /* a bar: each step's slice, its rolls, left out, reversed, and the bass's notes */
  ["0123486359a4bdef", "1111111311111114", "0000000100010100", "0000000000000000", "o.......o......."],
  ["0f23f56785ab7de7", "1111111111111131", "0000000010000000", "0000000000000000", "o..............."],
  ["0123f5e780abc96f", "1111111111111131", "0000000000010000", "0000000000000000", "o....o..o....o.."],
  ["03e3486499afcd6f", "1111111111111111", "0100000000000001", "0000000000000000", "o.......o....o.."],
  ["0123f56385ab4d6f", "1111111111111111", "0001000000011000", "0000000000000000", "o....o..o......."],
  ["0124486789abcdef", "1111114111111111", "0001100000000000", "0000000000100000", "o.......o......."],
  ["0163496b59abcdef", "1111112111111141", "0100000000000000", "0000000000000000", "o.......o......."],
  ["012f4567892bc52c", "1111111611111113", "0000110000000000", "0001000000000000", "o.............o."]];
const NIGHT = ["#ffd220", "#ac8910", "#ff59b4", "#f6f2f6"], DAY = ["#643c08", "#91754f", "#8c102e", "#222222"];   /* the break, its dim, the bass, what sounds now */
const FONT = {C: "0e11101010110e", H: "1111111f111111", O: "0e11111111110e", P: "1e11111e101010", 0: "0e11131519110e", 1: "040c040404040e", 2: "0e11010204081f", 3: "1f02040201110e", 4: "02060a121f0202", 5: "1f101e0101110e", 6: "0608101e11110e", 7: "1f010204080808", 8: "0e11110e11110e", 9: "0e11110f01020c", '-': "0000001f000000"};
const STEP_MS = 176, START = 15 + (3 + 231.5 / 256) / 4;   /* (START: hero.png's moment, in steps) */
const cells = [];                                       /* every cell of the rings: x, y, its angle (1024 a turn), its distance in quarters */
for (let y = -54; y <= 54; y++) for (let x = -54; x <= 54; x++) {
  const ax = Math.abs(x), ay = Math.abs(y), hi = Math.max(ax, ay), lo = Math.min(ax, ay), t = hi ? lo / hi : 0, d = Math.floor(4 * Math.sqrt(hi * hi + lo * lo) + 0.5);
  if (d < 84 || d > 208) continue;
  let a = Math.min(128, Math.floor(t * (0.999866 + t * t * (-0.3302995 + t * t * (0.180141 - t * t * (0.085159 - t * t * 0.0208351)))) * (256 / 1.5707963) + 0.5));
  if (ax > ay) a = 256 - a;
  if (y > 0) a = 512 - a;
  if (x < 0) a = (1024 - a) & 1023;
  cells.push([60 + x, 60 + y, a, d]);
}
function text(g, x, y, s, k) {
  for (const c of s) { for (let r = 0; r < 7; r++) { const b = parseInt(FONT[c].substr(2 * r, 2), 16); for (let i = 0; i < 5; i++) if (b & (16 >> i)) g.fillRect(x + i * k, y + r * k, k, k); } x += 6 * k; }
}
function draw(g, at, day) {
  const [ink, dim, bass, hot] = day ? DAY : NIGHT, [slice, rolls, gap, rev, line] = PLANS[Math.floor(at / 16) % PLANS.length], step = Math.floor(at) % 16;
  const head = +gap[step] ? 16 : parseInt(slice[step], 16), f = Math.floor((at % 1) * rolls[step] % 1 * 256), ph = (+rev[step] ? 255 - f : f) >> 2;
  g.clearRect(0, 0, 120, 120);
  for (const [x, y, a, d] of cells) {
    const sl = a >> 6, i = a & 63; let c = 0;
    if (d >= 112 && d < 196) {                          /* the slices, as they were recorded */
      const top = 128 + Math.floor(64 * RING[sl * 6 + (i * 6 >> 6)] / 255), k = CLS[sl];
      if (i < 4 || i >= 60) continue;
      if (sl === head) { const now = ph + 4 >= i && ph < i + 4; if (d < top || now) c = now ? hot : ink; }
      else if (d < top && (d < 118 || d >= top - 4 || k === "0" || (y & 1 && (k === "1" || !(x + y & 1))))) c = dim;
    } else if (d < 104 && d >= 88) {                   /* the chop: a step as it was (thin), another slice (thick), a roll (cut up), left out (nothing) */
      const now = sl === step, n = +rolls[sl];
      if (+gap[sl] || i < 6 || i >= 58 || (n > 1 && Math.floor((i - 6) * n * 2 / 52) & 1)) continue;
      if (now || parseInt(slice[sl], 16) !== sl || d < 94) c = now ? hot : ink;
    } else if (d >= 200 && d < 208) {                  /* the bass: its notes, each to the next or fading */
      let j = sl, n = 0;
      while (line[j] === "." && n < 15) { j = (j + 15) % 16; n++; }
      if (line[j] !== "." && n < 6 && !(!n && i < 6) && (n < 2 || (x + y & 1))) c = bass;
    }
    if (c) { g.fillStyle = c; g.fillRect(x, y, 1, 1); }
  }
  const s = head < 16 ? String(head + 1) : "-";
  g.fillStyle = dim; text(g, 49, 44, "CHOP", 1);
  g.fillStyle = ink; text(g, 61 - 6 * s.length, 53, s, 2);
}
root.rinseHero = {draw, START};
if (!root.document) return;
const img = document.querySelector(".hero img.screen");
if (matchMedia("(prefers-reduced-motion: reduce)").matches) return;
const c = document.createElement("canvas"), g = c.getContext("2d"), k = document.createElement("button");
let on = true, seen = true, last = 0, at = START, day = null;
c.width = c.height = 120; c.className = "pix"; k.type = "button"; k.className = "screen"; k.append(c); k.title = "Stop or start the break";
c.setAttribute("role", "img"); c.setAttribute("aria-label", img.alt);
const say = () => { k.setAttribute("aria-label", (on ? "Stop" : "Start") + " the break. " + img.alt); };
function frame(t) {
  const d = document.documentElement.classList.contains("day");
  if (on && last) at += Math.min(t - last, 100) / STEP_MS;
  if (on || d !== day) draw(g, at, day = d);
  last = t;
  if (seen) requestAnimationFrame(frame); else last = 0;
}
k.addEventListener("click", () => { on = !on; say(); });
new IntersectionObserver((e) => { const was = seen; seen = e[e.length - 1].isIntersecting; if (seen && !was) requestAnimationFrame(frame); }).observe(k);
say(); img.replaceWith(k); requestAnimationFrame(frame);
})(globalThis);
