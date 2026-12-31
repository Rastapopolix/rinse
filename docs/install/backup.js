/* BACK UP and RESTORE on the install page, the page's side of app/backup.c (its protocol is written there). After Achuma's. The same file in Rinse, Carpincho and Ferric.
 *   backups({ name: "Rinse", id: "FM-1_746", mark: "RN", file: "rinse-scenes", what: "scenes", Updater, log, idle })
 * The page has: #bk-go, #bk-file, #rs-go, #pr-status, #pr-bar. idle(): nothing is being installed */
export const messages = (b) => { const l = []; for (let i = 0; i < b.length; i++) if (b[i] === 0xF0) { const j = b.indexOf(0xF7, i); if (j < 0) break; l.push(Array.from(b.slice(i, j + 1))); i = j; } return l; };
export const talk = (mark) => {
  const HDR = [0xF0, 0x7D, mark.charCodeAt(0), mark.charCodeAt(1)], num = (m) => m[5] << 7 | m[6];
  const ours = (m, cmd) => !!m && m.length >= 6 && HDR.every((b, i) => m[i] === b) && m[4] === cmd;
  const answer = async (link, cmd, ms = 2000) => { const end = Date.now() + ms; while (Date.now() < end) { const m = await link.read(end - Date.now()); if (ours(m, cmd)) return m; } return null; };
  /* a file's messages: chunks 0, 1, 2 .. and the end; null if it isn't one */
  const read = (bytes) => { const l = messages(bytes), p = l.filter((m) => ours(m, 0x02)); return p.length && l.length === p.length + 1 && ours(l[l.length - 1], 0x03) && p.every((m, i) => num(m) === i && m.length === 72) ? l : null; };
  async function backup(link, part = () => {}) {              /* the file's bytes; null: nothing saved on it yet */
    link.drain(); link.send([...HDR, 0x01, 0xF7]);
    const head = await answer(link, 0x10);
    if (!head) throw new Error("The FM-1 didn't answer. Install the newest build first: older ones have no backup.");
    const n = num(head), chunks = [];
    if (!n) return null;
    for (let i = 0; i < n; i++) {
      const m = await answer(link, 0x11);
      if (!m || num(m) !== i) throw new Error(`The backup stopped at part ${i + 1} of ${n}. Try again.`);
      chunks.push(m); part(((i + 1) / n) * 100);
    }
    return new Uint8Array(chunks.flatMap((m) => [...HDR, 0x02, ...m.slice(5)]).concat([...HDR, 0x03, 0xF7]));
  }
  async function restore(link, file, over, part = () => {}) {  /* what the FM-1 says at the end: 0 .. 5; over(): may another firmware's data go? */
    link.drain();
    const parts = file.length - 1;
    for (let i = 0; i < parts; i++) {
      let ok = null;
      for (let t = 0; t < 3 && !ok; t++) { link.send(file[i]); ok = await answer(link, 0x12, 1000); }
      if (!ok || num(ok) !== i) throw new Error(`The FM-1 didn't take part ${i + 1} of ${parts}. Nothing was changed. Try again.`);
      part(((i + 1) / parts) * 95);
    }
    link.send(file[parts]);
    let r = await answer(link, 0x13, 4000);
    if (r && r[5] === 4) { if (!over()) throw new Error("Nothing was changed."); link.send([...HDR, 0x03, 0x01, 0xF7]); r = await answer(link, 0x13, 4000); }
    if (!r) throw new Error("The FM-1 didn't confirm. Switch it off and on to see what it has.");
    return r[5];
  }
  return { read, backup, restore };
};
export function backups({ name, id, mark, file, what, Updater, log, idle }) {
  const $ = (i) => document.getElementById(i), T = talk(mark), say = (t) => { $("pr-status").textContent = t; };
  const part = (p) => { $("pr-bar").hidden = p === null; if (p !== null) $("pr-bar").firstChild.style.width = `calc(${p}% - 4px)`; };
  let busy = false, mine = null;
  async function find() {
    if (!navigator.requestMIDIAccess) throw new Error("This browser has no Web MIDI. Use Chrome or Edge.");
    let midi;
    try { midi = await navigator.requestMIDIAccess({ sysex: true }); }
    catch (_) { throw new Error("The browser refused MIDI access. Allow it (the icon in the address bar) and try again."); }
    const up = new Updater(midi, log), d = await up.find((x) => x.text === id);
    if (d) return d;
    throw new Error(up.scan?.busy?.length ? "Another app holds the FM-1's MIDI port. Close it (a DAW, an editor, another tab) and try again." : `No FM-1 running ${name} found. Connect it by USB, switch it on and try again.`);
  }
  const run = async (job) => {
    if (busy || !idle()) return;
    busy = true; let d = null;
    try { say(`Looking for ${name}...`); d = await find(); await job(d.link); } catch (e) { say(e.message); log(String(e && e.stack || e)); }
    if (d) d.link.close();
    part(null); busy = false;
  };
  $("bk-go").addEventListener("click", () => run(async (link) => {
    const b = await T.backup(link, part);
    if (!b) { say(`No ${what} saved on this FM-1 yet. SAVE on it first.`); return; }
    const a = document.createElement("a"), f = `${file}-${new Date().toISOString().slice(0, 10)}.syx`;
    a.href = URL.createObjectURL(new Blob([b], { type: "application/octet-stream" })); a.download = f; a.click(); setTimeout(() => URL.revokeObjectURL(a.href), 4000);
    say(`Backed up: ${f}, in your downloads.`);
  }));
  $("bk-file").addEventListener("change", async () => {
    mine = null; $("rs-go").disabled = true;
    const f = $("bk-file").files[0];
    if (!f) return;
    mine = T.read(new Uint8Array(await f.arrayBuffer())); $("rs-go").disabled = !mine;
    say(mine ? `${f.name}: ready to restore.` : `${f.name}: not a backup of ${name}'s.`);
  });
  $("rs-go").addEventListener("click", () => {
    if (!mine || !confirm(`Restore this file? It replaces the ${what} on the FM-1.`)) return;
    run(async (link) => {
      const r = await T.restore(link, mine, () => confirm(`Another firmware keeps its data in that place on the FM-1. Replace it with ${name}'s?`), part);
      say([`Restored. ${name} has them now.`, "The FM-1 found the file damaged. Nothing was changed.", "The FM-1's memory refused the write. Try again; if it keeps failing, switch the FM-1 off and on.",
        "The FM-1 has no memory to write to.", "Nothing was changed.", `${name} is playing. Press PLAY on the FM-1 to stop it, then restore again.`][r] || `The FM-1 answered ${r}.`);
    });
  });
}
