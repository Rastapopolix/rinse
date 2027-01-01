// SPDX-License-Identifier: GPL-3.0-only
// A break sent to an FM-1 that runs Rinse, over USB, and played at once: no install. The FM-1's side, and the messages, are
// in app/send.c. The sound goes as 8-bit alone; the FM-1 makes its 4-bit itself.
import { SIZE, N, SLOTS, readBlock } from "./rinsebreak.js";
import { crc16 } from "./install/fm1pkg.js";
import { Updater, pack7 } from "./install/fm1ota.js";

const H = [0xF0, 0x7D, 0x52, 0x4E], PART = 448, HEAD = 144, ID = "FM-1_746";
export const PARTS = Math.ceil(N / PART);
const WINDOW = 3;                                    // parts on their way at once (the FM-1 holds four)
const err = (code, msg) => Object.assign(new Error(msg), { code });

function crc32(d) { let c = 0xFFFFFFFF; for (const b of d) { c ^= b; for (let k = 0; k < 8; k++) c = c & 1 ? c >>> 1 ^ 0xEDB88320 : c >>> 1; } return ~c >>> 0; }
export function partsOf(block) {                     // the messages, in order: the sound, then its head
  if (block.length !== SIZE) throw new Error("not a Rinse break (its size)");
  readBlock(block);
  const mu = block.subarray(HEAD, HEAD + N), out = [], crc = crc32(mu);
  const msg = (i, d) => { const c = crc16(d); return [...H, 0x21, i >> 7, i & 127, ...pack7(d), c & 127, c >> 7 & 127, c >> 14, 0xF7]; };
  for (let i = 0; i < PARTS; i++) { const d = new Uint8Array(PART); d.set(mu.subarray(i * PART, (i + 1) * PART)); out.push(msg(i, d)); }
  const d = new Uint8Array(PART); d.set(block.subarray(0, HEAD)); for (let k = 0; k < 4; k++) d[HEAD + k] = crc >>> 8 * k & 255;
  out.push(msg(PARTS, d));
  return out;
}
const ours = (m, cmd) => !!m && m.length >= 6 && H.every((b, i) => m[i] === b) && m[4] === cmd;
async function ask(link, cmd, args = [], ms = 1500, tries = 2) {   // -> the answer's bytes, or null
  for (let t = 0; t < tries; t++) {
    if (!link.send([...H, cmd, ...args, 0xF7])) throw err("lost", "The FM-1 was disconnected.");
    const end = Date.now() + ms;
    while (Date.now() < end) { const m = await link.read(end - Date.now()); if (ours(m, cmd + 0x10)) return m.slice(5, -1); if (!m && link.lost) throw err("lost", "The FM-1 was disconnected."); }
  }
  return null;
}
const OLD = "Rinse didn't answer. This needs the newest build on the FM-1: install it once, then breaks can be sent without installing.";
export async function sendBreak(link, n, block, part = () => {}, wait = 400) {   // the block into place n (0 A, 1 B, 2 C). Throws, or it plays
  const all = partsOf(block), sent = new Map(), done = new Set();
  link.drain();
  const r = await ask(link, 0x20, [n]);
  if (!r) throw err("old", OLD);
  if (r[0]) throw err("place", `This build of Rinse has no place ${SLOTS[n]}.`);
  for (let again = 0; again < 3; again++) {
    let next = 0, quiet = 0;
    while (done.size < all.length) {
      while (sent.size < WINDOW && next < all.length) { const i = next++; if (done.has(i)) continue; if (!link.send(all[i])) throw err("lost", "The FM-1 was disconnected."); sent.set(i, 1); }
      const m = await link.read(wait);
      if (ours(m, 0x31)) { const i = m[5] << 7 | m[6]; sent.delete(i); done.add(i); quiet = 0; part(done.size / all.length); continue; }
      if (m) continue;                               // (something else of the FM-1's)
      if (link.lost) throw err("lost", "The FM-1 was disconnected.");
      if (++quiet > 8) throw err("cut", `The FM-1 stopped answering, ${Math.round(done.size / all.length * 100)} % in. Its installed break ${SLOTS[n]} comes back by itself. Try again.`);
      for (const i of sent.keys()) link.send(all[i]);   // no answer: those again
    }
    const e = await ask(link, 0x22, [], 2500);
    if (!e) throw err("cut", "The FM-1 didn't confirm. Try again.");
    if (e[0] === 0) return;
    if (e[0] === 2) throw err("bad", `The break arrived damaged, so the FM-1 dropped it. Its installed break ${SLOTS[n]} is back. Try again.`);
    done.clear(); sent.clear();                      // (not whole: all of it again)
    await ask(link, 0x20, [n]);
  }
  throw err("cut", "The break didn't arrive whole. Try again.");
}
export async function installedAgain(link, n) {      // the one the FM-1 was installed with
  link.drain(); const r = await ask(link, 0x23, [n]);
  if (!r) throw err("old", OLD);
  return r[0] === 0;
}
export const PROJECT = ["D", "C", "B"];              // the Tessera project whose place a kept A, B or C takes (app/keep.c)
const NOT = { 2: "The FM-1's memory refused the write, so it isn't kept. Try again; if it keeps failing, switch the FM-1 off and on.", 3: "The FM-1 has no memory to keep it in.",
  5: "Rinse is playing. Press PLAY on the FM-1 to stop it, then try again." };
/* what plays in place n, to stay there. over(who): may what is there go? who: 1 Tessera's or Melodee's, 2 another firmware's. -> false: it said no */
export async function keepBreak(link, n, over) {
  let r = await ask(link, 0x25, [n], 30000, 1);
  if (r && r[0] === 4) { if (!over(r[1])) return false; r = await ask(link, 0x25, [n, 1], 30000, 1); }
  if (!r) throw err("old", "Rinse didn't confirm. Switch the FM-1 off and on to see what it has. If it runs an older build, install the newest first.");
  if (r[0] === 1) throw err("none", `No sent break is in ${SLOTS[n]} on the FM-1. SEND one first.`);
  if (r[0] === 6) throw err("bits", `BITS has made break ${SLOTS[n]} 4-bit. Turn BITS to 8 on Rinse's SOUND page (FX), SEND it again, then keep it. You can turn BITS back after.`);
  if (r[0]) throw err("keep", NOT[r[0]] || `The FM-1 answered ${r[0]}.`);
  return true;
}
export async function forgetBreak(link, n) {         // the kept one off the FM-1, and the installed one plays
  const r = await ask(link, 0x26, [n], 30000, 1);
  if (!r) throw err("old", "Rinse didn't confirm. Switch the FM-1 off and on to see what it has.");
  if (r[0] > 1) throw err("keep", NOT[r[0]] || `The FM-1 answered ${r[0]}.`);
}
export async function playing(link) {                // [{ sent, kept, same, name }] for A, B and C: same, it is the kept one that plays
  link.drain(); const r = await ask(link, 0x24);
  if (!r) throw err("old", OLD);
  return [0, 1, 2].map((n) => ({ sent: !!(r[n * 13] & 1), kept: !!(r[n * 13] & 2), same: !!(r[n * 13] & 4), name: String.fromCharCode(...r.slice(n * 13 + 1, n * 13 + 13)).replace(/\0.*$/s, "") }));
}
export async function withRinse(job, log = () => {}) {   // finds the FM-1 running Rinse, does the job with its link, and lets go of it
  if (!navigator.requestMIDIAccess) throw err("midi", "This browser has no Web MIDI. Use Chrome or Edge on a computer.");
  let midi;
  try { midi = await navigator.requestMIDIAccess({ sysex: true }); }
  catch (_) { throw err("midi", "The browser refused MIDI access. Allow it (the icon in the address bar) and try again."); }
  const up = new Updater(midi, log), d = await up.find((x) => x.text === ID);
  if (!d) throw up.scan?.busy?.length ? err("busy", "Another app holds the FM-1's MIDI port. Close it (a DAW, the install page, another tab) and try again.")
    : err("none", "No FM-1 running Rinse found. Connect it by USB, switch it on, turn USB HOST off on it, and try again.");
  try { return await job(d.link); }
  finally { d.link.close(); try { await d.link.input.close(); await d.link.output.close(); } catch (_) { /* best effort */ } }
}
