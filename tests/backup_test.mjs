// node tests/backup_test.mjs: the install page's BACK UP and RESTORE (docs/install/backup.js) against an FM-1 that answers as app/backup.c does
import assert from "assert"; import { talk } from "../docs/install/backup.js";
const M = "XY", H = [0xF0, 0x7D, 0x58, 0x59], N = 19, T = talk(M);
const fm1 = (o = {}) => { const q = [], got = []; const say = (c, ...d) => q.push([...H, c, ...d, 0xF7]); return { got, drain() { q.length = 0; }, close() {}, async read() { return q.shift() || null; }, send(m) {
  if (m[4] === 1) { say(0x10, 0, o.empty ? 0 : N); if (!o.empty) for (let i = 0; i < (o.cut || N); i++) say(0x11, 0, i, ...Array(64).fill(i)); }
  if (m[4] === 2) { got[m[6]] = m; if (o.deaf !== m[6]) say(0x12, m[5], m[6]); }
  if (m[4] === 3) say(0x13, o.alien && m.length === 6 ? 4 : o.says || 0); } }; };
const f = await T.backup(fm1()), l = T.read(f); assert(l && l.length === N + 1, "a file it can read again"); assert.equal(await T.backup(fm1({ empty: 1 })), null);
await assert.rejects(T.backup(fm1({ cut: 5 })), /part 6 of 19/); assert.equal(T.read(f.slice(72)), null, "a chunk missing"); assert.equal(talk("AC").read(f), null, "another firmware's");
const d = fm1(); assert.equal(await T.restore(d, l, () => assert.fail("asked")), 0); assert.equal(d.got.length, N); assert.equal(await T.restore(fm1({ says: 5 }), l), 5);
let asked = 0; assert.equal(await T.restore(fm1({ alien: 1 }), l, () => ++asked), 0); assert.equal(asked, 1); await assert.rejects(T.restore(fm1({ alien: 1 }), l, () => false), /Nothing was changed/);
await assert.rejects(T.restore(fm1({ deaf: 3 }), l), /part 4 of 19/); console.log("backup: a file out and back, refusals, another firmware's data");
