// The install page's logo (docs/logo.js): it fills in order, whole it is the site's icon with one slice out, and a failure shows.
import { logo, OUT } from "../docs/logo.js";
const ok = (n, v) => { console.log(v ? "ok  " : "FAIL", n); if (!v) process.exitCode = 1; };
const count = (f, c) => f.reduce((a, v) => a + (v === c), 0);
let was = -1, grows = true; for (let p = 0; p <= 100; p += 2) { const f = logo({ pct: p }), n = count(f, 1) + count(f, 3); grows &&= n >= was; was = n; }
ok("it only grows", grows);
const none = logo({ pct: 0 }), whole = logo({ pct: 100, jump: OUT }); ok("nothing written: dots", count(none, 1) === 0 && count(none, 2) > 200);
ok("whole: solid, no dots", count(whole, 1) > 3500 && count(whole, 2) + count(whole, 3) === 0);
const flat = logo({ pct: 100 }), moved = whole.reduce((a, v, i) => a || (v !== flat[i] ? 1 : 0), 0), left = whole.every((v, i) => v === flat[i] || (i % 120 > 60 && i < 7200)); ok("one slice jumps, up and to the right", moved && left);
const stop = logo({ pct: 41, stopped: true, blink: true, word: "STOP" }); ok("stopped: dim, the slice it stopped at hot", count(stop, 1) === 0 && count(stop, 3) > 60 && count(logo({ pct: 41, stopped: true }), 3) === 0);
