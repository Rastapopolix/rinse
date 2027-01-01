// SPDX-License-Identifier: GPL-3.0-only
// Rinse's break editor: a recording -> a loop of one or two bars -> 16 slices (each from its marker to the next,
// stretched or squeezed to an eighth) -> the block the firmware reads (../rinsebreak.js), heard here, tried in the
// simulator, or handed to the install page. All of it in this tab: nothing is uploaded.
import { SLOTS, keep, kept, makeBlock, readBlock, unmu, SLICES, SLICE, N, RATE, KINDS } from "../rinsebreak.js";
import { analyse, findLoop, kindsAt } from "./loopfind.js";
import { match } from "./loudness.js";
import { sendBreak, installedAgain, keepBreak, forgetBreak, playing as onIt, withRinse, PROJECT } from "../sendbreak.js";

const $ = (id) => document.getElementById(id);
const say = (s) => { $("status").textContent = s; };
const INK = "#FFD020", PINK = "#FF58B0", HOT = "#F0F0F0", SOFT = "#A8A8A8", DIM = "#5A4A10", GRID = "#1E1E1E";
let ac = null;                                   // the AudioContext, made on the first click (browsers want a gesture)
const audio = () => (ac ||= new AudioContext());
let src = null, srcRate = 44100, smooth = null, fname = "";
let view = [0, 1], marks = [], kinds = new Array(16).fill(2), block = null, playing = null, playT0 = 0, sliceNow = -1;
const bars = () => Number($("bars").value), S = () => bars() * 8;
const loopLen = () => marks[S()] - marks[0];

/* ---- opening ---- */
async function open(file) {
  say(`Opening ${file.name}...`);
  try {
    const buf = await audio().decodeAudioData(await file.arrayBuffer());
    srcRate = buf.sampleRate;
    src = new Float32Array(buf.length);
    for (let c = 0; c < buf.numberOfChannels; c++) { const d = buf.getChannelData(c); for (let i = 0; i < d.length; i++) src[i] += d[i] / buf.numberOfChannels; }
    smooth = lowpass(src, srcRate, 10000);
    fname = file.name;
    $("name").value = file.name.replace(/\.[^.]+$/, "").toUpperCase().replace(/[^ -Z]/g, " ").replace(/ +/g, " ").trim().slice(0, 11) || "MY BREAK";
    $("work").hidden = false;
    stop(); peaks(); an = analyse(src, srcRate);
    const found = guessLoop({ either: true });
    say(`${file.name}: ${(src.length / srcRate).toFixed(2)} s at ${srcRate} Hz. ${found}`);
    rebuild(); draw();
  } catch (e) { say(`${file.name}: this browser can't read it (${e.message}). Try a WAV.`); }
}
$("file").addEventListener("change", () => $("file").files[0] && open($("file").files[0]));
const drop = $("drop");
drop.addEventListener("dragover", (e) => { e.preventDefault(); drop.classList.add("over"); });
drop.addEventListener("dragleave", () => drop.classList.remove("over"));
drop.addEventListener("drop", (e) => { e.preventDefault(); drop.classList.remove("over"); if (e.dataTransfer.files[0]) open(e.dataTransfer.files[0]); });

/* a windowed-sinc low-pass (Blackman, 63 taps) before the slices are read at 22.05 kHz, so nothing folds back */
function lowpass(x, rate, f) {
  const n = 63, h = new Float32Array(n), fc = Math.min(0.49, f / rate);
  let sum = 0;
  for (let i = 0; i < n; i++) {
    const m = i - (n - 1) / 2, w = 0.42 - 0.5 * Math.cos(2 * Math.PI * i / (n - 1)) + 0.08 * Math.cos(4 * Math.PI * i / (n - 1));
    h[i] = (m === 0 ? 2 * fc : Math.sin(2 * Math.PI * fc * m) / (Math.PI * m)) * w; sum += h[i];
  }
  const y = new Float32Array(x.length);
  for (let i = 0; i < x.length; i++) {
    let a = 0;
    for (let k = 0; k < n; k++) { const j = i + k - 31; if (j >= 0 && j < x.length) a += x[j] * h[k]; }
    y[i] = a / sum;
  }
  return y;
}

/* ---- the loop: found in the recording (loopfind.js), at the tempo typed if there is one ---- */
let an = null, placed = false;                       // the recording's analysis; has a handle been dragged?
const hits = () => an.hits;
function setLoop(l) {
  own = false;
  $("bars").value = String(l.bars);
  marks = [l.from, l.to]; even(); snap(); guessKinds(); loopTo();
  const len = src.length / srcRate, d = l.to - l.from;   // the picture: the loop, with some of what's around it
  view = l.whole || d > len * 0.5 ? [0, len] : [Math.max(0, l.from - d * 0.25), Math.min(len, l.to + d * 0.25)];
}
const tell = (l) => l.whole ? `The whole file is the loop: ${l.bars === 1 ? "one bar" : "two bars"} at ${l.bpm.toFixed(1)} BPM.`
  : `Found ${l.bars === 1 ? "one bar" : "two bars"} at ${l.bpm.toFixed(1)} BPM, ${l.from.toFixed(2)} to ${l.to.toFixed(2)} s.`;
const WRONG = "Wrong tempo? Type the right one in TEMPO, or drag it up or down.";
function guessLoop(o = {}) {                         // -> what it found, in words
  placed = false;
  const l = findLoop(an, { bars: bars(), ...o });
  if (l) {
    setLoop(l);
    const all = Math.round((an.end - (an.hits.length ? an.hits[0].t : 0)) * l.bpm / 240);
    return `${all > l.bars ? `About ${all} bars. ` : ""}${tell(l)} ${WRONG}`;
  }
  const a = an.hits.length ? Math.max(0, an.hits[0].t - 0.004) : 0;
  setLoop({ from: a, to: Math.max(a + 0.2, an.end), bars: bars(), whole: true });
  return "No loop found in it: drag the white handles to one or two bars.";
}
function even() {
  const a = marks[0], b = marks[marks.length - 1], n = S();
  marks = new Array(n + 1).fill(0).map((_, k) => a + (b - a) * k / n);
}
function snap() {                                    // each inner marker to the nearest hit within a third of a slice
  even();
  const h = hits(), w = loopLen() / S();
  for (let k = 1; k < S(); k++) {
    let best = null;
    for (const x of h) if (Math.abs(x.t - 0.004 - marks[k]) < w * 0.34 && (!best || Math.abs(x.t - marks[k]) < Math.abs(best.t - marks[k]))) best = x;
    if (best) marks[k] = Math.max(marks[k - 1] + w * 0.3, best.t - 0.004);
  }
}

/* ---- what each slice starts with ---- */
function guessKinds() {
  const n = S(), k8 = kindsAt(an, marks.slice(0, n));
  for (let k = 0; k < 16; k++) kinds[k] = k8[k % n];
  drawKinds();
}
function drawKinds() {
  const box = $("kinds"); box.textContent = "";
  for (let k = 0; k < 16; k++) {
    const b = document.createElement("button");
    b.type = "button"; b.dataset.k = kinds[k]; b.textContent = "KSH"[kinds[k]];
    b.title = `Slice ${k + 1}: ${KINDS[kinds[k]]}. Click to change.`; b.setAttribute("aria-label", b.title);
    if (k === sliceNow) b.classList.add("now");
    b.addEventListener("click", () => {
      own = true; kinds[k] = (kinds[k] + 1) % 3;
      if (bars() === 1) kinds[(k + 8) % 16] = kinds[k];
      drawKinds(); rebuild();
    });
    box.appendChild(b);
  }
}

/* ---- the picture: a ruler with the loop's brace on top, the recording and the slices under it, all of the file above ---- */
const cv = $("wave"), g = cv.getContext("2d"), ov = $("over"), og = ov.getContext("2d");
const RULER = 48, PK = 128;                          // the ruler's height, in the canvas's own pixels; samples a stored peak
const fileLen = () => src.length / srcRate;
const tx = (t) => (t - view[0]) / (view[1] - view[0]) * cv.width, xt = (x) => view[0] + x / cv.width * (view[1] - view[0]);
let pk = null;                                       // the lowest and highest of every PK samples: long files draw as fast as short
function peaks() {
  const n = Math.ceil(src.length / PK); pk = { lo: new Float32Array(n), hi: new Float32Array(n) };
  for (let i = 0; i < src.length; i++) { const k = i / PK | 0, v = src[i]; if (v < pk.lo[k]) pk.lo[k] = v; if (v > pk.hi[k]) pk.hi[k] = v; }
}
function span(t0, t1) {                              // the lowest and highest sample from t0 to t1
  let i0 = Math.max(0, Math.floor(t0 * srcRate)), i1 = Math.min(src.length, Math.max(i0 + 1, Math.floor(t1 * srcRate))), lo = 0, hi = 0;
  if (i1 - i0 > 4 * PK) { for (let k = i0 / PK | 0; k < i1 / PK; k++) { if (pk.lo[k] < lo) lo = pk.lo[k]; if (pk.hi[k] > hi) hi = pk.hi[k]; } }
  else for (let i = i0; i < i1; i++) { if (src[i] < lo) lo = src[i]; if (src[i] > hi) hi = src[i]; }
  return [lo, hi];
}
function setView(a, b) {                             // look from a to b s, kept inside the file
  const len = fileLen(), w = Math.min(len, Math.max(0.05, b - a));
  a = Math.max(0, Math.min(len - w, a)); view = [a, a + w]; draw();
}
const zoom = (k, t = (view[0] + view[1]) / 2) => setView(t - (t - view[0]) * k, t + (view[1] - t) * k);
const pan = (d) => setView(view[0] + d, view[1] + d);
const toLoop = () => { const d = loopLen() * 0.08; setView(marks[0] - d, marks[S()] + d); };
const playhead = () => !playing ? -1 : playing.what === "src" ? Math.min(playing.to, playing.from + audio().currentTime - playT0) : playing.what === "loop" ? playing.pos : -1;
function tri(x, y, d) { g.beginPath(); g.moveTo(x, y - 12); g.lineTo(x + d * 16, y); g.lineTo(x, y + 12); g.fill(); }
function draw() {
  if (!src || !pk) return;
  const W = cv.width, H = cv.height, mid = (H + RULER) / 2, amp = (H - RULER) / 2 * 0.95, xa = tx(marks[0]), xb = tx(marks[S()]);
  g.fillStyle = "#0A0A0A"; g.fillRect(0, 0, W, H);
  g.fillStyle = "#16130A"; g.fillRect(xa, RULER, xb - xa, H);
  g.fillStyle = GRID; g.fillRect(0, RULER, W, 2); g.fillRect(0, mid, W, 1);
  for (let x = 0; x < W; x++) {                      // min and max a column
    const t = xt(x), [lo, hi] = span(t, xt(x + 1));
    g.fillStyle = t >= marks[0] && t < marks[S()] ? INK : DIM;
    g.fillRect(x, mid - hi * amp, 1, Math.max(1, (hi - lo) * amp));
  }
  g.font = '22px "Tessera Mono", monospace'; g.textAlign = "left";
  const secs = view[1] - view[0], step = [0.05, 0.1, 0.25, 0.5, 1, 2, 5, 10, 30, 60, 120, 300].find((s) => secs / s <= 14) || 600;
  g.fillStyle = "#6A6A6A";                           // the time, along the ruler
  for (let k = Math.ceil(view[0] / step); k * step <= view[1]; k++) {
    const x = Math.round(tx(k * step)); g.fillRect(x, RULER - 14, 2, 14);
    g.fillText(`${(k * step).toFixed(step < 0.1 || step === 0.25 ? 2 : step < 1 ? 1 : 0)}`, x + 6, RULER - 5);
  }
  for (let k = 0; k <= S(); k++) {
    const x = Math.round(tx(marks[k])), end = k === 0 || k === S();
    g.fillStyle = end ? HOT : (kinds[k % 16] === 1 ? PINK : INK);
    g.fillRect(x - (end ? 2 : 1), RULER, end ? 4 : 2, H);
    if (k < S()) { g.fillStyle = kinds[k % 16] === 1 ? PINK : INK; g.fillText(String(k + 1), x + 6, RULER + 26); }
  }
  const ba = Math.max(0, xa), bb = Math.min(W, xb);  // the brace: drag it to move the loop, its ends to size it
  if (bb > ba) { g.fillStyle = drag === "move" ? HOT : INK; g.fillRect(ba, 4, bb - ba, 18); }
  g.fillStyle = HOT;
  for (const x of [xa, xb]) if (x >= -2 && x <= W + 2) g.fillRect(Math.max(0, Math.min(W - 20, x === xa ? x - 2 : x - 18)), 0, 20, 30);
  // an end that is out of sight has a tab at that edge: click it to go there
  edgeTabs().forEach((e) => { g.fillStyle = HOT; g.fillRect(e.x, H / 2 - 32, 44, 64 + 24); g.fillStyle = "#0A0A0A"; tri(e.x + (e.d < 0 ? 30 : 14), H / 2 + 12, e.d); });
  const p = playhead(); if (p >= view[0] && p <= view[1]) { g.fillStyle = HOT; g.fillRect(tx(p), RULER, 2, H); }
  drawOver();
}
function edgeTabs() {                                // [{k: which end, d: which way, x}]
  const out = [], W = cv.width;
  for (const k of [0, S()]) { const x = tx(marks[k]); if (x < -2) out.push({ k, d: -1, x: 0 }); else if (x > W + 2) out.push({ k, d: 1, x: W - 44 }); }
  return out.filter((e, i) => !out.some((o, j) => j < i && o.x === e.x));   // (both the same way: one tab)
}
function drawOver() {                                // all of the recording: the loop in it, and what the picture below shows
  const W = ov.width, H = ov.height, len = fileLen(), X = (t) => t / len * W;
  og.fillStyle = "#0A0A0A"; og.fillRect(0, 0, W, H);
  og.fillStyle = "#262626"; og.fillRect(X(view[0]), 0, X(view[1] - view[0]), H);
  for (let x = 0; x < W; x++) {
    const t = x / W * len, [lo, hi] = span(t, (x + 1) / W * len);
    og.fillStyle = t >= marks[0] && t < marks[S()] ? INK : DIM;
    og.fillRect(x, H / 2 - hi * H * 0.45, 1, Math.max(1, (hi - lo) * H * 0.45));
  }
  og.strokeStyle = HOT; og.lineWidth = 3; og.strokeRect(X(view[0]) + 1.5, 1.5, Math.max(6, X(view[1] - view[0]) - 3), H - 3);
}

/* ---- moving the loop: from the brace, its ends, the keys and the buttons ---- */
let drag = null, grab = null, own = false;           // what's held; what it was then; slices or letters set by hand (left alone)
function place(a, b, done = true) {                  // the loop from a to b s: the slices keep their places in it, then find their hits
  const n = S(), a0 = marks[0], b0 = marks[n], len = fileLen();
  if (b - a > len || b - a < 0.2) return false;
  if (a < 0) { b -= a; a = 0; } if (b > len) { a -= b - len; b = len; }
  marks = marks.map((m) => a + (m - a0) / (b0 - a0) * (b - a)); marks[0] = a; marks[n] = b;
  placed = true; loopTo(); showTempo();
  if (done) settle();
  return true;
}
function settle() { if (!own) { snap(); guessKinds(); } rebuild(); draw(); }
function see() {                                     // bring the loop into sight if it left it
  const w = view[1] - view[0], a = marks[0], b = marks[S()];
  if (b - a > w) { if (a < view[0] || a > view[1]) setView(a - w * 0.05, a + w * 0.95); }
  else if (a < view[0]) pan(a - view[0] - w * 0.05); else if (b > view[1]) pan(b - view[1] + w * 0.05);
}
const nudge = (d) => { place(...clampMove(marks[0] + d)); see(); };
function clampMove(a) { const l = loopLen(); a = Math.max(0, Math.min(fileLen() - l, a)); return [a, a + l]; }
function size(k) { if (place(marks[0], marks[0] + loopLen() * k)) see(); else say(k > 1 ? "Twice the loop is longer than the recording." : "The loop can't be shorter."); }
const k2 = () => cv.width / cv.clientWidth;
function toHit(t, free) {                            // a hit close by pulls the handle to it (not with Alt held)
  const w = 8 * k2() / cv.width * (view[1] - view[0]);
  let b = null; if (!free) for (const h of hits()) { const d = Math.abs(h.t - 0.004 - t); if (d < w && (!b || d < b.d)) b = { d, t: Math.max(0, h.t - 0.004) }; }
  return b ? b.t : t;
}
function what(x, y) {                                // what is under the pointer
  const r = 12 * k2(), n = S(), xa = tx(marks[0]), xb = tx(marks[n]), top = y < RULER;
  const da = Math.abs(xa - x), db = Math.abs(xb - x);
  if (!top) for (const e of edgeTabs()) if (x >= e.x && x <= e.x + 44 && Math.abs(y - cv.height / 2 - 12) < 48) return { go: e.k };
  if (Math.min(da, db) < r) return { mark: da < db ? 0 : n };
  if (top) return x > xa && x < xb ? { move: true } : { ruler: true };
  let best = -1, d = r;
  for (let k = 1; k < n; k++) { const e = Math.abs(tx(marks[k]) - x); if (e < d) { d = e; best = k; } }
  return best > 0 ? { mark: best } : {};
}
const cxOf = (e) => (e.clientX - cv.getBoundingClientRect().left) * cv.width / cv.clientWidth;
const cyOf = (e) => (e.clientY - cv.getBoundingClientRect().top) * cv.height / cv.clientHeight;
cv.addEventListener("pointerdown", (e) => {
  if (!src || e.button > 1) return;
  const x = cxOf(e), w = e.button === 1 ? { ruler: true } : what(x, cyOf(e));
  if (e.button === 1) e.preventDefault();
  if (w.go !== undefined) { const s = view[1] - view[0], at = marks[w.go], f = w.go ? 0.85 : 0.15; setView(at - s * f, at + s * (1 - f)); return; }
  if (w.mark !== undefined || w.move || w.ruler) {
    drag = w.mark !== undefined ? w.mark : w.move ? "move" : "ruler";
    grab = { x, t: xt(x), a: marks[0], view: [...view], cx: e.clientX, cy: e.clientY, moved: false };
    cv.setPointerCapture(e.pointerId); draw(); return;
  }
  drag = "body"; grab = { x, t: xt(x), view: [...view], cx: e.clientX, cy: e.clientY, moved: false };   // drag: scroll; click: hear it
  cv.setPointerCapture(e.pointerId);
});
function hear(t) { for (let k = 0; k < S(); k++) if (t >= marks[k] && t < marks[k + 1]) { audSrc(marks[k], marks[k + 1]); return; } }
let last = null;
function dragTo(e) {
  const x = cxOf(e), n = S(), t = Math.max(0, Math.min(fileLen(), xt(x)));
  if (drag === "ruler") {                            // sideways scrolls, up and down zooms
    const [a, b] = grab.view, k = Math.pow(2, (grab.cy - e.clientY) / 60), w = Math.min(fileLen(), Math.max(0.05, (b - a) * k));
    const a1 = grab.t - x / cv.width * w; setView(a1, a1 + w);
  } else if (drag === "body") {
    const [a, b] = grab.view, a1 = grab.t - x / cv.width * (b - a); setView(a1, a1 + b - a);
  } else if (drag === "move") place(...clampMove(toHit(grab.a + xt(x) - grab.t, e.altKey)), false);
  else if (drag === 0) place(Math.min(toHit(t, e.altKey), marks[n] - 0.2), marks[n], false);
  else if (drag === n) place(marks[0], Math.max(toHit(t, e.altKey), marks[0] + 0.2), false);
  else { own = true; marks[drag] = Math.max(marks[drag - 1] + 0.01, Math.min(marks[drag + 1] - 0.01, t)); }
  draw();
}
cv.addEventListener("pointermove", (e) => {
  if (!src) return;
  if (drag === null) { const w = what(cxOf(e), cyOf(e)); cv.style.cursor = w.mark !== undefined ? "ew-resize" : w.move ? "grab" : w.go !== undefined ? "pointer" : w.ruler ? "all-scroll" : "crosshair"; return; }
  if (!grab.moved && Math.hypot(e.clientX - grab.cx, e.clientY - grab.cy) < 3) return;
  if (drag === "move" || drag === "body") cv.style.cursor = "grabbing";
  if (!grab.moved) { grab.moved = true; last = e; if (drag !== "ruler" && drag !== "body") requestAnimationFrame(edge); }
  last = e; dragTo(e);
});
function edge() {                                    // held past an edge: the picture scrolls along
  if (drag === null || !last) return;
  const x = cxOf(last), w = view[1] - view[0], d = x < 0 ? x : x > cv.width ? x - cv.width : 0;
  if (d) { pan(Math.max(-1, Math.min(1, d / 300)) * w * 0.03); dragTo(last); }
  requestAnimationFrame(edge);
}
function drop1(e) { if (drag === null) return; const d = drag, m = grab.moved, t = grab.t; drag = last = grab = null; if (d === "body" && !m && e.type === "pointerup") { hear(t); return; } if (m && d !== "ruler" && d !== "body") { if (typeof d === "number" && d > 0 && d < S()) rebuild(); else settle(); } draw(); }
cv.addEventListener("pointerup", drop1); cv.addEventListener("pointercancel", drop1);
cv.addEventListener("dblclick", (e) => { if (src && cyOf(e) < RULER) toLoop(); });
cv.addEventListener("wheel", (e) => {                // the wheel zooms; with Shift, or sideways, it scrolls
  if (!src) return;
  e.preventDefault();
  const side = Math.abs(e.deltaX) > Math.abs(e.deltaY) ? e.deltaX : e.shiftKey ? e.deltaY : 0;
  if (side) pan(side / cv.clientWidth * (view[1] - view[0])); else zoom(Math.pow(1.0022, Math.max(-150, Math.min(150, e.deltaY))), xt(cxOf(e)));
}, { passive: false });
cv.addEventListener("keydown", (e) => {              // as Live's loop brace has them
  if (!src) return;
  const c = e.ctrlKey || e.metaKey, l = loopLen(), one = e.shiftKey ? 0.001 : l / S();
  const f = { ArrowLeft: () => nudge(-one), ArrowRight: () => nudge(one), ArrowUp: () => c ? size(2) : nudge(l), ArrowDown: () => c ? size(0.5) : nudge(-l),
    " ": () => $("loopit").click(), "+": () => zoom(0.7), "=": () => zoom(0.7), "-": () => zoom(1.4), z: toLoop, Z: toLoop }[e.key];
  if (f && !(c && !e.key.startsWith("Arrow"))) { e.preventDefault(); f(); }
});
let ovHeld = null;                                   // the overview: drag its window, or click elsewhere to go there
const ovT = (e) => (e.clientX - ov.getBoundingClientRect().left) / ov.clientWidth * fileLen();
ov.addEventListener("pointerdown", (e) => {
  if (!src) return;
  const t = ovT(e), w = view[1] - view[0];
  if (t < view[0] || t > view[1]) setView(t - w / 2, t + w / 2);
  ovHeld = t - view[0]; ov.setPointerCapture(e.pointerId);
});
ov.addEventListener("pointermove", (e) => { if (ovHeld !== null) { const w = view[1] - view[0], a = ovT(e) - ovHeld; setView(a, a + w); } });
for (const n of ["pointerup", "pointercancel"]) ov.addEventListener(n, () => { ovHeld = null; });
$("zoomout").addEventListener("click", () => setView(0, fileLen()));
$("zoomloop").addEventListener("click", toLoop);
$("half").addEventListener("click", () => size(0.5));
$("twice").addEventListener("click", () => size(2));
$("back").addEventListener("click", () => nudge(-loopLen()));
$("fwd").addEventListener("click", () => nudge(loopLen()));
$("prev").addEventListener("click", () => nudge(-loopLen() / (bars() * 4)));
$("next").addEventListener("click", () => nudge(loopLen() / (bars() * 4)));
$("snap").addEventListener("click", () => { own = false; snap(); guessKinds(); rebuild(); draw(); say("Each slice moved to the nearest hit."); });
$("even").addEventListener("click", () => { own = true; even(); rebuild(); draw(); });
$("guess").addEventListener("click", () => { const s = guessLoop(); rebuild(); draw(); say(s); });
$("bars").addEventListener("change", () => {
  const a = marks[0], b = marks[marks.length - 1], n = bars(), was = (3 - n) * 240 / (b - a);   // the other length's tempo
  const l = findLoop(an, { bars: n, bpm: was, from: placed ? a : null });
  if (l && was >= 40 && was <= 300) { setLoop(l); say(tell(l)); } else { marks = [a, b]; even(); snap(); guessKinds(); }
  rebuild(); draw();
});
$("bpm").addEventListener("change", () => {          // a tempo typed: from the start handle if it was placed, else the best loop at it
  const v = Number($("bpm").value.replace(",", "."));
  if (!src) return;
  if (v.toFixed(1) === (bars() * 240 / loopLen()).toFixed(1)) { showTempo(); return; }   // (as it is already: dragged, or by the arrows)
  if (!(v >= 40 && v <= 300)) { say("A tempo is 40 to 300 BPM."); showTempo(); return; }
  const l = findLoop(an, { bars: bars(), bpm: v, from: placed ? marks[0] : null });
  if (!l) { say(`${bars() === 1 ? "One bar" : "Two bars"} at ${v} BPM won't fit${placed ? " after the start handle" : " in this recording"}.`); showTempo(); return; }
  setLoop(l); rebuild(); draw();
  say(placed ? `The loop ends ${l.to.toFixed(2)} s, for ${v} BPM from your start.` : tell(l));
});
/* TEMPO dragged, as in Live: up is faster, Shift finer; the start stays and the end moves, heard at once in LOOP IT. A click types. */
function tempoTo(v, done) {                          // -> the tempo it could have: the loop can't end after the recording
  const a = marks[0], n = bars() * 240, len = fileLen();
  v = Math.max(40, Math.min(300, v));
  if (a + n / v > len) v = Math.min(300, n / (len - a));
  place(a, Math.min(len, a + n / v), done);
  const b = marks[S()], w = view[1] - view[0];
  if (b > view[1]) setView(view[0], Math.min(len, b + w * 0.03));   // (the end stays in sight)
  draw();
  if (done) say(`${$("bpm").value} BPM: the loop ends ${b.toFixed(2)} s, from the same start.`);
  return v;
}
let pull = null;
const tempoOf = () => bars() * 240 / loopLen();
$("bpm").addEventListener("mousedown", (e) => e.preventDefault());   // (no text selected by a drag)
$("bpm").addEventListener("pointerdown", (e) => {
  if (!src || e.button) return;
  pull = { y: e.clientY, bpm: tempoOf(), moved: false }; $("bpm").setPointerCapture(e.pointerId);
});
$("bpm").addEventListener("pointermove", (e) => {
  if (!pull || (!pull.moved && Math.abs(e.clientY - pull.y) < 3)) return;
  if (!pull.moved) { pull.moved = true; pull.y = e.clientY; showTempo(); $("bpm").blur(); }
  pull.bpm = tempoTo(pull.bpm + (pull.y - e.clientY) * (e.shiftKey ? 0.025 : 0.25), false); pull.y = e.clientY;
});
for (const n of ["pointerup", "pointercancel"]) $("bpm").addEventListener(n, () => {
  const p = pull; pull = null;
  if (p && p.moved) tempoTo(p.bpm, true); else if (p && n === "pointerup") { $("bpm").focus(); $("bpm").select(); }
});
$("bpm").addEventListener("keydown", (e) => {
  const d = { ArrowUp: 1, ArrowDown: -1 }[e.key];
  if (!d || !src) return;
  e.preventDefault(); tempoTo(tempoOf() + d * (e.shiftKey ? 0.1 : 1), true);
});
$("name").addEventListener("input", () => rebuild());
$("gain").addEventListener("change", () => rebuild());
function showTempo() { const bpm = bars() * 4 * 60 / loopLen(); $("bpm").value = bpm.toFixed(1); return bpm; }

/* ---- the block: each slice from its marker to the next, read at 22.05 kHz into 4,864 samples ---- */
let rebuildT = 0;
function rebuild() { clearTimeout(rebuildT); rebuildT = setTimeout(make, 120); showTempo(); }
function make() {
  if (!src) return;
  const n = S(), out = new Float32Array(N);
  for (let k = 0; k < SLICES; k++) {
    const a = marks[k % n] * srcRate, b = marks[k % n + 1] * srcRate;
    for (let j = 0; j < SLICE; j++) {
      const p = a + (b - a) * j / SLICE, i = Math.floor(p), f = p - i;
      out[k * SLICE + j] = (smooth[i] || 0) * (1 - f) + (smooth[i + 1] || 0) * f;
    }
  }
  let peak = 0; for (const v of out) peak = Math.max(peak, Math.abs(v));
  const how = $("gain").value, m = how === "match" ? match(out, RATE) : { gain: how === "norm" && peak > 0 ? 0.97 / peak : 1, short: 0 }, k = m.gain;
  const pcm = Int16Array.from(out, (v) => Math.max(-32768, Math.min(32767, Math.round(v * k * 32767))));
  block = makeBlock({ pcm, name: $("name").value, bpm: showTempo(), kinds });
  const r = readBlock(block);
  const stretch = (SLICE / RATE) / (loopLen() / n) ;
  $("info").textContent = `${r.name} · ${r.bpm} BPM · 16 slices of ${SLICE} samples at 22.05 kHz, as 8-bit and 4-bit` +
    (Math.abs(stretch - 1) > 0.002 ? ` · played at ${r.bpm} BPM it sounds as recorded; at 170, ${(170 / r.bpm * 100).toFixed(0)} % the speed` : "") +
    (peak > 0.999 && how === "keep" ? " · it clips: choose MATCHED" : "") +
    (m.short >= 1 ? ` · its hits are so sharp that it stays ${m.short.toFixed(0)} dB quieter than the built-in breaks` : "") +
    (stretch < 0.5 || stretch > 2.5 ? " · THAT'S NO TEMPO FOR A BREAK: is the loop really " + (bars() === 1 ? "one bar" : "two bars") + "?" : "");
  drawSeen(); places();
  if (playing && playing.what === "blk") playBlock(true);
}

/* ---- the block as Rinse holds it, drawn as the FM-1's bars do: six a slice, the snares pink ---- */
const sv = $("seen"), sg = sv.getContext("2d");
function drawSeen() {
  sg.fillStyle = "#000"; sg.fillRect(0, 0, sv.width, sv.height);
  if (!block) return;
  const r = readBlock(block), w = sv.width / 16;
  for (let s = 0; s < 16; s++) for (let b = 0; b < 6; b++) {
    const h = Math.max(2, Math.round(r.ring[s * 6 + b] / 255 * 44));
    const lit = s === sliceNow;
    sg.fillStyle = r.kinds[s] === 1 ? (lit ? "#FFB0DA" : PINK) : r.kinds[s] === 0 ? (lit ? HOT : INK) : (lit ? HOT : "#B89418");
    sg.fillRect(s * w + 2 + b * 3, 50 - h, 2, h);
  }
  sg.fillStyle = "#333"; for (let s = 1; s < 16; s++) sg.fillRect(s * w, 4, 1, 52);
  sg.font = '8px "Tessera Mono", monospace'; sg.textAlign = "center";
  for (let s = 0; s < 16; s++) { sg.fillStyle = r.kinds[s] === 1 ? PINK : r.kinds[s] === 0 ? INK : SOFT; sg.fillText("KSH"[r.kinds[s]], s * w + w / 2, 59); }
}

/* ---- listening ---- */
function stop() { if (playing) { try { playing.node.stop(); } catch (_) {} playing = null; } sliceNow = -1; $("play").textContent = "PLAY STRAIGHT"; $("loopit").textContent = "LOOP IT"; drawSeen(); drawKinds(); draw(); }
function audSrc(a, b) {
  stop();
  const ctx = audio(), n = Math.max(1, Math.floor((b - a) * srcRate)), buf = ctx.createBuffer(1, n, srcRate);
  buf.copyToChannel(src.subarray(Math.floor(a * srcRate), Math.floor(a * srcRate) + n), 0);
  const node = ctx.createBufferSource(); node.buffer = buf; node.connect(ctx.destination); node.start();
  playing = { node, what: "src", from: a, to: b }; playT0 = ctx.currentTime;
  node.onended = () => { if (playing && playing.node === node) stop(); };
  const tick = () => { if (playing && playing.node === node) { draw(); requestAnimationFrame(tick); } }; tick();
}
function loopTo() {                                  // the recording is looping: the new ends count at once
  if (!playing || playing.what !== "loop") return;
  playing.node.loopStart = marks[0]; playing.node.loopEnd = marks[S()];
}
$("loopit").addEventListener("click", () => {        // the recording itself, round and round between the handles
  if (playing && playing.what === "loop") { stop(); return; }
  stop();
  const ctx = audio(), buf = ctx.createBuffer(1, src.length, srcRate); buf.copyToChannel(src, 0);
  const node = ctx.createBufferSource(); node.buffer = buf; node.loop = true; node.connect(ctx.destination);
  playing = { node, what: "loop", pos: marks[0] }; playT0 = ctx.currentTime; loopTo(); node.start(0, marks[0]);
  $("loopit").textContent = "STOP";
  const tick = () => {
    if (!playing || playing.node !== node) return;
    const now = ctx.currentTime, a = marks[0], b = marks[S()];
    playing.pos += now - playT0; playT0 = now;
    if (playing.pos >= b) playing.pos = a + (playing.pos - b) % (b - a);
    draw(); requestAnimationFrame(tick);
  };
  tick();
});
function playBlock(again) {
  const ctx = audio(), at = again && playing ? (ctx.currentTime - playT0) % (N / RATE) : 0;
  if (playing) { try { playing.node.stop(); } catch (_) {} }
  const r = readBlock(block), buf = ctx.createBuffer(1, N, RATE), d = buf.getChannelData(0);
  for (let i = 0; i < N; i++) d[i] = unmu(r.mu[i]) / 32768;    // (8-bit, as the FM-1 has it)
  const node = ctx.createBufferSource(); node.buffer = buf; node.loop = true; node.connect(ctx.destination); node.start(0, at);
  playing = { node, what: "blk" }; playT0 = ctx.currentTime - at;
  $("play").textContent = "STOP"; $("loopit").textContent = "LOOP IT";
  const tick = () => {
    if (!playing || playing.node !== node) return;
    const s = Math.floor(((ctx.currentTime - playT0) % (N / RATE)) / (SLICE / RATE));
    if (s !== sliceNow) { sliceNow = s; drawSeen(); drawKinds(); }
    requestAnimationFrame(tick);
  };
  tick();
}
function playSlice(s) {                              // one slice as Rinse holds it, at PLAY STRAIGHT's speed
  if (!block) return;
  stop();
  const ctx = audio(), mu = readBlock(block).mu, buf = ctx.createBuffer(1, SLICE, RATE), d = buf.getChannelData(0);
  for (let i = 0; i < SLICE; i++) d[i] = unmu(mu[s * SLICE + i]) / 32768;
  const node = ctx.createBufferSource(); node.buffer = buf; node.connect(ctx.destination); node.start();
  playing = { node, what: "one" }; sliceNow = s; drawSeen(); drawKinds();
  node.onended = () => { if (playing && playing.node === node) stop(); };
}
let seenAt = 0, seenHeld = -1;                       // click a slice, slide across them, or the arrow keys and Space
const seenOf = (e) => { const r = sv.getBoundingClientRect(); return Math.max(0, Math.min(15, Math.floor((e.clientX - r.left) / r.width * 16))); };
sv.addEventListener("pointerdown", (e) => { if (e.button) return; seenAt = seenHeld = seenOf(e); sv.setPointerCapture(e.pointerId); playSlice(seenAt); });
sv.addEventListener("pointermove", (e) => { if (seenHeld >= 0 && seenOf(e) !== seenHeld) { seenAt = seenHeld = seenOf(e); playSlice(seenAt); } });
for (const n of ["pointerup", "pointercancel"]) sv.addEventListener(n, () => { seenHeld = -1; });
sv.addEventListener("keydown", (e) => {
  const d = { ArrowLeft: 15, ArrowRight: 1, " ": 0 }[e.key];
  if (d === undefined || e.ctrlKey || e.metaKey || e.altKey) return;
  e.preventDefault(); seenAt = (seenAt + d) % 16; playSlice(seenAt);
});
$("play").addEventListener("click", () => { if (playing && playing.what === "blk") stop(); else if (block) playBlock(false); });

/* ---- onward: the simulator, the install page, a file ---- */
/* the three places as the install page will have them (this tab's storage), always on the page */
const BUILT = ["136", "160", "90"], from = [null, null, null];   // from: the recording each was put there from, if it was in this visit
const alike = (a, b) => a && b && a.length === b.length && a.every((v, i) => v === b[i]);
let sending = false;                                 // a break is on its way to the FM-1
let leaving = false;                                 // told once that the break above isn't in a place
function places() {
  const box = $("places"); box.textContent = "";
  [...SLOTS].forEach((c, n) => {
    let b = null; try { b = kept(n); } catch (_) {}
    const row = document.createElement("div"), l = document.createElement("b"), t = document.createElement("div"), go = document.createElement("div");
    const nm = document.createElement("span"), sm = document.createElement("small"), here = alike(b, block);
    l.textContent = c; row.className = b ? "mine" : ""; nm.className = "name"; go.className = "do";
    if (b) { const r = readBlock(b); nm.textContent = `${r.name || "MY BREAK"} · ${r.bpm} BPM`; }
    else nm.textContent = `The built-in one · ${BUILT[n]} BPM`;
    sm.textContent = here ? "Yours: the break above" : b && block && from[n] === src ? "Yours: the break above, before your last changes" : b ? "Yours" : "";
    t.append(nm, sm);
    const button = (word, off, f) => { const e = document.createElement("button"); e.type = "button"; e.className = "btn small"; e.textContent = word; e.disabled = off; e.setAttribute("aria-label", `${word}: break ${c}`); e.addEventListener("click", f); go.append(e); };
    /* (first, so that it doesn't come up under the pointer that just pressed PUT IT HERE) */
    if (b) button("BUILT-IN", false, () => { keep(n, null); from[n] = null; places(); say(`Break ${c} is the built-in one again.`); });
    button(here ? "IT'S HERE" : "PUT IT HERE", !block || here, () => {
      try { keep(n, block); } catch (e) { say(`This browser wouldn't keep the break for the next page (${e.message}). Save a copy, and pick the file there.`); return; }
      from[n] = src; places(); say(`${readBlock(block).name} is break ${c}. Open another recording for the next place, or go to install.`);
    });
    if (b) button("SEND", sending, () => sendTo(n));
    row.append(l, t, go); box.append(row);
  });
  $("save").disabled = !block; $("undo").disabled = $("hold").disabled = sending; leaving = false;
}
/* to an FM-1 that runs Rinse, over USB, played at once (../sendbreak.js) */
async function onFm1(job) {
  if (sending) return;
  sending = true; places(); say("Looking for the FM-1...");
  try { say(await withRinse(job)); } catch (e) { say(e.message); }
  sending = false; places();
}
const sendTo = (n) => onFm1(async (link) => {
  const b = kept(n), name = readBlock(b).name || "MY BREAK";
  let was = -1;
  await sendBreak(link, n, b, (p) => { const now = Math.floor(p * 100); if (now !== was) { was = now; say(`Sending ${name} to ${SLOTS[n]}: ${now} %`); } });
  return `${name} is break ${SLOTS[n]} on the FM-1 now, until you switch it off or press KEEP WHAT I SENT.${n ? ` Not hearing it? Turn ${SLOTS[n]} up on Rinse's BREAKS page (SEL).` : ""}`;
});
const list = (a) => a.map((n) => SLOTS[n]).join(" and ").replace(/ and (?=.* and )/g, ", ");
$("hold").addEventListener("click", () => onFm1(async (link) => {
  const now = await onIt(link), todo = [0, 1, 2].filter((n) => now[n].sent && !now[n].same), done = [];
  if (!todo.length) return now.some((p) => p.same) ? `Kept already: ${list([0, 1, 2].filter((n) => now[n].same))}. SEND another to change one.` : "Nothing you sent is on the FM-1. SEND a break first.";
  for (const n of todo) {
    say(`Keeping ${now[n].name} as break ${SLOTS[n]}. Leave the FM-1 on...`);
    try {
      if (await keepBreak(link, n, (who) => confirm(who === 1
        ? `Tessera or Melodee has saved something on this FM-1 where break ${SLOTS[n]} would be kept: in Tessera it is project ${PROJECT[n]}.\n\nKeeping the break erases it for good. If you want it, press Cancel and back it up first.\n\nErase it and keep the break?`
        : `Another firmware's data, or what is left of it, is on this FM-1 where break ${SLOTS[n]} would be kept. It may be a Tessera project ${PROJECT[n]}.\n\nErase it and keep the break?`))) done.push(n);
    } catch (e) { throw new Error(`${done.length ? `Kept ${list(done)}. ` : ""}${e.message}`); }
  }
  const not = todo.filter((n) => !done.includes(n));
  return `${done.length ? `Kept on the FM-1: ${list(done)}. ` : ""}${not.length ? `Not kept: ${list(not)}. Nothing there was changed.` : ""}`.trim();
}));
$("undo").addEventListener("click", () => onFm1(async (link) => {
  const now = await onIt(link), kept = [0, 1, 2].filter((n) => now[n].kept);
  if (kept.length && !confirm(`Kept on this FM-1: ${list(kept)}. Take what was kept off it for good, and play the breaks it was installed with?`)) return "Nothing was changed.";
  for (const n of [0, 1, 2]) if (now[n].kept) await forgetBreak(link, n); else if (now[n].sent) await installedAgain(link, n);
  return "The FM-1 plays the breaks it was installed with again.";
}));
addEventListener("beforeunload", (e) => { if (sending) { e.preventDefault(); e.returnValue = ""; } });
places(); addEventListener("pageshow", places);
$("sim").addEventListener("click", () => {           // the break above, as A, whatever is in the places
  if (!block) return;
  let s = ""; for (let i = 0; i < block.length; i += 0x8000) s += String.fromCharCode(...block.subarray(i, i + 0x8000));
  try { sessionStorage.setItem("rinse-try", btoa(s)); } catch (e) { say(`This browser wouldn't keep the break for the simulator (${e.message}).`); return; }
  stop(); open2("../sim/?break=1");
});
$("inst").addEventListener("click", () => {
  if (block && !leaving && ![0, 1, 2].some((n) => { try { return alike(kept(n), block); } catch (_) { return false; } })) {
    leaving = true; say("The break above isn't in a place yet, or has changed since. PUT IT HERE beside A, B or C first, or press GO TO INSTALL again to go without it."); return;
  }
  stop(); location.href = "../install/";
});
function open2(u) { const w = window.open(u, "_blank"); if (!w) location.href = u; }
$("save").addEventListener("click", () => {
  if (!block) return;
  const a = document.createElement("a"), name = (readBlock(block).name || "break").toLowerCase().replace(/[^a-z0-9]+/g, "-").replace(/^-|-$/g, "") || "break";
  a.href = URL.createObjectURL(new Blob([block], { type: "application/octet-stream" }));
  a.download = `${name}.rinse`; a.click(); setTimeout(() => URL.revokeObjectURL(a.href), 2000);
  say(`Downloaded ${name}.rinse, a copy to keep. To install it now, PUT IT HERE beside A, B or C.`);
});
document.fonts.ready.then(() => { draw(); drawSeen(); });
addEventListener("resize", draw);
