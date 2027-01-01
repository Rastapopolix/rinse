// node tests/send_dump.mjs OUT: a made-up break as the editor makes it, and the messages docs/sendbreak.js sends for it, for tests/send_test.c
import { writeFileSync } from "node:fs"; import { makeBlock, N } from "../docs/rinsebreak.js"; import { partsOf } from "../docs/sendbreak.js";
let s = 7; const pcm = new Int16Array(N); for (let i = 0; i < N; i++) { s = (s * 1103515245 + 12345) & 0x7FFFFFFF; const t = i % 4864; pcm[i] = (Math.sin(t * 0.03) * 20000 + ((s >> 12) % 9000 - 4500)) * Math.exp(-t / 1500); }
const b = makeBlock({ pcm, name: "sent one", bpm: 172, kinds: Array.from({ length: 16 }, (_, i) => [1, 0, 2][i % 3]) }), m = partsOf(b);
writeFileSync(process.argv[2] + ".brk", b); writeFileSync(process.argv[2] + ".syx", Uint8Array.from(m.flat())); console.log(`${m.length} messages of ${m[0].length} bytes`);
