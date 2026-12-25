// SPDX-License-Identifier: GPL-3.0-only
// Rinse's break editor: a recording -> a loop of one or two bars -> 16 slices (each from its marker to the next,
// stretched or squeezed to an eighth) -> the block the firmware reads (../rinsebreak.js), heard here, tried in the
// simulator, or handed to the install page. All of it in this tab: nothing is uploaded.
import { makeBlock, readBlock, unmu, SLICES, SLICE, N, RATE, KINDS } from "../rinsebreak.js";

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
    guessLoop(); snap(); guessKinds();
    view = [0, src.length / srcRate];
    say(`${file.name}: ${(src.length / srcRate).toFixed(2)} s at ${srcRate} Hz. Check the loop and the slices, then listen.`);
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

/* ---- the hits: where the sound jumps (an onset per peak of the rise in loudness, 40 ms apart at least) ---- */
let hitsCache = null;
function hits() {
  if (hitsCache) return hitsCache;
  const hop = Math.round(srcRate * 0.005), n = Math.floor(src.length / hop), e = new Float32Array(n), flux = new Float32Array(n);
  let prev = 0;
  for (let f = 0; f < n; f++) {
    let s = 0;
    for (let i = f * hop; i < (f + 1) * hop; i++) { const d = src[i] - (i ? src[i - 1] : 0); s += d * d + src[i] * src[i] * 0.3; }
    e[f] = Math.log1p(1000 * s / hop);
    flux[f] = Math.max(0, e[f] - prev); prev = e[f];
  }
  let mean = 0; for (const v of flux) mean += v; mean /= n || 1;
  let sd = 0; for (const v of flux) sd += (v - mean) ** 2; sd = Math.sqrt(sd / (n || 1));
  const out = [], gap = Math.round(0.04 / 0.005);
  for (let f = 1; f < n - 1; f++) {
    if (flux[f] > mean + 1.2 * sd && flux[f] >= flux[f - 1] && flux[f] >= flux[f + 1]) {
      if (out.length && f - out[out.length - 1].f < gap) { if (flux[f] > out[out.length - 1].v) out[out.length - 1] = { f, v: flux[f] }; }
      else out.push({ f, v: flux[f] });
    }
  }
  return (hitsCache = out.map((o) => ({ t: (o.f * hop) / srcRate, v: o.v })));
}
function guessLoop() {
  hitsCache = null;
  const h = hits(), end = trimEnd();
  const a = h.length ? Math.max(0, h[0].t - 0.004) : 0;
  marks = new Array(S() + 1).fill(0).map((_, k) => a + (end - a) * k / S());
}
function trimEnd() {                                 // the file's end, its trailing silence left out
  let i = src.length - 1;
  while (i > 0 && Math.abs(src[i]) < 0.003) i--;
  return Math.min(src.length, i + 1) / srcRate;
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

/* ---- what each slice starts with: its first 60 ms, low against high ---- */
function guessKinds() {
  const n = S(), e = [], lowR = [], highR = [];
  for (let k = 0; k < n; k++) {
    const i0 = Math.floor(marks[k] * srcRate), i1 = Math.min(src.length, i0 + Math.floor(0.06 * srcRate));
    let lo = 0, all = 0, hi = 0, l = 0, a = Math.exp(-2 * Math.PI * 150 / srcRate);
    for (let i = i0; i < i1; i++) { l = a * l + (1 - a) * src[i]; const d = src[i] - (i ? src[i - 1] : 0); lo += l * l; all += src[i] * src[i]; hi += d * d; }
    e.push(all); lowR.push(lo / (all || 1)); highR.push(hi / (all || 1));
  }
  const top = Math.max(...e) || 1;
  const k8 = [];
  for (let k = 0; k < n; k++) k8.push(lowR[k] > 0.42 && e[k] > 0.15 * top ? 0 : e[k] > 0.3 * top && highR[k] > 0.08 ? 1 : 2);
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
      kinds[k] = (kinds[k] + 1) % 3;
      if (bars() === 1) kinds[(k + 8) % 16] = kinds[k];
      drawKinds(); rebuild();
    });
    box.appendChild(b);
  }
}

/* ---- the picture ---- */
const cv = $("wave"), g = cv.getContext("2d");
const tx = (t) => (t - view[0]) / (view[1] - view[0]) * cv.width, xt = (x) => view[0] + x / cv.width * (view[1] - view[0]);
function draw() {
  if (!src) return;
  const W = cv.width, H = cv.height, mid = H / 2;
  g.fillStyle = "#0A0A0A"; g.fillRect(0, 0, W, H);
  g.fillStyle = "#16130A"; g.fillRect(tx(marks[0]), 0, tx(marks[S()]) - tx(marks[0]), H);
  g.fillStyle = GRID; g.fillRect(0, mid, W, 1);
  for (let x = 0; x < W; x++) {                      // min and max a column
    const i0 = Math.max(0, Math.floor(xt(x) * srcRate)), i1 = Math.min(src.length, Math.max(i0 + 1, Math.floor(xt(x + 1) * srcRate)));
    let lo = 0, hi = 0;
    for (let i = i0; i < i1; i++) { if (src[i] < lo) lo = src[i]; if (src[i] > hi) hi = src[i]; }
    const t = xt(x), inLoop = t >= marks[0] && t < marks[S()];
    g.fillStyle = inLoop ? INK : DIM;
    g.fillRect(x, mid - hi * mid * 0.95, 1, Math.max(1, (hi - lo) * mid * 0.95));
  }
  g.font = '22px "Tessera Mono", monospace'; g.textAlign = "left";
  for (let k = 0; k <= S(); k++) {
    const x = Math.round(tx(marks[k])), end = k === 0 || k === S();
    g.fillStyle = end ? HOT : (kinds[k % 16] === 1 ? PINK : INK);
    g.fillRect(x - (end ? 2 : 1), 0, end ? 4 : 2, H);
    if (end) { g.fillRect(x - 10, 0, 20, 14); g.fillRect(x - 10, H - 14, 20, 14); }
    if (k < S()) { g.fillStyle = kinds[k % 16] === 1 ? PINK : INK; g.fillText(String(k + 1), x + 6, 26); }
  }
  if (playing && playing.what === "src") {
    const t = playing.from + (audio().currentTime - playT0);
    if (t < playing.to) { g.fillStyle = HOT; g.fillRect(tx(t), 0, 2, H); }
  }
}
let drag = -1;
function nearest(x) {
  let best = -1, d = 14 * cv.width / cv.clientWidth;
  for (let k = 0; k <= S(); k++) { const e = Math.abs(tx(marks[k]) - x); if (e < d) { d = e; best = k; } }
  return best;
}
const cxOf = (e) => (e.clientX - cv.getBoundingClientRect().left) * cv.width / cv.clientWidth;
cv.addEventListener("pointerdown", (e) => {
  if (!src) return;
  const x = cxOf(e);
  drag = nearest(x);
  if (drag >= 0) { cv.setPointerCapture(e.pointerId); return; }
  const t = xt(x);                                   // a click in the loop: that slice, from the recording
  for (let k = 0; k < S(); k++) if (t >= marks[k] && t < marks[k + 1]) { audSrc(marks[k], marks[k + 1]); return; }
});
cv.addEventListener("pointermove", (e) => {
  if (!src) return;
  const x = cxOf(e);
  if (drag < 0) { cv.style.cursor = nearest(x) >= 0 ? "ew-resize" : "crosshair"; return; }
  const t = Math.max(0, Math.min(src.length / srcRate, xt(x))), n = S();
  if (drag === 0 || drag === n) {                   // an end: the slices inside keep their places in the loop
    const a = marks[0], b = marks[n], na = drag === 0 ? Math.min(t, b - 0.2) : a, nb = drag === n ? Math.max(t, a + 0.2) : b;
    marks = marks.map((m) => na + (m - a) / (b - a) * (nb - na));
  } else marks[drag] = Math.max(marks[drag - 1] + 0.01, Math.min(marks[drag + 1] - 0.01, t));
  draw(); showTempo();
});
cv.addEventListener("pointerup", () => { if (drag >= 0) { drag = -1; rebuild(); } });
cv.addEventListener("wheel", (e) => {
  if (!src) return;
  e.preventDefault();
  const t = xt(cxOf(e)), k = e.deltaY > 0 ? 1.25 : 0.8, len = src.length / srcRate;
  let a = t - (t - view[0]) * k, b = t + (view[1] - t) * k;
  if (b - a > len) { a = 0; b = len; }
  if (a < 0) { b -= a; a = 0; } if (b > len) { a -= b - len; b = len; }
  view = [Math.max(0, a), Math.min(len, Math.max(b, a + 0.05))]; draw();
}, { passive: false });
$("zoomout").addEventListener("click", () => { view = [0, src.length / srcRate]; draw(); });
$("snap").addEventListener("click", () => { snap(); guessKinds(); rebuild(); draw(); say("Each slice moved to the nearest hit."); });
$("even").addEventListener("click", () => { even(); rebuild(); draw(); });
$("guess").addEventListener("click", () => { guessLoop(); snap(); guessKinds(); rebuild(); draw(); });
$("bars").addEventListener("change", () => {
  const a = marks[0], b = marks[marks.length - 1];
  marks = [a, b]; even(); snap(); guessKinds(); rebuild(); draw();
});
$("name").addEventListener("input", () => rebuild());
$("gain").addEventListener("change", () => rebuild());
function showTempo() { const bpm = bars() * 4 * 60 / loopLen(); $("bpm").textContent = `${bpm.toFixed(1)} BPM`; return bpm; }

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
  const k = $("gain").value === "norm" && peak > 0 ? 0.97 / peak : 1;
  const pcm = Int16Array.from(out, (v) => Math.max(-32768, Math.min(32767, Math.round(v * k * 32767))));
  block = makeBlock({ pcm, name: $("name").value, bpm: showTempo(), kinds });
  const r = readBlock(block);
  const stretch = (SLICE / RATE) / (loopLen() / n) ;
  $("info").textContent = `${r.name} · ${r.bpm} BPM · 16 slices of ${SLICE} samples at 22.05 kHz, as 8-bit and 4-bit` +
    (Math.abs(stretch - 1) > 0.002 ? ` · played at ${r.bpm} BPM it sounds as recorded; at 170, ${(170 / r.bpm * 100).toFixed(0)} % the speed` : "") +
    (peak > 0.999 && k === 1 ? " · it clips: choose AS LOUD AS IT GOES" : "");
  drawSeen();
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
function stop() { if (playing) { try { playing.node.stop(); } catch (_) {} playing = null; } sliceNow = -1; $("play").textContent = "PLAY STRAIGHT"; drawSeen(); drawKinds(); draw(); }
function audSrc(a, b) {
  stop();
  const ctx = audio(), n = Math.max(1, Math.floor((b - a) * srcRate)), buf = ctx.createBuffer(1, n, srcRate);
  buf.copyToChannel(src.subarray(Math.floor(a * srcRate), Math.floor(a * srcRate) + n), 0);
  const node = ctx.createBufferSource(); node.buffer = buf; node.connect(ctx.destination); node.start();
  playing = { node, what: "src", from: a, to: b }; playT0 = ctx.currentTime;
  node.onended = () => { if (playing && playing.node === node) stop(); };
  const tick = () => { if (playing && playing.node === node) { draw(); requestAnimationFrame(tick); } }; tick();
}
function playBlock(again) {
  const ctx = audio(), at = again && playing ? (ctx.currentTime - playT0) % (N / RATE) : 0;
  if (playing) { try { playing.node.stop(); } catch (_) {} }
  const r = readBlock(block), buf = ctx.createBuffer(1, N, RATE), d = buf.getChannelData(0);
  for (let i = 0; i < N; i++) d[i] = unmu(r.mu[i]) / 32768;    // (8-bit, as the FM-1 has it)
  const node = ctx.createBufferSource(); node.buffer = buf; node.loop = true; node.connect(ctx.destination); node.start(0, at);
  playing = { node, what: "blk" }; playT0 = ctx.currentTime - at;
  $("play").textContent = "STOP";
  const tick = () => {
    if (!playing || playing.node !== node) return;
    const s = Math.floor(((ctx.currentTime - playT0) % (N / RATE)) / (SLICE / RATE));
    if (s !== sliceNow) { sliceNow = s; drawSeen(); drawKinds(); }
    requestAnimationFrame(tick);
  };
  tick();
}
$("play").addEventListener("click", () => { if (playing && playing.what === "blk") stop(); else if (block) playBlock(false); });

/* ---- onward: the simulator, the install page, a file ---- */
function hand() {
  if (!block) return false;
  let s = ""; for (let i = 0; i < block.length; i += 0x8000) s += String.fromCharCode(...block.subarray(i, i + 0x8000));
  try { sessionStorage.setItem("rinse-break", btoa(s)); return true; }
  catch (e) { say(`This browser wouldn't keep the break for the next page (${e.message}). Save it, and pick the file there.`); return false; }
}
$("sim").addEventListener("click", () => { if (hand()) { stop(); open2("../sim/?break=1"); } });
$("inst").addEventListener("click", () => { if (hand()) { stop(); location.href = "../install/"; } });
function open2(u) { const w = window.open(u, "_blank"); if (!w) location.href = u; }
$("save").addEventListener("click", () => {
  if (!block) return;
  const a = document.createElement("a"), name = (readBlock(block).name || "break").toLowerCase().replace(/[^a-z0-9]+/g, "-").replace(/^-|-$/g, "") || "break";
  a.href = URL.createObjectURL(new Blob([block], { type: "application/octet-stream" }));
  a.download = `${name}.rinse`; a.click(); setTimeout(() => URL.revokeObjectURL(a.href), 2000);
  say(`Saved ${name}.rinse: pick it on the install page under THE BREAK.`);
});
document.fonts.ready.then(() => { draw(); drawSeen(); });
addEventListener("resize", draw);
