// node web/send_test.mjs: docs/sendbreak.js against an FM-1 that answers as app/send.c does, losing some of it on the way
import assert from "assert"; import { makeBlock, N } from "../docs/rinsebreak.js"; import { sendBreak, installedAgain, playing, keepBreak, forgetBreak, PARTS } from "../docs/sendbreak.js";
const block = makeBlock({ pcm: new Int16Array(N).map((_, i) => (i * 37) % 9000), name: "x" }), H = [0xF0, 0x7D, 0x52, 0x4E];
function fm1(o = {}) { const q = [], got = new Set(); let out = 0, most = 0, n = 0, ends = 0; const say = (c, ...d) => q.push([...H, c, ...d, 0xF7]);
  return { got, lost: false, most: () => most, drain() { q.length = 0; }, async read() { const m = q.shift(); if (m && m[4] === 0x31) out--; return m || null; }, send(m) { const c = m[4]; n++;
    if (o.silent) return true;
    if (c === 0x20) { got.clear(); out = 0; say(0x30, m[5] > 2 ? 1 : 0); }
    if (c === 0x21) { const i = m[5] << 7 | m[6]; if (o.stop && i >= o.stop) return true; if (o.lose && n % o.lose === 0) return true; got.add(i); out++; most = Math.max(most, out); say(0x31, m[5], m[6]); }
    if (c === 0x22) { ends++; say(0x32, o.bad ? 2 : o.gap && ends === 1 ? 1 : 0); }
    if (c === 0x23) say(0x33, 0);
    if (c === 0x25) { if (o.there && m.length === 7) say(0x35, 4, 1); else say(0x35, o.keep || 0, 0); }
    if (c === 0x26) say(0x36, o.keep || 0, 0);
    if (c === 0x24) say(0x34, 0, ...Array(12).fill(0), 1, 72, 73, ...Array(10).fill(0), 0, ...Array(12).fill(0));
    return true; } }; }
let d = fm1(), last = 0; await sendBreak(d, 1, block, (p) => { assert(p >= last); last = p; }, 1); assert.equal(d.got.size, PARTS + 1); assert.equal(last, 1); assert(d.most() <= 3, "never more on the way than it holds");
d = fm1({ lose: 11 }); await sendBreak(d, 0, block, undefined, 1); assert.equal(d.got.size, PARTS + 1);
await sendBreak(fm1({ gap: 1 }), 0, block, undefined, 1);
await assert.rejects(sendBreak(fm1({ stop: 60 }), 0, block, undefined, 1), /stopped answering, 34 %/); await assert.rejects(sendBreak(fm1({ bad: 1 }), 2, block, undefined, 1), /damaged/);
await assert.rejects(sendBreak(fm1({ silent: 1 }), 0, block, undefined, 1), (e) => e.code === "old"); assert(await installedAgain(fm1(), 0)); assert.deepEqual((await playing(fm1()))[1], { sent: true, kept: false, same: false, name: "HI" });
let asked = 0; assert.equal(await keepBreak(fm1(), 0, () => assert.fail("asked")), true); assert.equal(await keepBreak(fm1({ there: 1 }), 0, (w) => { asked = w; return true; }), true); assert.equal(asked, 1); assert.equal(await keepBreak(fm1({ there: 1 }), 0, () => false), false);
await assert.rejects(keepBreak(fm1({ keep: 5 }), 0), /is playing/); await assert.rejects(keepBreak(fm1({ keep: 6 }), 0), /4-bit/); await forgetBreak(fm1({ keep: 1 }), 0); await assert.rejects(forgetBreak(fm1({ keep: 2 }), 0), /refused/);
console.log("sending a break: whole, with losses, cut off, damaged, an older build; keeping it");
