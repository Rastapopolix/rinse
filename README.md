# Rinse

Chops and layers drum breaks on the M-VAVE FM-1, on [Tessera](https://github.com/Rastapopolix/tessera)'s platform.
A Tessera edition, after Soft Wax and Reel. In testing. Three breaks to mix, programmed for it
(`tools/make_break.py`, no recording in it), as 8-bit mu-law and as 4-bit ADPCM.

Part of **[the Tessera family](https://rastapopolix.github.io/)**, free instruments for the M-VAVE FM-1. Not sure which one? [Pick by what you want to do](https://rastapopolix.github.io/#pick).

- **White keys**: the 16 slices; held, a slice repeats every eighth. On the BASS pages they play the bass, on PAD they
  choose its chord. SAVE + a white key: what that slice starts with, kick, snare or hat (for a break of your own on a sampler).
- **Black keys**: THROW, STUTTER (KNOB 1: its rate), REVERSE, DROP (all but the bass, back on the next bar), then held
  CRUNCH, PITCH, FILTER, SPACE, HALF, and the mutes for the break and the bass.
- **Pages**: HOME: CHOP, MIX, ROLL (BEND, MANY, FLIP; SBND for STUTTER). SEL: BREAKS, BY DRUM. EDIT: SCENES, SONG, TURNS (fills, and builds before a drop), RADIO (it plays your scenes by itself, through static and a drifting signal). FX: SOUND, REVERB (a long wash for the pad, a little of the break), PERFORM, MACROS, MAP. SEQ: TIME (BPM, HALF, KEY, MOVE), CHORDS (a progression, ready-made or your own, kept in the scene), GROOVE (SWNG, SBRK: does the break swing too; SAVE + REC taps the tempo). ARP: BASS, 808, TONE, REESE (the other bass: beating saws over a clean sub), SWIM (its filter moving, free or in time), BSTEP. LFO: DRUMS, KICK, TOPS. ENV: PAD, VOICE, PULSE, SWEEP, EVOLVE (semitones, and a chord that wanders and comes home). GLO: MIDI,
  PARTS, CROW 1-3. SELECT turns through the button's own, and OCT+ held is help. ALGORITHM: the next chop, the one before.
- **Breaks**: A, B and C. BRKA-C: how often a step comes from each, HOLD how long at a time; BY DRUM: the kicks, snares, hats from one. Your own in any place, from the editor.
- **REWIND**: SAVE + PLAY held while it plays. The break spins back; let go, a beat of silence, and the scene from its first step, on the bar of a clock followed.
- **SCENES**: eight whole sounds (every knob, the chop's seed, the steps, the mutes). SAVE + white key 1-8 keeps, the key brings it in on the bar (WHEN), PRESETS steps through them, program changes too. Tempo, key and BITS are the tune's. Flash sector `0xF9000` ("RNS1", `app/scenes.c`), shared with Reel, Insular, Carpincho, Achuma, Ferric and Tessera MIDI: it asks before it replaces another's.
- **SONG**: 16 rows, a scene and its bars (1-64); LOOP, ONCE or OFF. White keys fill the rows; PRESETS jumps a row on the bar; a scene by hand moves the song to its row, or holds it.
- **DRUMS**: a made kick, snare and hats under the break, from a drum-and-bass map (FILL, FEEL), or under the break's own hits (FOLO).
- **BASS**: LINE is KICK, LONG or RIFF, made from the chop's seed (WNDR, DENS), or STEPS, your own from BSTEP, as Soft
  Wax's: PHRS 1, 2 or 4 bars; on past STEPS twice: CLEAR; SAVE + OCT-: UNDO; REC on any BASS page records the keys.
- **BSTEP**: a ring, a bar a turn. STEP (OCT- held: 32nds), NOTE, LEN, FEEL; a white key places its note; NOTE fully left takes it off, SAVE + OCT- one just placed.
- **MIDI out** (USB, or USB HOST: SAVE + SEQ): the clock; slices, bass and pad each LOCAL, MIDI alone or both (+), to all
  devices or one. MAP OCTA: slices as notes 12-27, the Octatrack's SLICES map (OS 1.40 on); PADS: 36-51, B from 52, C from 68.
- **Looks**: SAVE + GLO: NIGHT or DAY (on paper). SAVE + OCT+: the inks, Tessera's: MOSAIC, SUNSET, OCEAN, NEON, or one ink.
- **crow, Just Friends, W/**: as Soft Wax. IN 1 and 2 move any sound knob or hold a move.
- **MIDI in** (USB, TRS): the clock, Start, Stop; the bass on its channel, the pad on its, slices on any other (12-27 or
  36-51); CC 20 up the sound's knobs in page order, CC 102-110 the moves.
- The load is in the header, and in the middle of CHOP's ring. The scenes are the only thing saved.

`make test` (gcc, clang), `make sim` (a page to play in the browser), `./build.sh` (the FM-1; CI does it on every push).
By Theo Dainis. Coded by Claude; designed with love and an obsessive attention to detail. GPL-3.0.

## The site

`docs/` is the site (GitHub Pages, deployed by CI from `main`): the project page, the install page, the break editor,
the simulator (`web/sim/`, built in CI) and the manual (`tools/gen_manual.py` makes `docs/manual/` from
`docs/GUIDE.md`). The editor cuts a recording into the firmware's break block (`docs/rinsebreak.js`); the install page
writes that block into the package before it sends it. `make web-test` checks the browser's encoder against the
firmware's, and CI checks a real build has the block once.
