/* SPDX-License-Identifier: GPL-3.0-only
 * Rinse: a break cut into slices, played, chopped and layered with a sub, for the M-VAVE FM-1 (on Tessera's platform).
 * rinse.h: the engine. Float and no libm; the sine is a table made at the start. Everything the audio interrupt runs
 * is RN_HOT (from RAM on the FM-1). The break plays from RAM as 8-bit mu-law, whichever way it was stored. */
#ifndef RINSE_H
#define RINSE_H
#include <stdint.h>
#ifndef RN_HOT
#define RN_HOT
#endif
#define RN_BLOCK 32
#define RN_SR 44100
#define RN_STEPS 16u                    /* the pattern: 2 bars of eighths, a slice a step */
#define RN_ECHO 16384u                  /* the echo: 0.74 s at 22.05 kHz, mono */

/* one step of the chop: which slice, how many times in the step (1: once), backwards, left out, each roll hit higher */
typedef struct { uint8_t slice, rolls, rev, gap, rise; } RnStep;

typedef struct {
    int32_t slice, at, len;             /* the slice; where in it, and its length, source samples */
    uint32_t fr, rate;                  /* Q16: between samples; source samples an output sample */
    float gain, env, denv;              /* denv: the fade each sample, <0 going, >0 coming, 0 there */
    uint8_t on, rev, send, key;         /* key: 0 the pattern's, 1 + slice a white key's */
} RnVoice;
#define RN_VOICES 8

typedef struct {
    /* what the knobs set (the main loop writes, the audio reads) */
    volatile uint8_t chop, rolls, gaps; /* 0 .. 20 */
    volatile uint8_t every;             /* EDIT EVERY: 0 .. 3 = 1, 2, 4, 8 bars; 4 LOCK */
    volatile uint8_t crunch, echo;      /* 0 .. 20 */
    volatile uint8_t brk_level, sub_level;
    volatile int8_t tune;               /* semitones, apart from the tempo */
    volatile uint8_t half;              /* HALFTIME */
    volatile uint8_t stutter_div;       /* a stutter's length: 0 .. 4 = 1/8, 1/16, 1/16T, 1/32, 1/64 */
    /* the moves: held (1) or not */
    volatile uint8_t h_stutter, h_rev, h_drop, h_crunch, h_pitch, h_filter, h_space, h_half;
    volatile uint8_t mute_brk, mute_sub;
    volatile uint8_t throw_next;        /* THROW: the next snare into the echo */
    volatile uint8_t throw_was;         /* (thrown: the screen says so) */
    volatile uint8_t play, restart;
    volatile uint32_t f16;              /* a 16th: output frames, Q8 */
    volatile uint32_t keys;             /* white keys down: a bit a slice */

    /* the audio's own */
    const uint8_t *data;                /* RAM: BRK_N of mu-law */
    int16_t *echo_mem;
    RnVoice v[RN_VOICES];
    RnStep plan[RN_STEPS];
    uint32_t seed, bars;                /* bars: counted since PLAY */
    uint32_t q8, step, hit, hits;       /* into the step (frames, Q8); the step; its roll hits played, and in all */
    uint32_t key_q8[16], keys_was;
    uint32_t st_q8, st_slice, st_was;   /* the stutter's clock, slice, on */
    uint8_t dropped, pat_now;           /* DROP: the break away until the next bar; pat_now: the slice sounding */
    float glide, lp, hp_f, hp[4], duck; /* PITCH's fall; the filters' states */
    float sub_ph, sub_env, sub_f;
    float crush_h; uint32_t crush_n;
    uint32_t ew; float e_lp, e_hp, e_up, e_fb;
    uint32_t sync, pulse;               /* following a MIDI clock: pulses move the steps */
    /* for the screen */
    volatile uint8_t head, head_rev, head_roll, voices;
    volatile uint32_t head_ph;          /* 0 .. 255 through the slice sounding */
} Rinse;

void rinse_init(Rinse *r, const uint8_t *data, int16_t *echo_mem);
void rinse_block(Rinse *r, float *L, float *R);         /* RN_BLOCK frames */
void rinse_plan(Rinse *r);                              /* the chop from seed, CHOP, ROLLS, GAPS (the same: the same chop) */
void rinse_pulse(Rinse *r);                             /* a MIDI clock pulse (24 a beat) */
void rinse_decode4(const uint8_t *ad, uint8_t *mu, uint32_t from, uint32_t to);   /* 4-bit blocks from .. to into mu-law */
#endif
