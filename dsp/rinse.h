/* SPDX-License-Identifier: GPL-3.0-only
 * Rinse: a break cut into slices, played, chopped and layered with a sub, for the M-VAVE FM-1 (on Tessera's platform).
 * rinse.h: the engine. Float and no libm; the sine is a table made at the start. Everything the audio interrupt runs
 * is RN_HOT (from RAM on the FM-1). The break plays from RAM as 8-bit mu-law, whichever way it was stored. */
#ifndef RINSE_H
#define RINSE_H
#include <stdint.h>
#include "pad.h"                        /* Soft Wax's pad (and its dsp.h) */
#ifndef RN_HOT
#define RN_HOT
#endif
#define RN_BLOCK 32
#ifndef RN_SR                                           /* (another rate: Andamento's 48000) */
#define RN_SR 44100
#endif
#define RN_STEPS 16u                    /* the pattern: 2 bars of eighths, a slice a step */
#define RN_ECHO 16384u                  /* the echo: 0.74 s at 22.05 kHz, mono */

/* one step of the chop: which slice, how many times in the step (1: once), backwards, left out, each roll hit higher */
/* ---- the break: one block in the image, fixed sizes, so the install page can put a break of your own in its place
 * (it finds the block by its first 16 bytes and checks the sizes; dsp/break_data.h is the built-in one) ---- */
#define BRK_SLICES 16
#define BRK_SLICE 4864                                  /* 22.05 kHz: an eighth at 136 BPM */
#define BRK_N (BRK_SLICES * BRK_SLICE)
#define BREAKS 3u                                       /* A, B and C: a slice's number is its break * 16 + its place */
#define BRK_ALL (BREAKS * BRK_SLICES)
#define BRK_BARS_A_SLICE 6                              /* the ring's bars a slice (the loudness through it) */
#define BRK_AD_N (155u * 256u)                          /* 4-bit IMA ADPCM: blocks of 256 B, 504 samples each */
typedef struct {
    char magic[16];                     /* "RINSE BREAK v1" */
    char name[12];                      /* shown on ABOUT; the editor's name for it */
    uint16_t bpm;                       /* its own tempo: played there, its pitch is as recorded */
    uint8_t version, spare;
    uint8_t cls[BRK_SLICES];            /* what each slice starts with: 0 kick, 1 snare, 2 hat or ghost */
    uint8_t ring[BRK_SLICES * BRK_BARS_A_SLICE];
    uint8_t mu[BRK_N];                  /* 8-bit mu-law */
    uint8_t ad[BRK_AD_N];               /* the same as 4-bit */
} RinseBreak;

typedef struct { uint8_t slice, rolls, rev, gap, bend, flip; } RnStep;   /* bend, flip: a roll's draws, against MANY and FLIP as it plays */
/* a step of the bass line: a degree of the minor scale from the harmony's root (RN_REST: none), slid into or struck */
#define RN_REST 127
typedef struct { int8_t deg; uint8_t slide; } RnNote;
#define CHORDS 8u                       /* the pad's chords: five of the key's own notes, M11, then two of one shape on every root */
#define PG_MAX 8u                       /* a progression's chords at most */
enum { PG_READY = 12, PG_OWN };         /* kept by number: any more go after OWN */
enum { LINE_KICK, LINE_LONG, LINE_RIFF, LINE_STEPS, LINE_N };
/* your own line, as Soft Wax's BSTEP keeps it: 4 bars of 32nds, each place a note as an interval from the bass's root
 * (v - BT_ROOT semitones; 0 none), 1 .. 16 16ths long, with a feel */
#define BT_BAR 32u
#define BT_MAX 128u
#define BT_ROOT 13
#define BT_TOP 37
enum { BF_ACCENT = 1, BF_SLIDE = 2 };

/* the bass. The 808: a sine with a pitch drop at the start, a long decay, slides, and drive for small speakers. The REESE:
 * three saws a little apart, beating, driven, under a low-pass that moves by itself, over the 808's own sine */
enum { BS_808, BS_REESE, BS_N };
typedef struct { float hz, to, ph, pe, env, amp, lp, duck, duck_to, vel; uint8_t held; int32_t left;
    uint8_t snd; float sw;                              /* which sounds now, and its way out and in as that changes (1: there) */
    float sp[3], sl[2], sm, st, lf[2][2], lh[2][2]; } RnBass;   /* the REESE: its saws' phases, its filter's two slow swings, where it has swung to (-1 .. 1), and 16ths since the note while stopped; left and right, the low-pass and the low cut */
#define RS_N 9u                         /* SRAT's values */
#define RB_DECAY(k) (0.12f * fm_exp2f((float)(k) * 0.35f))  /* its DEC, seconds: 0.12 .. 15, as good as held */
   /* left: frames until it lets go (0: held on) */

/* DRUMS (kit.c): a kick, a snare and hats of its own, under the break */
#define KIT_FEELS 6u
enum { KIT_MAP_ALL, KIT_KICK, KIT_ALL };                    /* FOLLOW: the map alone; the kick under the break's; the snare too */
typedef struct {
    float k_vel, k_ph, k_amp, k_p1, k_p2, k_n, k_hp, k_in, sc, lo, lo2;
    float s_vel, s_ph, s_ph2, s_amp, s_n, s_p, s_hp;
    float h_vel, h_amp, h_1, h_2;
    uint32_t k_hold, sc_hold, rng; int32_t at;                   /* at: the 16th of the two bars played last (-1: none) */
    uint8_t k_on, s_on, h_on;
} RnKit;

typedef struct {
    int32_t slice, at, len;             /* the slice; where in it, and its length, source samples */
    uint32_t fr, rate;                  /* Q16: between samples; source samples an output sample */
    float gain, env, denv;              /* denv: the fade each sample, <0 going, >0 coming, 0 there */
    uint8_t on, rev, send, key;         /* on: 2, ringing on in halftime; key: 0 the pattern's, 1 + slice a white key's */
    uint8_t sw, half;                   /* SWING: 1, its second half is to come late; 1: ringing on from its first half */
} RnVoice;
#define RN_VOICES 8

typedef struct { float in[RN_BLOCK / 2], lp[4], hp[2], y[2], sway, gate; uint32_t w, quiet; uint8_t on; } RnVerb;   /* the REVERB (verb.c): what goes in next block; its states; its way out under GAP's silence; ringing */

typedef struct {
    /* what the knobs set (the main loop writes, the audio reads) */
    volatile uint8_t chop, rolls, gaps; /* 0 .. 20 */
    volatile uint8_t every;             /* EDIT EVERY: 0 .. 3 = 1, 2, 4, 8 bars; 4 LOCK */
    volatile uint8_t crunch, echo;      /* 0 .. 20 */
    volatile uint8_t rverb, tail, rbrk; /* the REVERB: how much goes in, how long it rings, the break's share: 0 .. 20 */
    volatile uint8_t brk_level, bass_level, pad_level;  /* 0 .. 20 */
    volatile uint8_t brk_own, bass_own, pad_own;        /* 0: it plays elsewhere (MIDI alone), silent here */
    volatile uint8_t key, move;         /* 0 C .. 11 B; the harmony moves every: 0 never, 1 .. 3 = 2, 4, 8 bars */
    volatile uint8_t line, decay, slide, punch, drive, btone, bduck;     /* the bass: LINE_*, then 0 .. 20 */
    volatile uint8_t bsnd, rdet, rswim, rsub;           /* BS_*; the REESE's saws apart, its filter's own moving, the sine under it: 0 .. 20 */
    volatile uint8_t rrate;                             /* how fast that moving is: 0 by itself, 1 .. in time (RS_16) */
    volatile int8_t boct;
    volatile int8_t bk_shift;                           /* the bass's keys: octaves up or down */
    volatile uint8_t wander, density, accent;           /* the made lines' reach and business; how much softer than an accent the rest are: 0 .. 20 */
    volatile uint8_t phrase;                            /* STEPS: bars before it repeats, 1, 2 or 4 */
    volatile uint8_t bt_note[BT_MAX], bt_len[BT_MAX], bt_feel[BT_MAX];
    volatile uint8_t bt_skip, audition, aud_len, aud_feel;   /* a place just recorded (+ 1): not again this pass; a note to hear, v (0 none) */
    int32_t bt_at;                                      /* the place played last (-1: none) */
    volatile uint8_t chord, ptone, swell, pduck;        /* the pad: 0 .. 7 (CHORDS), then 0 .. 20 */
    volatile uint8_t prog, pgbar, pgbas;                /* the chord progression: 0 none, 1 .. the ready-made, PG_OWN yours; 1 << bars a chord; the bass: 0 goes with it, 1 stays on the key's root */
    volatile uint8_t pg_own[PG_MAX];                    /* yours: a degree + 1 each, 0 the end */
    uint32_t pg_at;                                     /* the chord it went to last (+ 1; 0: none), so a white key's holds until the next */
    volatile uint8_t preso, psound, pnotes, poct, pspread, pplay, prate, pgate, psweep, psbars;   /* its resonance, 0 .. 20; PS_*; notes - 1; octaves + 2; 0 .. 20; PP_*; how often it opens (PP_16) and how long; the sweep's reach, 0 .. 20, and 1 << bars */
    volatile int8_t psemi;                              /* the whole pad this many semitones off, out of the key too */
    volatile uint8_t pglid, pevol, pebar;               /* how slowly it slides there, 0 .. 20 (0 at once); EVOLVE 0 .. 20; its phrase, 4 << 0 .. 2 bars */
    volatile uint8_t pfall, pfbar;                      /* FALL: semitones down before a fuller scene, 0 .. 24 (0: none), over 1/2, 1, 2 or 4 bars */
    volatile uint8_t kit_own;                           /* 0: the drums play elsewhere */
    volatile uint8_t kit_level, kit_x, kit_y, kit_fol;  /* the drums: 0 .. 20 (FOLLOW: KIT_*) */
    volatile uint8_t k_kick, k_tune, k_dec, k_hard, k_snare, k_stone, k_hats, k_hdec;     /* 0 .. 20 */
    volatile uint8_t mix[BREAKS], hold, from[3], key_brk; /* how often a step comes from each break, 0 .. 20; for how many steps, 1 << hold; the kicks, snares and hats from (0: the mix, 1 .. 3); the white keys' break */
    volatile int8_t bend, st_bend;      /* semitones: a roll's last hit from its first; STUTTER, a beat held */
    volatile uint8_t bend_many, bend_flip;               /* 0 .. 20 */
    volatile uint8_t turn, build, bd_hit, bd_gap;        /* TURNS 0 .. 20; BUILD 0 .. 3 = none, 1, 2, 4 bars; snare, kick, both; the silence: 0 .. 3 = none, 1/8, 1/4, 1/2 */
    volatile uint8_t solo, mute3, filt;                  /* PERFORM: 1 .. 3 only that break, 4 only the DRUMS (0: all); bits: A, B, C, the DRUMS muted; the break's filter, 0 .. 40: under 20 a low-pass, over it a high-pass */
    volatile int8_t tune;               /* semitones, apart from the tempo */
    volatile uint8_t half;              /* HALFTIME */
    volatile uint8_t stutter_div;       /* a stutter's length: 0 .. 4 = 1/8, 1/16, 1/16T, 1/32, 1/64 */
    /* the moves: held (1) or not */
    volatile uint8_t h_stutter, h_rev, h_drop, h_crunch, h_pitch, h_filter, h_space, h_half;
    volatile uint8_t h_rew;             /* REWIND (rewind.c) */
    volatile uint8_t mute_brk, mute_bass;
    volatile uint8_t throw_next;        /* THROW: the next snare into the echo */
    volatile uint8_t throw_was;         /* (thrown: the screen says so) */
    volatile uint8_t play, restart;
    volatile uint32_t f16;              /* a 16th: output frames, Q8 */
    volatile uint32_t keys;             /* white keys down: a bit a slice */
    volatile uint32_t bkeys, pkeys;     /* white keys down on BASS and on PAD: a bit a degree from the key's root */
    uint8_t cls[BRK_ALL];                    /* what each slice starts with: 0 kick, 1 snare, 2 hat or ghost */

    /* the audio's own */
    const uint8_t *data;                /* RAM: the three, BRK_N of mu-law each */
    int16_t *echo_mem;
    RnVoice v[RN_VOICES];
    RnStep plan[RN_STEPS];
    RnStep tn[8];                       /* a turn's steps, the bar's last tn_len (0: none) */
    uint8_t tn_len, bd_len, bd_at, bd_lvl, bd_sl[2];     /* a build: its bars (0: none), the one now, the break's level to come, its kick and its snare */
    uint8_t bd_left, bd_part, bd_last, bd_out, hush;     /* 32nds left; quarters, 8ths, 16ths; the silence's; begun; now */
    int32_t bd_tick; float bd_pat, bd_bass;              /* played last; the chop's and the bass's levels under it */
    uint8_t fl_left; float fl_span;                     /* FALL: bars to the fuller scene, this one too (0: none known); how long this fall is, bars (0: not begun) */
    volatile uint8_t swing, sw_brk;     /* SWING: the second 16th of each eighth this many percent of it later, 0 .. 25 (50 to 75 %); 1: the break's own too */
    uint32_t seed, bars;                /* bars: counted since PLAY */
    uint32_t go_bars, go_pulses;        /* restart: from this bar, this many clocks into it (a Song Position; both 0: the top) */
    uint32_t q8, step, hit, hits;       /* into the step (frames, Q8); the step; its roll hits played, and in all */
    uint32_t key_q8[16], keys_was;
    uint32_t st_q8, st_slice, st_was;   /* the stutter's clock, slice, on */
    float st_held;                      /* STUTTER: beats held */
    uint8_t struck_shut, shut_was; float fpos, df[2];    /* (the slice being struck is on a muted break); the mutes a block ago; the filter's place, -1 .. 1, and state */
    uint8_t struck_rev;                 /* (the slice being struck plays backwards) */
    uint8_t dropped, pat_now;           /* DROP: the break away until the next bar; pat_now: the slice sounding */
    float glide, lp, hp_f, hp[4], duck; /* PITCH's fall; the filters' states */
    RnBass b;
    RnKit kit;
    RnVerb verb;
    Pad pad;
    volatile uint8_t ev;                                /* EVOLVE: how the pad has moved from its chord now (EVM_*) */
    uint8_t oct_was, oct_go;                            /* OCT turned: on its way there, at once whatever GLIDE says */
    int32_t pp_at; uint32_t pp_free;                    /* the pad's PLAY: the 16th it stood on last; its own time while stopped, 16ths Q8 */
    RnNote bline[RN_STEPS];
    int8_t root;                        /* the harmony: the degree the bass and the pad stand on */
    uint32_t bkeys_was, pkeys_was;
    float ksc, pgain;                   /* a kick, for PAD DUCK; the pad's mute with DROP */
    volatile int16_t bass_note;         /* the last bass note, MIDI (0: none yet), for the screen and crow */
    float crush_h; uint32_t crush_n;
    uint32_t ew; float e_lp, e_hp, e_up, e_fb;
    volatile uint8_t rw, rw_again;      /* REWIND: 0 none, 1 spinning, 2 the beat of nothing; it has just gone back to the top (the app's to clear) */
    uint8_t rw_next, rw_going, rw_seed_on, rw_wait; uint32_t rw_slice, rw_pos, rw_seed; float rw_t, rw_out;   /* its slice done; begun; the chop the scene came in with; clocks to wait at least; its slice; clocks into the bar; seconds */
    volatile uint8_t rd_on, rd_static, rd_drift, rd_slip, rd_rew;       /* the RADIO (radio.c): on; the hiss and the sway, 0 .. 20; a slip now; it pulls the tune up itself */
    float rd_mix, rd_loss, rd_want, rd_left, rd_ph[2], rd_at, rd_lp, rd_hp; uint32_t rd_w, rd_rng;
    uint32_t sync, pulse;               /* following a MIDI clock: pulses move the steps */
    /* for the screen */
    volatile uint8_t head, head_rev, head_roll, voices;
    volatile uint32_t head_ph;          /* 0 .. 255 through the slice sounding */
} Rinse;

void rinse_init(Rinse *r, const uint8_t *data, int16_t *echo_mem);
const uint8_t *rinse_ring(uint32_t slice);              /* a slice's six bars (slice: 0 .. BRK_ALL - 1) */
const RinseBreak *rinse_break(uint32_t n);                    /* the break in the image (or the one rinse_use_break gave) */
void rinse_use_break(Rinse *r, uint32_t n, const RinseBreak *b);    /* another break's slices' kinds (the data: the app copies it) */
void rinse_block(Rinse *r, float *L, float *R);         /* RN_BLOCK frames */
const RnStep *rinse_step(const Rinse *r, uint32_t i);   /* what plays on a step: a turn's, or the chop's */
void rinse_plan(Rinse *r);                              /* the chop from seed, CHOP, ROLLS, GAPS (the same: the same chop) */
void rinse_pulse(Rinse *r);                             /* a MIDI clock pulse (24 a beat) */
void rinse_bass(Rinse *r, int note, int slide);         /* a bass note from outside (MIDI); audio's context */
void rinse_bass_off(Rinse *r);
int rn_bend_of(const Rinse *r, const RnStep *s);         /* the semitones a step's roll bends by, 0: none */
uint32_t kit_step(const Rinse *r, uint32_t lane, uint32_t s);   /* the drums' map: lane 0 kick, 1 snare, 2 hats; 16th s of 32: 0, or how hard to 100 */
uint32_t rinse_place(const Rinse *r, uint32_t *q8);     /* where STEPS is: its place, and Q8 on to the next */
void rinse_from_line(Rinse *r);                         /* the made line's bar into the steps, to start from */
int rinse_step_note(const Rinse *r, uint32_t v);        /* a kept interval as the MIDI note it plays now */
enum { EVM_HOME, EVM_INV_UP, EVM_INV_DN, EVM_SUS4, EVM_SUS2, EVM_NINE, EVM_SH_UP, EVM_SH_DN, EVM_FOURTH, EVM_FIFTH, EVM_STEP_DN, EVM_N };
int rinse_pad_notes(const Rinse *r, uint32_t m, float *f, int *top);   /* the pad's chord with move m: its notes (0: no use here), and the degree it stands on */
float rinse_tail_s(uint32_t k);                         /* TAIL 0 .. 20 in seconds */
float rinse_glide_s(uint32_t k);                        /* GLIDE 0 .. 20 in seconds */
uint32_t rinse_prog_len(const Rinse *r);                /* the progression's chords (0: none plays) */
int rinse_prog(const Rinse *r, uint32_t i);             /* its ith's degree, -2 .. 4 (6 and 7 are under the root, as on the PAD keys) */
int rinse_bass_root(const Rinse *r);                    /* the degree the bass stands on */
int rinse_chord_notes(const Rinse *r, int root, uint32_t m, float *f, int *top);   /* rinse_pad_notes, on any degree */
void rinse_chord(Rinse *r);                             /* the pad to the harmony's chord now */
int rinse_note(const Rinse *r, int deg, int low);       /* a degree as a MIDI note: low 1 the bass's octave, 0 the pad's */
void rinse_crush4(uint8_t *mu, uint32_t b, int32_t *idx);   /* block b of it through 4 bits and back, in place */
void rinse_decode4(const uint8_t *ad, uint8_t *mu, uint32_t from, uint32_t to);   /* 4-bit blocks from .. to into mu-law */
#endif
