// SPDX-License-Identifier: GPL-3.0-only
// The simulator with a break from the editor: the block goes into the firmware's buffer, it is taken only with the
// right mark, it changes what plays and what the screen shows, and the built-in one comes back.
//   web/sim/build.sh && node web/sim_break_test.mjs build/sim/rinse.wasm
import { readFileSync } from "node:fs";
import * as RB from "../docs/rinsebreak.js";
let fails = 0, checks = 0;
const ok = (c, what) => { checks++; if (!c) { fails++; console.log("FAIL", what); } };
const x = new WebAssembly.Instance(new WebAssembly.Module(readFileSync(process.argv[2] || "build/sim/rinse.wasm")), {}).exports;
x.web_boot(); x.web_master(1024); for (let i = 0; i < 40; i++) x.web_render(1024);
ok(x.web_break_size() === RB.SIZE, `the buffer is a block's size (${x.web_break_size()})`);
const screen = () => new Uint8Array(x.memory.buffer, x.web_screen(), 115200).slice();
const loud = () => { let e = 0; for (let n = 0; n < 40; n++) { x.web_render(256); const l = new Float32Array(x.memory.buffer, x.web_out_l(), 256); for (const v of l) e += v * v; } return e; };
x.web_buttons(1 << 10); x.web_render(256); x.web_buttons(0);            // PLAY
for (let i = 0; i < 20; i++) x.web_render(1024);
const s0 = screen(), e0 = loud();
// a break of the built-in one turned down, all snares
const pcm = new Int16Array(RB.N); for (let i = 0; i < RB.N; i++) pcm[i] = Math.round(3000 * Math.sin(i / 7) * Math.exp(-(i % RB.SLICE) / 600));
const blk = RB.makeBlock({ pcm, name: "test", bpm: 120, kinds: new Array(16).fill(1) });
const buf = () => new Uint8Array(x.memory.buffer, x.web_break_buf(), RB.SIZE);
const bad = blk.slice(); bad[0] = 0x58; buf().set(bad);
ok(x.web_break_use(0) === 0, "a block without the mark is refused");
buf().set(blk);
ok(x.web_break_use(0) === 1, "the editor's block is taken");
for (let i = 0; i < 20; i++) x.web_render(1024);
const s1 = screen(), e1 = loud();
let d = 0; for (let i = 0; i < s0.length; i++) d += s0[i] !== s1[i];
ok(d > 200, `the screen shows the new break (${d} bytes changed)`);
ok(e1 > 0 && Math.abs(e1 - e0) / e0 > 0.05, `it sounds different (${e0.toFixed(1)} -> ${e1.toFixed(1)})`);
x.web_break_builtin(0);
for (let i = 0; i < 20; i++) x.web_render(1024);
ok(loud() > 0, "the built-in one plays again");
console.log(`sim_break_test: ${checks} checks, ${fails} failed`);
process.exit(fails ? 1 : 0);
