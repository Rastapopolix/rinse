# Rinse

Chops and layers drum breaks on the M-VAVE FM-1, on [Tessera](https://github.com/Rastapopolix/tessera)'s platform.
A Tessera edition, after Soft Wax and Reel. This is the first test build: one break, programmed for it
(`tools/make_break.py`, no recording in it), as 8-bit mu-law and as 4-bit ADPCM.

- **White keys**: the 16 slices; held, a slice repeats every eighth.
- **Black keys**: THROW (the next snare into the echo), STUTTER (KNOB 1: its rate), REVERSE, DROP (back on the next bar),
  then held CRUNCH, PITCH, FILTER, SPACE, HALF, and the mutes for the break and the sub.
- **SELECT** turns the pages (HOME, FX and GLO go to one): CHOP (CHOP, ROLL, GAPS, EDIT), SOUND (TUNE, BITS, CRSH,
  ECHO), MIX (BRK, SUB, BPM, HALF). **ALGORITHM**: the next chop, the one before. **PLAY**.
- MIDI in, USB or TRS: the clock, Start and Stop; notes 36 to 51 are the slices.
- Top right: the audio's load, its peak falling slowly.
- Nothing is saved yet, and it writes nothing of its own to the flash. OCT- and OCT+ held 5 s: UBOOT.

`make test` (gcc, clang), `make sim` (a page to play in the browser), `./build.sh` (the FM-1; CI does it on every push).
GPL-3.0.
