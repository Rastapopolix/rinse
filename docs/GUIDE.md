# Rinse user guide

Rinse chops and layers drum breaks on the M-VAVE FM-1. A two-bar break is cut into sixteen slices, one an eighth
note, set round the screen like a record's grooves. The chopper rearranges them as it plays, a slice at a time:
swapped for another of its kind, turned round, rolled, left out. Under it an 808, or a [reese](#arp-a-fourth-time-reese), plays a bass line made from the same
chop, and a pad can hold a chord over it all. It is a [Tessera](https://github.com/Rastapopolix/tessera) edition, after
Soft Wax and Reel, on Tessera's FM-1 platform.

This guide is for the first test builds. What you want to keep, keep in a [scene](#edit-scenes): the sound, the chop and
your bass steps come back at power-on, with the tempo, the key, the MIDI and crow set-up and the colours.

All of it on two pages to print: the [cheat sheet](https://rastapopolix.github.io/rinse/cheatsheet/).

<p align="center"><img src="img/screen-chopped.png" width="240" alt="Rinse's CHOP page: sixteen slices round a ring, the chop inside them"></p>

## Getting started

1. **Install it.** Open the [install page](https://rastapopolix.github.io/rinse/install/) in Chrome or Edge, connect the
   FM-1 by USB and press Install. Rinse goes on over Tessera; an FM-1 on the official firmware needs Tessera first.
2. **Press PLAY.** The break plays straight through, slice after slice, at 170 BPM.
3. **Turn KNOB 1, CHOP.** Steps start to play other slices. Turn ALGORITHM for another chop, back for the one before.
4. **Press the white keys.** Each plays its slice; held, it repeats every eighth.
5. **Press the black keys.** THROW, STUTTER, REVERSE and DROP, then five held moves, then the two mutes.
6. **Bring in the bass.** HOME twice for MIX: BASS is up already. ARP for its line.

Want your own break? The [break editor](https://rastapopolix.github.io/rinse/editor/) cuts one in your browser and
installs Rinse with it ([Your own breaks](#your-own-breaks)).

## The panel

| Control | What it does |
| --- | --- |
| **PLAY** | Starts the break from its first slice, or stops it |
| **PRESETS** | On any page: the next scene you have kept, or the one before ([SCENES](#edit-scenes)) |
| **SELECT** | Turns through this button's pages, and stops at the first and last |
| **ALGORITHM** | Right: the next chop. Left: the one before. The same turn gives the same chop again |
| **KNOB 1-4** | The page's four settings, top left to bottom right |
| **HOME, SEL, EDIT, FX, SEQ, ARP, LFO, ENV, GLO** | Their pages, where you left them; pressed again, the next of theirs. HOME always opens CHOP |
| **HOME**, held | The [settings](#home-held-the-settings) |
| **REC** | On the BASS pages: record the white keys into the bass steps |
| **SAVE** | Tapped: opens [SCENES](#edit-scenes), where SAVE + one of the first eight white keys keeps your sound. Held: what it does here. It blinks while a scene kept during PLAY waits for you to stop, when it is written |
| **SAVE** + a white key | What that slice starts with: KICK, SNARE or HAT (the chopper swaps like for like). On SCENES: keeps a scene |
| **SAVE + PLAY**, held while it plays | [REWIND](#rewind) |
| **SAVE + SEQ** | USB HOST on or off |
| **SAVE + GLO** | NIGHT or DAY: black, or dark inks on paper for a bright room |
| **SAVE + LFO** | LIGHTS: how bright the buttons are that aren't lit. OFF, LOW, MID, HIGH, then the same with the keys glowing too. Kept once you have a scene |
| **SAVE + OCT+** | The next colours: MOSAIC, SUNSET, OCEAN, NEON, or one ink, YELLOW, WHITE, GREEN, BLUE, PINK, LILAC |
| **SAVE + REC** | Tap the tempo ([GROOVE](#seq-again-groove)). On SONG and CHORDS: takes one out |
| **SAVE + OCT-** | Undo the last change to the bass steps; again, redo it. On SCENES: the last scene kept over, back |
| **OCT- / OCT+** | Tapped on the BASS pages: the keys' bass an octave down or up. OCT- held: STEP moves in 32nds |
| **OCT+** held | Help. What the page is; then turn a knob, or press a button or key, for what that does. Nothing changes until you let go |

The header shows the page's name and its place among its button's (**2/4**), the last thing done (NEXT, a move's name, a
slice's kind) and the tempo. The foot names the button's pages, with an arrow where there are more. CHOP and BSTEP fill the
screen, so their place is at the bottom. In the middle of CHOP's ring is the load: how much of the FM-1's time the sound
takes.

<p align="center"><img src="img/screen-help.png" width="240" alt="Help: OCT+ held on the 808 page, saying what the page is for"></p>

## The keys

**The white keys** are the sixteen slices of break A (or B or C: KEYS on PERFORM or BY DRUM), from the lowest (F) up. A slice pressed plays at once, over the chop;
held, it plays again every eighth until you let go. On the BASS pages they play the bass instead, and on PAD they
choose the pad's chord: each key a degree of the key's scale.

**The black keys** are the moves, under the labels printed on them:

| Key | Printed | Move | What it does |
| --- | --- | --- | --- |
| 1 | OP1 | **THROW** | The next snare goes into the echo. The key is lit until it does |
| 2 | OP2 | **STUTTER** | Held: the slice sounding repeats. KNOB 1 sets how fast while you hold it: **1/8**, **1/16**, **16T**, **1/32**, **1/64** |
| 3 | OP3 | **REVERSE** | Held: every slice plays backwards |
| 4 | OP4 | **DROP** | Everything but the bass drops out until the next bar |
| 5 | OP5 | **CRUNCH** | Held: harder crunch, as CRSH turned well up |
| 6 | OP6 | **PITCH** | Held: the break sinks in pitch, as a turntable slowing; let go and it comes back |
| 7 | PIT | **FILTER** | Held: the low end sweeps out |
| 8 | GLO | **SPACE** | Held: more of everything into the echo |
| 9 | MONO | **HALF** | Held: halftime, the slices twice as long |
| 10 | POLY | **BRK** | The break muted, or back |
| 11 | (none) | **BASS** | The bass muted, or back |

### Rewind

The pull-up: the crowd wants that drop again. While Rinse plays, hold **SAVE** and press **PLAY**, and keep PLAY down.

- **The record spins back**, faster and higher the longer you hold. The bass, the pad and the drums are out. You hear it even
  where the break is at 0 or muted.
- **Let go**: a beat of silence, then the scene starts again from its first step, with the chop it came in with. In a
  [song](#edit-again-song) it is the same row again.
- **Press another scene's key** on SCENES or PERFORM while it spins, and that one drops instead.
- **MIDI**: with CLK on, Rinse sends Stop as it spins and Start on the drop, so what follows it goes back with it. If Rinse
  follows a clock, it drops on the top of one of that clock's bars, at least a beat after you let go.

A quick tap still spins for a moment. REC on the BASS pages goes off.

## The pages

<p align="center"><img src="img/screen-mix.png" width="240" alt="The MIX page: BRK, BASS, PAD and DRUM with the break's slices under them"></p>

Every page but CHOP and BSTEP shows its four settings in a row, with the break's sixteen slices under them as bars
(the one sounding lit) and the bass line under those (on the DRUMS pages, the drums).

### HOME: CHOP

| Knob | Setting | What it does |
| --- | --- | --- |
| 1 | CHOP | How many steps play another slice. Up to 12, a slice of the same kind (a snare for a snare); past that, any slice, and now and then one backwards. 0: the break as recorded |
| 2 | ROLL | Rolls: a slice cut into two, three or four quick hits. Low, at the ends of bars; past 10, anywhere |
| 3 | GAPS | Steps left out, the hats and ghosts first; past 15, the backbeat too |
| 4 | EDIT | How often the chop changes: **1BAR**, **2BAR**, **4BAR**, **8BAR**, or **LOCK** (it stays the one you have) |

The first step and the backbeat's snares hold their places, so even a heavy chop still feels like the same break.
More CHOP adds edits to the ones there; turned back, it takes them away again.

### HOME again: MIX

| Knob | Setting | What it does |
| --- | --- | --- |
| 1 | BRK | The break's level |
| 2 | BASS | The bass's level |
| 3 | PAD | The pad's level. 0: no pad |
| 4 | DRUM | The [drums'](#lfo-drums) level, the same knob as on their own page. 0: no drums but the break |

### HOME a third time: ROLL

<p align="center"><img src="img/screen-roll.png" width="240" alt="The ROLL page: BEND, MANY, FLIP and SBND, with the break's slices under them, a bent roll's hits stepping up"></p>

The pitch of the rolls. How often there is a roll at all is ROLL, on CHOP.

| Knob | Setting | What it does |
| --- | --- | --- |
| 1 | BEND | How far a roll's pitch has gone by its last hit, -12 to +12 semitones: right climbs, left falls, 0 stays |
| 2 | MANY | How many of the rolls bend, from none to all |
| 3 | FLIP | How many of those go the other way, so some climb and some fall |
| 4 | SBND | The same for STUTTER: held, it climbs or falls by this many semitones a beat, two octaves at most |

### SEL: BREAKS

<p align="center"><img src="img/screen-breaks.png" width="240" alt="The BREAKS page: BRKA, BRKB, BRKC and HOLD, with dashes under the slices that come from B and C"></p>

Rinse holds three breaks, **A**, **B** and **C**, and plays from all of them. Each step takes its slice from one of the
three, at its own place in it, so the groove goes on while the drummer changes.

| Knob | Setting | What it does |
| --- | --- | --- |
| 1 | BRKA | How often a step comes from A |
| 2 | BRKB | How often from B |
| 3 | BRKC | How often from C |
| 4 | HOLD | How long it stays with one break before it may change: **1/8**, **1/4**, **1/2**, **1BAR** or **2BAR** |

Two at 20 share it evenly; one at 20 and one at 5 is mostly the first, with now and then a piece of the other. At
power-on it is A alone. EDIT and ALGORITHM draw a new mix with each new chop, and LOCK keeps it. Under the slices, a dash
marks one from B, two dashes one from C; on CHOP's ring it is a dot or two, and the number in the middle has the letter.

A loose drummer in a small room is A, a tight, bright one with shuffled ghosts B, and a slow, heavy one in a big room C.
Put your own in any of the three: [Your own breaks](#your-own-breaks).

### SEL again: BY DRUM

| Knob | Setting | What it does |
| --- | --- | --- |
| 1 | KFRM | The kicks from: **MIX** (as BREAKS has it), or always **A**, **B** or **C** |
| 2 | SFRM | The snares from |
| 3 | HFRM | The hats and ghosts from |
| 4 | KEYS | The break under the white keys, and the one whose slices SAVE + a white key sorts |

One break's kicks under another's snares: KFRM B, SFRM A. It goes by what each slice starts with, so whatever else is in
the slice comes along.

### EDIT: SCENES

<p align="center"><img src="img/screen-scenes.png" width="240" alt="The SCENES page: WHEN, CLR, BPM and KEY over eight boxes, four of them kept, the fourth playing"></p>

Eight parts of a tune: an intro, a build, a drop, a breakdown. A scene is the whole sound: every knob, the exact chop,
the mix of the breaks, the drums, your bass steps, and whether the break and the bass are muted.

- **SAVE + one of the first eight white keys** keeps what is playing there.
- **The key alone** brings a scene in. While Rinse plays it waits for its bar (its box blinks), then starts from its first
  step; stopped, it comes at once. The key of the scene playing starts it again, with the chop as you kept it.
- **PRESETS**, on any page, goes to the next scene you have kept, or the one before (while a song plays, its rows).
- **SAVE + OCT-** brings back the scene you last kept over or cleared.

| Knob | Setting | What it does |
| --- | --- | --- |
| 1 | WHEN | How many bars a scene waits for: 1, 2, 4 or 8, counted since the last one came in |
| 2 | CLR | Right, then right again: empties the scene playing |
| 3 | BPM | The tempo |
| 4 | KEY | The key |

The tempo, the key and BITS belong to the tune: changing scene leaves them alone. In each box the four bars are the
levels of the break, the drums, the bass and the pad.

**Kept at power-off.** Rinse starts on the scene you kept last. Keep one while it plays and it is written when you stop:
don't switch off before that. The MIDI and crow set-up and the colours are kept too, by themselves, once you have kept a
scene. Scenes play whatever breaks are installed as A, B and C.

> Rinse keeps its scenes in a place that Reel, Insular, Carpincho, Achuma, Strofa, Ferric and Tessera MIDI also use for
> theirs, as the FM-1 has too little room for all. If another's are there, Rinse says whose and asks for the same key again before it
> replaces them; they are gone then. Going back to one of those can replace Rinse's in the same way. There is one copy, so
> don't switch off in the moment after a stop while it saves.

**Back them up.** The FM-1 keeps one copy, and a power cut while it saves can lose them all. The
[install page](https://rastapopolix.github.io/rinse/install/#backup)'s BACK UP puts the scenes, the song and your settings in a `.syx` file, and RESTORE
puts it back. Stop PLAY first. Your own breaks aren't in it: keep their `.rinse` files.

**Before you install another firmware.** Achuma, Carpincho, Insular, Reel, Rinse and Strofa save in the same place on
the FM-1, so a SAVE in one replaces what another kept there. Before it installs, each one's [install
page](https://rastapopolix.github.io/rinse/install/#saves) reads what is saved on the FM-1, whichever of the six it is
from, and keeps it in your browser with the date. When you come back to Rinse, the page offers to put your scenes and
song back. It asks first.

The newest three saves of each firmware are in a list on that page, under Kept saves. **PUT BACK** puts one on the
FM-1 at any time, on the page of the firmware it is from.

**Keep a file as well.** The list is only in that browser, on that computer, and clearing the browser's data takes it
away. **FILE** saves one as a `.syx` file. Only what you kept with SAVE is in it. The page can't read what Ferric or
Tessera MIDI saved: back those up yourself before you install.

### EDIT again: SONG

<p align="center"><img src="img/screen-song.png" width="240" alt="The SONG page: ROW, SCN, BARS and SONG over the rows, each a scene over its bars; the third row, scene 3 for 32 bars, is playing"></p>

The scenes in an order, played for you. Up to sixteen rows, each a scene and how many bars it lasts.

- **The first eight white keys** put their scene on the row and go on to the next: 1, 2, 3, 4, 2, 3, 1 is a song in seven
  presses.
- **REC** puts in one more row, the same again, for you to change. **SAVE + REC** takes the row out. **SAVE + OCT-** undoes.
- **PLAY** plays the song from the top, or stopped on this page, from the row in the frame.

| Knob | Setting | What it does |
| --- | --- | --- |
| 1 | ROW | The row the knobs and keys set (the frame) |
| 2 | SCN | Its scene, 1 to 8. On the last row, fully left: **END** |
| 3 | BARS | How long it lasts: 1, 2, 4, 8, 16, 32 or 64 |
| 4 | SONG | **LOOP**: round and round. **ONCE**: it stops at the end. **OFF**: PLAY plays the scene you are on, and only you change it |

The row playing is solid, with a line that fills as its bars go by. A row whose scene is empty is dim and is passed over.

**Your hands still lead.** While the song plays:

- **PRESETS** goes to the next row, or the one before, at the next WHEN: the drop early.
- **A scene's key on SCENES** brings that scene in, and the song goes on from its next row with it. The key of the scene
  playing starts its row again: the breakdown longer.
- A scene that is not in the song **holds** it there, for as long as you like, till you bring in one that is.

With no rows there is no song, and PLAY is as before. The song is kept with the scenes.

### EDIT again: TURNS

<p align="center"><img src="img/screen-turns.png" width="240" alt="The TURNS page: TURN, BILD, HIT and GAP over the break's slices"></p>

What a drummer does because of where the tune is: fills as a phrase ends, and a build before the drop. Both are off until
you turn them up, and each scene has its own.

| Knob | Setting | What it does |
| --- | --- | --- |
| 1 | TURN | Fills, how often and how busy: the last quarter of a bar every 4 bars, half a bar every 8, a whole bar every 16 and as a song's row ends. 0: none |
| 2 | BILD | The build before a fuller scene: **OFF**, **1BAR**, **2BAR** or **4BAR** |
| 3 | HIT | What repeats: the break's **SNARE**, its **KICK**, or **BOTH** |
| 4 | GAP | The silence just before the drop: **OFF**, **1/8**, **1/4** or **1/2** |

**A turn** is cut from the break's own slices. It comes from the chop's seed and the bar, so it changes along the tune, and
with EDIT on LOCK it is the same each time round. The slices on the page show it as it plays.

**A build** repeats the hit in quarters, then 8ths, then 16ths, louder and a little higher as it goes, while the chop and
the bass thin out under it. The last hit goes into the echo. If DRUMS is up, its kick or snare plays along. You hear it
even where the break is at 0 or muted, as loud as the scene to come has it.

It comes only before a scene that is **fuller** than the one playing: more break, bass and drums. Going into a quieter one
you get a turn. Rinse has to know what is coming: in a [song](#edit-again-song) it always does; by hand, press the scene's
key early enough, with WHEN on 4 or 8 bars.

### EDIT again: RADIO

<p align="center"><img src="img/screen-radio.png" width="240" alt="The RADIO page: AIR on, LONG 8, STAT and DRFT, over a mast on a roof, ON AIR, the scene playing and the next"></p>

Rinse by itself, a pirate station heard from a few streets away. It goes from scene to scene, for as long as you leave it.

| Knob | Setting | What it does |
| --- | --- | --- |
| 1 | AIR | **ON**: it plays. It needs two scenes kept, or it says KEEP TWO. **OFF**: the scene playing plays on |
| 2 | LONG | How many bars it stays with a scene: 8, 16, 32 or 64 |
| 3 | STAT | The hiss, and how deep the music sinks into it when the signal slips. 0: a clean signal |
| 4 | DRFT | How far the pitch of it all sways, up to about 20 cents. 0: steady |

- **The next scene** is any you have kept but the one playing, on the bar, with its build or fills if it has them. The chop
  changes now and then, even with EDIT on LOCK.
- **About one scene in six** gets a [rewind](#rewind).
- **To take it back**, press a scene's key, or turn PRESETS: that scene comes in and the RADIO is off.
- It changes none of your scenes and writes nothing. The SONG rests while it is on. It is off at every power-on.
- Over MIDI and to crow go the notes alone: the hiss and the drift are the FM-1's sound only.

### FX: SOUND

| Knob | Setting | What it does |
| --- | --- | --- |
| 1 | TUNE | The break's pitch, -12 to +12 semitones. A slice still lasts an eighth |
| 2 | BITS | **8** or **4**: the break as 8-bit mu-law, or as 4-bit ADPCM (grittier) |
| 3 | CRSH | Crunch: fewer bits and a lower rate |
| 4 | ECHO | How much comes back from the echo. THROW and SPACE send into it |

### FX again: REVERB

<p align="center"><img src="img/screen-reverb.png" width="240" alt="The REVERB page: RVRB, TAIL, RBRK and ECHO over the break's slices and the bass line"></p>

A long, dark wash, for the pad first of all. It is off at power-on, and each scene has its own.

| Knob | Setting | What it does |
| --- | --- | --- |
| 1 | RVRB | How much goes in. 0: none |
| 2 | TAIL | How long it rings: 0.6 to 14 seconds |
| 3 | RBRK | How much of the break goes in as well. A little puts it in the same room; 0 keeps it dry |
| 4 | ECHO | How much echo comes back, the same knob as on SOUND. The echo goes into the reverb a little |

RVRB turns what goes in, not what you hear coming out. So a breakdown's wash rings on over the drop, even if the drop's scene
has none, for as long as that scene's TAIL says. TURNS' GAP is still a silence. The bass and the DRUMS stay dry, and the
reverb has no low end, so the kick and the bass keep their place.

> **Try this**, for the atmospheric jungle of the mid 90s: BPM 160 to 165; on MIX, PAD 14 or so; on PAD, CHRD **MIN9** or
> **MAJ7** and SWEL 14; on VOICE, SND **STRNG** or **GLASS** and SPRD 18; on CHORDS, PROG **16** at **4BAR**; RVRB 12, TAIL 15,
> RBRK 5. A light CHOP, the 808 on LONG with little drive, and SWEP 6 over **8BAR**.

### FX a third time: PERFORM

<p align="center"><img src="img/screen-perform.png" width="240" alt="The PERFORM page: BLND, KEYS, FILT and ECHO over four boxes, A held alone, B and C struck through, the drums, and the eight scenes under them"></p>

For playing Rinse live: the three breaks, the DRUMS and the scenes under your hands. FX comes back to the page you left it on.

| Knob | Setting | What it does |
| --- | --- | --- |
| 1 | BLND | From break A through B to C. It turns BRKA, BRKB and BRKC on BREAKS |
| 2 | KEYS | The break the white keys play on the other pages |
| 3 | FILT | A filter on the break: left closes it from the top, right from the bottom, **OFF** in the middle |
| 4 | ECHO | How much echo comes back |

| White keys | What they do |
| --- | --- |
| 1-4, held | **Only** break A, B, C, or the DRUMS. The pattern goes on in that break from the next step; let go, and all are back |
| 5-8 | A, B, C or the DRUMS **off**; again, back. Kept with a scene |
| 9-16 | Scenes 1-8, as on SCENES. With SAVE held: kept there |

The black keys are the moves, as everywhere.

### FX a fourth time: MACROS

<p align="center"><img src="img/screen-macros.png" width="240" alt="The MACROS page: four knobs, and under each the settings it turns"></p>

Four knobs that each turn up to four settings together. At power-on: **MAC1** more chop, rolls and gaps; **MAC2** crunch
and drive; **MAC3** pad, its cutoff and echo; **MAC4** more drums, hats and turns.

A macro moves its settings only while it turns, so you can still change any of them by hand. The four, and what they turn,
are kept with each scene.

### FX a fifth time: MAP

What each macro turns.

| Knob | Setting | What it does |
| --- | --- | --- |
| 1 | SLOT | **1A** is MAC1's first setting, **4D** MAC4's last |
| 2 | SET | The setting. Fully left: none |
| 3 | FROM | Where it is with the macro fully left. You hear it as you turn |
| 4 | TO | Where it is with the macro fully right. It can be below FROM |

A macro can turn any setting of the sound but LINE, PHRS and another macro.

### SEQ: TIME

| Knob | Setting | What it does |
| --- | --- | --- |
| 1 | BPM | The tempo, 40 to 200. A MIDI clock overrides it |
| 2 | HALF | Halftime, on until you turn it off |
| 3 | KEY | The bass and pad's key, a minor key: C to B (FM: F minor) |
| 4 | MOVE | The harmony moves away and home: **OFF**, every **2BAR**, **4BAR** or **8BAR**. It rests while PROG on [CHORDS](#seq-again-chords) is on |

The break plays at its own pitch at its own tempo (136 BPM for the built-in one); faster, it is higher, as on a
sampler.

### SEQ again: CHORDS

<p align="center"><img src="img/screen-chords.png" width="240" alt="The CHORDS page: PROG on 1637, CBAR, CBAS and SLOT over four boxes, F minor seventh, C sharp major seventh, G sharp major seventh and D sharp seventh, the second playing"></p>

The pad's chords in an order, a ready-made one or your own. Each scene keeps its own, and starts on its first chord as it
comes in, so in a [song](#edit-again-song) the breakdown and the drop can each have theirs.

| Knob | Setting | What it does |
| --- | --- | --- |
| 1 | PROG | **OFF**, a ready-made one (**16**, **17**, **14**, **1637**, **1674**, **1467**, **1763**, **1645**, **1375**, **6717**, **1147**, **6451**), or **OWN** |
| 2 | CBAR | How long each chord lasts: 1, 2, 4 or 8 bars |
| 3 | CBAS | The bass: **FOLO** goes with the chords, **ROOT** stays home under them |
| 4 | SLOT | Which of your own chords the next key sets |

The numbers are the chords' places in the key: 1 is home, and in F minor 1637 is F minor, C sharp, G sharp, D sharp. CHRD on
[PAD](#env-pad) says what kind they are, and the boxes name them. The one playing is solid.

**Your own**, up to eight: each white key puts in the chord on that note of the key and goes on to the next, and PROG turns to
OWN. Stopped, you hear it as you press. **SAVE + REC** takes SLOT's chord out, **SAVE + OCT-** undoes.

You hear the chords with PAD up on MIX, and the bass moves with them even without. A white key on the PAD pages still sets a
chord by hand, until the next one is due. EVOL works on top.

### SEQ again: GROOVE

<p align="center"><img src="img/screen-groove.png" width="240" alt="The GROOVE page: SWNG at 66%, SBRK on, the tempo and HALF, over a bar's sixteenths, every other one late"></p>

| Knob | Setting | What it does |
| --- | --- | --- |
| 1 | SWNG | How late every other 16th comes, from **50%** (straight) to **75%**. 66% is a triplet feel |
| 2 | SBRK | **ON**: the hits inside the break's slices come late too. **OFF**: the break keeps its own feel |
| 3 | BPM | The tempo, as on TIME |
| 4 | HALF | Halftime, as on TIME |

SWNG moves the drums, your bass steps, the pad's pulses and the rolls together. A break has a feel of its own already, so
try SBRK both ways. At HALF, or with TUNE well down, the break keeps its own feel either way. Scenes keep both knobs.

**Tap the tempo:** hold **SAVE** and tap **REC** in time, on any page but SONG and CHORDS. It takes over from the second tap, and more
taps make it steadier. While a MIDI clock comes in, the clock sets the tempo.

### ARP: BASS

| Knob | Setting | What it does |
| --- | --- | --- |
| 1 | LINE | **KICK**: the root under every kick. **LONG**: a note a bar left to ring, sometimes a slide in at the end. **RIFF**: on the kicks, moving through the scale. **STEPS**: your own, from BSTEP |
| 2 | PHRS | STEPS' length: **1BAR**, **2BAR**, **4BAR**. Turned up, the bars there are copied on |
| 3 | WNDR | How often the made line leaves the root (0: never) |
| 4 | DENS | How many notes the made line plays |

KICK, LONG and RIFF are made from the chop: a new chop, a new line, and LOCK keeps it. Turn LINE past STEPS twice to
clear your steps (CLEAR? then CLEARED); SAVE + OCT- brings them back.

### ARP again: 808

| Knob | Setting | What it does |
| --- | --- | --- |
| 1 | DEC | How long a note rings |
| 2 | SLID | How long a slide takes |
| 3 | PNCH | The attack's knock |
| 4 | DRIV | Drive |

### ARP a third time: TONE

| Knob | Setting | What it does |
| --- | --- | --- |
| 1 | TONE | Dark to bright |
| 2 | DUCK | How far the break ducks under each bass note |
| 3 | ACNT | How much louder an accented note is |
| 4 | OCT | The bass an octave down or up, -1 to +1 |

### ARP a fourth time: REESE

<p align="center"><img src="img/screen-reese.png" width="240" alt="The REESE page: BSND on REESE, DETN, SWIM and SUB over the break's slices and the bass line"></p>

The bass's other sound: three saws a little apart that beat against each other, over a clean low note. Where the 808 is a
round note that fades, this one is rough, moves by itself and holds, so it suits LONG and your own long steps.

| Knob | Setting | What it does |
| --- | --- | --- |
| 1 | BSND | **808** or **REESE** |
| 2 | DETN | How far apart the saws are. A little: slow and wide. A lot: fast and sour |
| 3 | SWIM | How far its filter moves by itself, round where TONE is. 0: still. The next page has how fast |
| 4 | SUB | The clean low note under it, always in the middle. 0: the saws alone |

DETN, SWIM and SUB do nothing on 808. The knobs on 808 and TONE shape the reese as well, a few of them differently:

- **DEC** goes from plucked to as good as endless, while the note is held.
- **PNCH** is a much smaller drop.
- **DRIV** drives the saws and leaves the low note clean.
- **TONE** is the cutoff of its low-pass.

Each scene keeps its own, so a breakdown can be on the 808 and the drop on the reese.

### ARP a fifth time: SWIM

<p align="center"><img src="img/screen-swim.png" width="240" alt="The SWIM page: SRAT on 1/4, SWIM, TONE and DRIV over the break's slices and the bass line"></p>

The reese's filter moving by itself, with all it takes on one page. SRAT and SWIM do nothing on 808.

| Knob | Setting | What it does |
| --- | --- | --- |
| 1 | SRAT | How fast. **FREE**: slowly, by itself, never quite the same twice. Or in time, a swing every **4BAR**, **2BAR**, **1BAR**, **1/2**, **1/4**, **3/16**, **1/8** or **1/16** |
| 2 | SWIM | How far, up to an octave and a half each way. 0: still. The same knob as on REESE |
| 3 | TONE | The cutoff it swings round. The same knob as on TONE |
| 4 | DRIV | The drive. The same knob as on 808 |

In time, each swing starts at its darkest, on the bar, so a locked chop sounds the same each time round. **3/16** starts over on
each bar. **2BAR** and **4BAR** count from PLAY, or from where a scene came in. In halftime they all take twice as long. Stopped, a
swing starts with the key you hold.

### ARP a sixth time: BSTEP

<p align="center"><img src="img/screen-bstep.png" width="240" alt="BSTEP: the bass steps as a ring, a bar a turn"></p>

The bass steps, as Soft Wax's: a ring, a bar a turn, a step a sixteenth (or a 32nd with OCT- held). It turns
clockwise, with STEP and as it plays, so what comes next is to the left of the top. Stopped, a step's note sounds
where STEP comes to rest. The made line shows dim in it until you write your own.

| Knob | Setting | What it does |
| --- | --- | --- |
| 1 | STEP | Which step. OCT- held: in 32nds |
| 2 | NOTE | Its note; fully left, none |
| 3 | LEN | How long it is |
| 4 | FEEL | Plain, accented, a slide, or both |

A white key places its note on the step; pressed again, it plays it again. Another key changes the note, and
**SAVE + OCT-** takes back the last change. **REC** on any BASS page records the keys as
you play them, from PLAY, and LINE turns to STEPS.

### LFO: DRUMS

<p align="center"><img src="img/screen-drums.png" width="240" alt="The DRUMS page: DRUM, FILL, FEEL and FOLO, with the break's slices and three lanes of kick, snare and hats under them"></p>

A second set of drums under the break, made by the FM-1 and written for drum and bass: a kick with weight, a snare and
hats. They play from a map, as Tessera's ATLAS does. The three lanes on the screen are the kick, the snare and the hats.

| Knob | Setting | What it does |
| --- | --- | --- |
| 1 | DRUM | Their level, all three. 0: no drums but the break |
| 2 | FILL | From the bare pattern to the full one. It only ever adds hits |
| 3 | FEEL | The kind of pattern: **HALF** (halftime), **2STEP**, **GHOST** (two-step with ghost notes), **ROLL**, **JUNGL**, **STEP** (steppers). Between two, some of both: ROL+2 is halfway from ROLL to JUNGL |
| 4 | FOLO | Who says when. **MAP**: their own pattern. **KICK**: the kick sits under each kick of the break, chops, rolls and your keys too. **ALL**: the snare follows the break's snares as well |

While the kick sounds, the break gives up its own low end, and the bass and the pad dip, so the kick isn't blurred.
DROP and STUTTER leave the map's drums out; MUTE BREAK leaves them playing alone.

### LFO again: KICK

| Knob | Setting | What it does |
| --- | --- | --- |
| 1 | KICK | Its level |
| 2 | KTUN | Where it lands, in hertz (43 to 102) |
| 3 | KDEC | How long it rings. Long runs into the 808 |
| 4 | HARD | Soft and deep, to clicking and driven. Small speakers need some |

### LFO a third time: TOPS

| Knob | Setting | What it does |
| --- | --- | --- |
| 1 | SNAR | The snare's level |
| 2 | STON | The snare's tone, fat to cracking |
| 3 | HATS | The hats' level |
| 4 | HDEC | The hats, shut to open |

### ENV: PAD

| Knob | Setting | What it does |
| --- | --- | --- |
| 1 | CHRD | The chord: **MIN**, **7TH**, **9TH**, **SUS**, **5TH**, **M11**, **MIN9**, **MAJ7**. The last two keep one shape on every root, in the key or not, as old jungle's sampled chords do |
| 2 | CUT | The low-pass's cutoff, from dark (250 Hz) to open (8 kHz) |
| 3 | RESO | Its resonance: a peak at the cutoff, 0 for none |
| 4 | SWEL | How slowly it swells in and fades |

A white key on any PAD page sets the chord's root: a degree of KEY's scale. The pad's level is PAD on MIX.

### ENV again: VOICE

<p align="center"><img src="img/screen-voice.png" width="240" alt="The VOICE page: SND, NOTE, OCT and SPRD over the two bars, the pad's chord held under them"></p>

| Knob | Setting | What it does |
| --- | --- | --- |
| 1 | SND | **SAW**: two soft saws a note. **STRNG**: brighter and thinner, with vibrato. **GLASS**: clear tones with bells over them that come and go |
| 2 | NOTE | How many of the chord's notes, 1 to 4: the root, its fifth, then the rest from the bottom |
| 3 | OCT | -2 to +2 octaves |
| 4 | SPRD | How wide: mono, to the notes fanned out left and right |

### ENV a third time: PULSE

| Knob | Setting | What it does |
| --- | --- | --- |
| 1 | PLAY | **HOLD** the chord, **PULSE** all of it in time, or a note at a time: **UP**, **DOWN** or **RND** |
| 2 | RATE | How often: **1/16**, **1/8**, **3/16** (starting over on each bar), **1/4**, **1/2** or **1BAR**. Nothing on HOLD |
| 3 | GATE | How long it stays open each time |
| 4 | PDCK | How far the pad ducks under the kick |

### ENV a fourth time: SWEEP

| Knob | Setting | What it does |
| --- | --- | --- |
| 1 | SWEP | How far the cutoff opens from where CUT is, and back. 0: still |
| 2 | SBAR | How long one sweep takes: 1, 2, 4 or 8 bars |
| 3 | FALL | How far the pad's pitch slides down just before a drop: **OFF**, or 1 to 24 semitones |
| 4 | FBAR | How long the slide takes: **1/2** a bar, **1BAR**, **2BAR** or **4BAR** |

**The fall** is for the end of a breakdown: the whole chord sinks, slowly at first, and on the drop the pad is back in key at
once. As a [build](#edit-again-turns), it comes only before a scene that is **fuller** than the one playing: in a
[song](#edit-again-song) it always knows, and by hand press the scene's key early enough. If BILD leaves a GAP, the pad is at
the bottom as the silence starts. Set it in the scene that leads to the drop. It is Rinse's own pad that falls: its notes over
MIDI, and on Just Friends and W/, stay where they are.

### ENV a fifth time: EVOLVE

<p align="center"><img src="img/screen-evolve.png" width="240" alt="The EVOLVE page: SEMI, GLID, EVOL and EBAR over the two bars, and under them the chord the pad holds now, C sharp major seventh, home"></p>

| Knob | Setting | What it does |
| --- | --- | --- |
| 1 | SEMI | The whole pad up or down, -12 to +12 semitones, out of the key too. It slides there without starting again. 0: in key |
| 2 | GLID | How slowly SEMI slides: **FAST**, then 120 ms to 6.4 seconds |
| 3 | EVOL | How far and how often the chord wanders by itself. 0: off |
| 4 | EBAR | How many bars until it is home again: 4, 8 or 16 |

EVOL works on the bar lines while Rinse plays. The first bar of every 4, 8 or 16 is always the chord itself (home), and the
last stays close to it. The higher EVOL is, the more bars move, and the further:

- **1 to 5:** the same chord, voiced higher or lower.
- **6 to 10:** also a colour: its third a step up or down, or its root up to the ninth (not on MIN9 and MAJ7).
- **11 to 15:** also the whole chord a third up or down the key.
- **16 to 20:** also a fourth or a fifth up, or a step down.

It keeps to the key, and leaves out a note that would rub against the bass's root. The page names the chord as it is now, and
says **HOME** or **MOVED**. A white key brings it home, on that key's chord. It plays the same way each time from PLAY.
It works on top of MOVE and PROG (SEQ), which move the bass as well.

> **Try this:** a dark, slow pad, and SEMI down 1 for two bars before a drop, then back to 0. GLID sets how long it leans.

The pad's notes over MIDI, and on Just Friends and W/, follow NOTE, OCT, PLAY, SEMI and EVOL. SEMI changes those notes at once, without the slide.

### GLO: MIDI

| Knob | Setting | What it does |
| --- | --- | --- |
| 1 | CLK | MIDI clock out, OFF or ON |
| 2 | SLCE | Where the slices go: **LOCAL** (Rinse's own sound), **ALL** or a device by its name (MIDI alone), or **+** and a device (both) |
| 3 | CH | The slices' channel |
| 4 | MAP | **OCTA**: slices as notes 12-27, the Octatrack's SLICES map (OS 1.40 on). **PADS**: 36-51 for A, 52-67 for B, 68-83 for C, for a sampler's pads |

### GLO again: PARTS

| Knob | Setting | What it does |
| --- | --- | --- |
| 1 | BASS | Where the bass goes, as SLCE |
| 2 | CH | Its channel |
| 3 | PAD | Where the pad goes |
| 4 | CH | Its channel |

### GLO: LANES, LANE 2

<p align="center"><img src="img/screen-lanes.png" width="240" alt="The LANES page: DRUM, LANE and NOTE"></p>

The DRUMS (the made ones, not the break) over MIDI, each hit on a lane of its own.

| Page | Knob | Setting | What it does |
| --- | --- | --- | --- |
| LANES | 1 | DRUM | Where they go, as SLCE |
| LANES | 2 | LANE | **GM1-GM16**: all on that channel, as General MIDI's notes: kick 36, snare 38, hats 42. **1-3** to **14-16**: a channel each, kick, snare, hats. **OWN**: LANE 2's channels |
| LANES | 3 | NOTE | The note each sends with a channel each. **AUTO**: 36 for an Analog Rytm on USB HOST, else 60 |
| LANE 2 | 1-3 | KICK, SNAR, HATS | Each one's channel, while LANE is OWN |

What plays them doesn't matter: the map, FOLO, a turn or a build. DRUM on DRUMS at 0, or a drum's own level at 0, sends
nothing.

### GLO: FADERS

<p align="center"><img src="img/screen-faders.png" width="240" alt="The FADERS page: FADR, CC, SET and IN over sixteen faders"></p>

Sixteen links from a MIDI fader to a setting, a macro or a move. They are ready for a 16n or 16nx as it comes (CC 32-47),
on USB HOST, from a computer, or on the TRS MIDI IN:

| Faders | Settings |
| --- | --- |
| 1-4 | BRK, BASS, PAD, DRUM: the levels |
| 5-8 | MAC1 to MAC4 |
| 9-12 | CHOP, ROLL, FILT, ECHO |
| 13-16 | BRKA, BRKB, BRKC, and the pad's CUT |

| Knob | Setting | What it does |
| --- | --- | --- |
| 1 | FADR | Which of the sixteen. Move a fader and the page goes to it |
| 2 | CC | The CC it listens to, on any channel |
| 3 | SET | What it moves. Fully left: **OFF**. Past the knobs, the black keys' moves, held from halfway up |
| 4 | IN | The last CC that came in |

**Learn:** hold SAVE on this page and move a fader: its CC goes to the link shown. The links are the FM-1's, not a scene's, and
are kept at power-off once you have a scene.

### GLO: CROW, CROW 2, CROW 3

With USB HOST on (SAVE + SEQ) and a monome crow on the FM-1's USB, directly or on a powered hub:

| Page | Knobs | What they do |
| --- | --- | --- |
| CROW | OUT1-4 | Each output: **CLOCK**, **BEAT**, **BAR**, **KICK**, **SNARE**, **HATS**, **SLICE** (a pulse each), **BTRIG** (a pulse each bass note), **ROOT** or **BASS** (pitch at 1 V an octave) |
| CROW 2 | IN1, IN2 | crow's inputs: move any sound knob, or hold a move |
| CROW 2 | JF, W/ | Just Friends and W/ over crow's ii: **OFF**, the **BASS** or the **PAD** |
| CROW 3 | JF, W/ | Their octaves, -2 to +2 |

All OFF at power-on, so crow's own script plays on until you set one.

### HOME held: the settings

What you set once and leave alone, in one list. HOME held again, HOME tapped, OCT- or any page's button leaves it. PLAY and the keys play on.

<p align="center"><img src="img/screen-settings.png" width="240" alt="The settings: COLOUR, DAY OR NIGHT, LIGHTS, SCREEN OFF, BATTERY, USB HOST, MIDI + CROW, FADERS, ABOUT"></p>

| Control | What it does |
| --- | --- |
| SELECT, PRESETS or KNOB 1 | Up and down the list |
| KNOB 2 | The row's value |
| OCT+ | Tapped: the next value, or into MIDI, FADERS, MONITOR or ABOUT. Held: help |
| OCT- | Back to the page |

| Row | What it is |
| --- | --- |
| COLOUR | The inks, as SAVE + OCT+ |
| DAY OR NIGHT | As SAVE + GLO |
| LIGHTS | The unlit buttons' glow, as SAVE + LFO |
| SCREEN OFF | **NEVER**, or after **5**, **15**, **30** or **60 MIN** untouched. The sound, MIDI and crow go on. The first touch only brings the screen back. It stays on while REC is on |
| BATTERY | **LOW**, **1** to **3 BARS**, or **USB**. BATTERY LOW comes up once when it is nearly empty |
| USB HOST | As SAVE + SEQ. OFF at every power-on |
| MONITOR | The last MIDI message in and out, but the clock's pulses; what is on the USB port; the last line to crow and from it |

COLOUR to SCREEN OFF are kept by themselves once you have a scene; until then the foot says KEEP A SCENE FIRST.

<p align="center"><img src="img/screen-monitor.png" width="240" alt="MONITOR: a CC in, a note out, the USB port, and a line to and from crow"></p>

**MONITOR** is the place to look when something is silent: a note shows with its velocity, a CC with its value, each with its channel.

### GLO: ABOUT

The last page: which build this is, the audio's load and the credits. KNOB 1 right, or SELECT turned on, shows a code that opens this manual on
your phone; right again, the maker's mark, a herdboy riding an ox home and playing his flute, cut into the break's
sixteen slices. Left goes back.

<p align="center"><img src="img/screen-about.png" width="240" alt="ABOUT: the herdboy on his ox, chopped into sixteen slices"></p>

## MIDI

**In** (USB, and the TRS MIDI IN): the clock, Start, Stop, and Continue from a Song Position: press play in the middle of a
track in your DAW and Rinse joins at that bar and step, on the SONG's row there. Notes on the bass's channel (PARTS) play the bass, on
the pad's hold its chord, and on any other play the slices (12-27 or 36-51). A CC with a link on [FADERS](#glo-faders) moves that: 32-47 at power-on. The others from CC 20 up move the sound's knobs in
order (CHOP 20, ROLL 21, GAPS 22 .. PDCK 51, with ECHO 27 and STUTTER's rate 31, then the drums', DRUM 52 .. HDEC 63); 70-73 are BEND,
MANY, FLIP and SBND, 74-81 BRKA to KEYS, 82-85 TURN to GAP, 86-95 the pad's RESO, SND, NOTE, OCT, SPRD, PLAY, RATE, GATE, SWEP and SBAR, 96 FILT, 97-100 MAC1 to MAC4, 101 SEMI; CC 102-110 hold the moves (THROW to HALF) from 64 up; 111-119 are GLID, EVOL, EBAR, FALL, FBAR, BSND, DETN, SWIM and SUB. PROG, CBAR, CBAS, SRAT, RVRB, TAIL, RBRK, SWNG and SBRK have no CC of their own; FADERS and the macros reach them.
Program changes 1-8 bring in the scenes.

**Out**: the clock if CLK is on, and the slices, bass and pad each where MIDI and PARTS send them.

**USB HOST** (SAVE + SEQ): the FM-1's USB-C port becomes a host for up to four USB MIDI devices on a powered hub, and
for crow. Each device shows by its name on MIDI and PARTS. On ABOUT, KNOB 1 from the words goes to what the port found:
the devices by name, then the hub port by port (KNOB 2 scrolls).

## Your own breaks

The [break editor](https://rastapopolix.github.io/rinse/editor/) cuts a break of your own in the browser and puts it in
the place of A, B or C: sent to the FM-1 and played at once, kept there if you like, or installed with Rinse. Nothing is uploaded anywhere: the file stays on your computer.

1. **Open a recording**: WAV, AIFF, MP3, FLAC, whatever your browser plays. Mono or stereo, any rate.
2. **Mark the loop**: the editor finds two bars in the recording, however long it is. If it has the tempo wrong, type
   the right one in TEMPO, or drag that number up or down (Shift: finer): the start stays put and the end moves. Or do it by hand, over two bars (or one: it plays twice), and the tempo follows: drag the
   yellow bar over the picture to move the loop, its white ends to size it. LOOP IT plays the loop while you do. The
   wheel zooms, dragging the picture scrolls. In a break of four bars, << LOOP and LOOP >> step from two to the other two. With the picture clicked, the arrow keys work as on Live's loop brace.
3. **Check the slices**: sixteen, an eighth each. Drag a marker onto its hit, or press SNAP TO HITS to move each to
   the nearest one. Click a slice's letter for what it starts with: K (kick), S (snare) or H (hat or ghost).
4. **Listen**: PLAY STRAIGHT plays it as Rinse will hear it (8-bit), a click on one of its slices just that one; TRY IN THE SIMULATOR plays it in Rinse in the
   browser, chopper and all.
5. **Put it in a place**: PUT IT HERE beside A, B or C. The three rows say what will be installed. Open another recording
   for the next place; a place you leave keeps the built-in break, and BUILT-IN puts it back.
6. **Send it**: SEND beside A, B or C plays that break on the FM-1 at once, over USB, without an install. See
   [Sending a break](#sending-a-break).
7. **Install**: GO TO INSTALL, and Rinse is sent to the FM-1 with your breaks. SAVE A COPY downloads one as a `.rinse`
   file, to pick on the install page another day.

The break becomes 16 slices of 4,864 samples at 22.05 kHz: each slice is stretched or squeezed to fit, so it plays in
time at any tempo and keeps its pitch at the break's own. To go back to a built-in break, press
THE BUILT-IN ONE beside it on the install page and install again.

### Sending a break

SEND is for trying breaks: change something in the editor, PUT IT HERE, SEND, and hear it on the FM-1.

- **Rinse can go on playing.** The slices change as they arrive. The FM-1 shows how far it is, then **NEW A**, **NEW B** or
  **NEW C**.
- **Turn it up:** if you don't hear B or C, turn up its knob on [BREAKS](#sel-breaks).
- **It lasts until you switch the FM-1 off.** Then the break you installed is back, unless you [keep it](#keeping-a-sent-break).
  INSTALLED ONES BACK in the editor brings all three back without switching off.
- **If the cable comes out halfway,** Rinse says LOST after a few seconds and plays the installed one again.
- **BITS at 4** makes a sent break 4-bit, and it stays so: the FM-1 has no room for both. For 8-bit again, turn BITS back and
  press SEND once more. A kept one goes back to 8-bit by itself.
- **USB HOST has to be off** (SAVE + SEQ), and no other app or page can be using the FM-1's MIDI port.

### Keeping a sent break

KEEP WHAT I SENT, in the editor, keeps the breaks you sent on the FM-1. They are there at power-on, and they stay when you
update Rinse. Stop PLAY first. Each takes a few seconds: leave the FM-1 on and the cable in.

**If you also use Tessera on this FM-1, back up its projects first.** A kept break goes where Tessera saves a project:

| Kept break | Takes the place of |
| --- | --- |
| A | Tessera's project D |
| B | Tessera's project C |
| C | Tessera's project B |

- Tessera's project A is never touched, and your Rinse scenes aren't either.
- The editor asks before it replaces anything saved there. What it replaces is gone for good.
- It works the other way too: saving that project in Tessera, Tessera MIDI or Melodee can replace the kept break. Rinse then plays the
  installed one.
- A break of yours that you install afterwards, in the same place, plays instead of the kept one.
- INSTALLED ONES BACK takes the kept ones off the FM-1.
- Switched off halfway through keeping? That break isn't kept, and the installed one plays. Send it again.

Use recordings you're allowed to use: your own, or ones whose licence lets you.

## Something wrong?

- **MIDI does nothing:** HOME held, MONITOR. If what you send shows under MIDI IN, it arrives: check its channel on PARTS.
- **No sound:** PLAY lit? MIX's BRK up? The BRK mute (POLY) off?
- **The install stops:** hold **OCT-** alone while you switch on (the update mode), then press Install again.
- **Back to Tessera:** Tessera's [web installer](https://rastapopolix.github.io/tessera/webapp/installer/), as usual.
