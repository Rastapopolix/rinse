/* SPDX-License-Identifier: GPL-3.0-only
 * Soft Wax: the pad. A held bed under the stabs: the stab's chord (its lowest PAD_NOTES notes), each note two slightly
 * detuned saws, one 12 dB low-pass on the sum, a slow swell in and out. It follows each played chord (not ANSWER's
 * repeats): notes that stay go on sounding, notes that leave fade, new ones swell in. A while after the last stab
 * (keep, the app's: two bars) it lets go. OCTAVE and PITCH's semitones move it as a whole
 * (shift), gliding over GLIDE. SPREAD: its width (each note's saws to the sides, the notes fanned, more detune).
 * Dry, with its own send into the reverb; not into the echoes (they stay the stab's). Made at half the rate (the
 * delay's), then interpolated: it is dark, and that halves its cost. Idle (nothing sounding): nothing. */
#ifndef SOFTWAX_PAD_H
#define SOFTWAX_PAD_H
#include "dsp.h"

#define PAD_NOTES 4                                       /* the chord's notes it plays, the lowest */
#define PAD_GAIN 0.016f   /* each note's level at LEVEL 20 (was 0.03: Theo 2026-12-20, its top far over the other parts; now 5.5 dB down, just under the stabs) */
#define PAD_V (2 * PAD_NOTES)                             /* each, and one fading out as a chord moves on */

typedef struct {
    float note;                                           /* the chord's note (MIDI), before shift */
    float ph[2], inc[2];                                  /* the two saws' phases, and their steps this block */
    float env, gate;
    float pe;                                             /* PAD PLAY's own envelope: open 1, shut 0 (HOLD: 1) */
    float lf[2];                                          /* STRINGS' vibrato, a saw each; GLASS's shimmer: phases */
    float lr[2];                                          /* .. their rates (pad_init) */
    float mo[2];                                          /* .. this block's */
} PadVoice;

enum { PS_SAW, PS_STRINGS, PS_GLASS, PS_SOUNDS };           /* PAD SOUND, kept by number */
enum { PP_HOLD, PP_PULSE, PP_UP, PP_DOWN, PP_RND, PP_N };  /* PAD PLAY, kept by number: held; all at once; one at a time */
typedef struct {
    float level;                                          /* 0..1 (0: off; a chord then starts nothing) */
    float tone;                                           /* the cutoff: 0 dark (250 Hz) .. 1 open (4 kHz) .. 1.25 (8 kHz) */
    float reso;                                           /* its resonance: 0 none .. 1 (Q 7) */
    float tn, rs;                                         /* both as they are now (no zipper) */
    float shift;                                          /* OCTAVE and PITCH, semitones: where it glides to */
    float fall;                                           /* semitones on top, at once, its own voices only (Rinse's FALL: the notes that go out don't move) */
    float glide;                                          /* GLIDE: seconds to get there (0: ~50 ms, as before) */
    float spread;                                         /* SPREAD: 0 mono .. 1 wide (0.4: as before) */
    float swell;                                          /* the swell in, seconds (out: half as long again) */
    float send;                                           /* into the reverb, 0..1 */
    float move, mv;                                       /* PAD MOVE 0..1; the sweep now, added to tone (the app's, a block at a time) */
    float mt, ml, mp;                                     /* LFO on TONE (+-), LEVEL (a gain, 1: none), PAN (+-1): engine_side's */
    float duck, sc, dk;                                   /* PAD DUCK 0..1; the kick's level (engine_side); the dip now */
    int room;                                             /* the notes it may sound (an overload takes them first) */
    int max, max_was;                                     /* PAD NOTES: 1 .. PAD_NOTES (picked: the root, its fifth, then the lowest) */
    float want[PAD_NOTES]; int nwant;                     /* the chord's notes it was given: room back, they come back */
    int keep, keep_len;                                   /* samples left until it lets go; how long each stab gives */
    int track;                                            /* 1: follow the chords at LEVEL OFF too, silent (MIDI OUT +PAD) */
    PadVoice v[PAD_V];
    float sh, lvl;                                        /* shift and level now (glided a block at a time) */
    float lp[2][2];                                       /* the low-pass, each side: its two states */
    float drift;                                          /* the detune's slow wobble, its phase (0..1) */
    float y[2];                                           /* the last half-rate sample, each side (interpolated from) */
    Rng rng;
    int sound;                                            /* PAD SOUND */
    float hp[2];                                          /* STRINGS: the lows it leaves out, each side */
    float pa, pr, kh;                                     /* PLAY opening and shutting, STRINGS' low cut: set once (pad_init), so pad_block stays small: it is in the RAM the echoes use */
    int play, left, fresh;                                /* PAD PLAY; samples the notes stay open; opened this block already */
    float at;                                             /* the ARP's note now, as in want (PULSE: every one) */
} Pad;

void pad_init(Pad *p);
void pad_chord(Pad *p, const float *notes, int n);        /* a chord played: the pad moves to it (and keeps on) */
void pad_retune(Pad *p, const float *notes, int n);       /* the chord's notes changed while it sounds: the same, no keep */
void pad_hold(Pad *p);                                    /* a chord still held: it keeps on */
void pad_off(Pad *p);                                     /* let go: it swells out */
int  pad_count(const Pad *p);                             /* the notes sounding (not fading) */
void pad_cut(Pad *p);                                     /* silent now, every note (PRESET LOAD MIX: once faded) */
void pad_shed(Pad *p, int max);                           /* down to max notes now (an overload), the highest go */
void pad_room(Pad *p, int room);                          /* room back after an overload: the chord's notes back in */
void pad_step(Pad *p, uint32_t n, int hold);              /* PAD PLAY's nth step: open for hold samples */
int  pad_open(const Pad *p, float note);                  /* is this note open now (PAD OUT, JF, W/ follow it) */
void pad_block(Pad *p, float *L, float *R, float *rv, int n);   /* adds into L, R and its send into rv (mono) */
#endif
