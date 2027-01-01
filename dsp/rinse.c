/* SPDX-License-Identifier: GPL-3.0-only
 * Rinse: the engine (rinse.h). */
#include "rinse.h"
#include "break_data.h"

#ifndef RN_INLINE
#define RN_INLINE static inline __attribute__((always_inline))
#endif
/* what plays, for MIDI and crow (the app's, defined after this file; alone on the PC: nobody listens) */
#ifdef RN_EVENTS
static void ev_slice(uint32_t slice, float vel);
static void ev_slice_off(void);
static void ev_bass(int note, float vel);
static void ev_bass_off(void);
static void ev_drum(uint32_t lane, float vel);          /* the DRUMS: 0 kick, 1 snare, 2 hats */
static int ev_scene(Rinse *r);                         /* a bar's top: 1, a scene came in; 2, the song is over */
static uint32_t ev_ahead(Rinse *r, uint32_t *lift);     /* bars to the next scene, this one too (0: not known); lift: it is fuller, its break's level + 1 */
#else
#define ev_scene(r) 0
#define ev_ahead(r, l) ((void)(l), 0u)
#define ev_slice(s, v) ((void)0)
#define ev_slice_off() ((void)0)
#define ev_bass(n, v) ((void)0)
#define ev_bass_off() ((void)0)
#define ev_drum(l, v) ((void)(v))
#endif
static float rn_mu[256], rn_sin[257];                   /* mu-law's levels; a sine */
static float rn_semi[25];                               /* 2^(k/12), k -12 .. 12 */

RN_INLINE float rn_clamp(float x, float lo, float hi) { return x < lo ? lo : x > hi ? hi : x; }
RN_INLINE float rn_soft(float x) { x = rn_clamp(x, -1.5f, 1.5f); return x - x * x * x * (4.0f / 27.0f); }

/* ---- 4-bit: IMA ADPCM, blocks of 256 B (the first sample, the step's place, then 504 nibbles) ---- */
static const int16_t RN_STEP[89] = {7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88,
    97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060,
    1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630,
    9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767};
static const int8_t RN_IDX[8] = {-1, -1, -1, -1, 2, 4, 6, 8};
static uint8_t rn_to_mu(int32_t s)
{
    uint32_t sign = s < 0 ? 0x80u : 0u, m = (uint32_t)(s < 0 ? -s : s), e = 7u;
    if (m > 32635u) m = 32635u;
    m += 0x84u;
    while (e && !(m >> (e + 7u))) e--;
    return (uint8_t)~(sign | e << 4 | (m >> (e + 3u) & 15u));
}
void rinse_decode4(const uint8_t *ad, uint8_t *mu, uint32_t from, uint32_t to)
{
    uint32_t b, i;
    for (b = from; b < to; b++) {
        const uint8_t *p = ad + b * 256u;
        int32_t pred = (int16_t)(p[0] | p[1] << 8), idx = p[2] > 88u ? 88 : p[2];
        for (i = 0; i < 504u && b * 504u + i < BRK_N; i++) {
            uint32_t n = p[4u + i / 2u] >> (i & 1u ? 4 : 0) & 15u;
            int32_t st = RN_STEP[idx], q = st >> 3;
            if (n & 4u) q += st;
            if (n & 2u) q += st >> 1;
            if (n & 1u) q += st >> 2;
            pred += n & 8u ? -q : q;
            pred = pred > 32767 ? 32767 : pred < -32768 ? -32768 : pred;
            idx += RN_IDX[n & 7u];
            idx = idx < 0 ? 0 : idx > 88 ? 88 : idx;
            mu[b * 504u + i] = rn_to_mu(pred);
        }
    }
}

/* a block of a break that is here as 8-bit alone (sent over USB: app/send.c), through the same 4 bits and back, where it
 * is. idx: the step's place, kept from block to block (0 before the first), as the encoders do (tools/make_break.py) */
void rinse_crush4(uint8_t *mu, uint32_t b, int32_t *idx)
{
    uint32_t i;
    int32_t pred = 0, x = *idx < 0 ? 0 : *idx > 88 ? 88 : *idx;
    for (i = 0; i < 504u && b * 504u + i < BRK_N; i++) {
        uint8_t *p = mu + b * 504u + i;
        const uint32_t u = ~*p & 255u;
        const int32_t m = (int32_t)(((u & 15u) << 3) + 0x84u << (u >> 4 & 7u)) - 0x84, s = u & 0x80u ? -m : m, st = RN_STEP[x];
        int32_t d, q = st >> 3;
        uint32_t n = 0;
        if (!i) pred = s;
        d = s - pred; if (d < 0) { n = 8u; d = -d; }
        if (d >= st) { n |= 4u; d -= st; q += st; }
        if (d >= st >> 1) { n |= 2u; d -= st >> 1; q += st >> 1; }
        if (d >= st >> 2) { n |= 1u; q += st >> 2; }
        pred += n & 8u ? -q : q;
        pred = pred > 32767 ? 32767 : pred < -32768 ? -32768 : pred;
        x += RN_IDX[n & 7u]; x = x < 0 ? 0 : x > 88 ? 88 : x;
        *p = rn_to_mu(pred);
    }
    *idx = x;
}

/* ---- the chopper: every choice is drawn from the seed and the step, so CHOP turned up adds edits to the ones there
 * and turned back takes them away again, and a locked chop stays the same one ---- */
static uint32_t rn_draw(uint32_t seed, uint32_t step, uint32_t what)   /* 0 .. 255 */
{
    uint32_t h = seed * 2654435761u ^ (step + 1u) * 40503u ^ (what + 1u) * 2246822519u;
    h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; h *= 3266489917u; h ^= h >> 16;
    return h & 255u;
}
static uint32_t rn_which(const Rinse *r, uint32_t at)   /* the break that a draw below the three's sum falls in */
{
    return at < r->mix[0] || !(r->mix[1] + r->mix[2]) ? 0u : at < (uint32_t)r->mix[0] + r->mix[1] ? 1u : 2u;
}
void rinse_plan(Rinse *r)
{
    static const uint8_t DIV[4] = {2, 3, 4, 6};
    uint32_t i, k, chop = r->chop, rolls = r->rolls, gaps = r->gaps;
    for (i = 0; i < RN_STEPS; i++) {
        RnStep s = {(uint8_t)i, 1, 0, 0, 0};
        const uint32_t all = (uint32_t)r->mix[0] + r->mix[1] + r->mix[2], base = rn_which(r, rn_draw(r->seed, i >> r->hold, 14) * all >> 8) * BRK_SLICES;
        const uint8_t *cl = r->cls + base;                /* (a step's break, for HOLD steps at a time; CHOP then stays in it) */
        uint32_t back = i % 4u == 2u, end = i % 8u >= 6u, cls = cl[i];
        s.slice = (uint8_t)(base + i);
        /* CHOP: another slice of the same kind; from 12 on, now and then any at all, though the backbeat stays a snare */
        if (i && rn_draw(r->seed, i, 0) < chop * 10u) {
            uint32_t any = chop > 12u && !back && rn_draw(r->seed, i, 1) < (chop - 12u) * 16u, n = 0, at;
            for (k = 0; k < RN_STEPS; k++) n += any || cl[k] == cls;
            at = rn_draw(r->seed, i, 2) * n >> 8;
            for (k = 0; k < RN_STEPS; k++)
                if ((any || cl[k] == cls) && !at--) { s.slice = (uint8_t)(base + k); break; }
            if (rn_draw(r->seed, i, 3) < chop * 2u) s.rev = 1;
        }
        /* BY DRUM: the kicks, the snares or the hats from one break always, from the same place in it if that's one there too */
        {
            const uint32_t c = r->cls[s.slice], to = r->from[c > 2u ? 2u : c];
            if (to && (to - 1u) != s.slice / BRK_SLICES) {
                const uint8_t *tc = r->cls + (to - 1u) * BRK_SLICES;
                uint32_t p = s.slice % BRK_SLICES, n = 0;
                if (tc[p] != c) {
                    for (k = 0; k < BRK_SLICES; k++) n += tc[k] == c;
                    if (n) { uint32_t at = rn_draw(r->seed, i, 15) * n >> 8; for (k = 0; k < BRK_SLICES; k++) if (tc[k] == c && !at--) { p = k; break; } }
                }
                if (tc[p] == c) { s.slice = (uint8_t)((to - 1u) * BRK_SLICES + p); }
            }
        }
        /* ROLLS: at the ends of the bars first, and anywhere but the first beat when far up */
        if (rn_draw(r->seed, i, 4) < (end ? rolls * 11u : rolls > 10u && i > 1u ? (rolls - 10u) * 8u : 0u)) {
            s.rolls = DIV[rn_draw(r->seed, i, 5) * (rolls > 6u ? 4u : 2u) >> 8];
            s.bend = (uint8_t)rn_draw(r->seed, i, 6); s.flip = (uint8_t)rn_draw(r->seed, i, 13);
        }
        /* GAPS: the ghosts go first, then kicks; never the first step, the backbeat only near the top */
        if (i && rn_draw(r->seed, i, 7) < (back ? (gaps > 15u ? (gaps - 15u) * 16u : 0u) : cls == 2u ? gaps * 12u : gaps * 8u)) s.gap = 1;
        r->plan[i] = s;
    }
    /* the made bass line, from the same seed: LOCK keeps it with the chop. KICK: the root under every kick. LONG: a note
     * a bar left to ring, sometimes a slide in at the end. RIFF: on the kicks, moving through the scale. WANDER: how often
     * it leaves the root (0: never); DENSITY: how many notes */
    {
        static const int8_t AWAY[8] = {-1, -1, -3, 2, 4, -2, -1, 3}, STEPS[8] = {2, 4, -1, 7, -3, 2, -1, 4};
        const uint32_t wd = r->wander * 12u, dn = r->density;
        for (i = 0; i < RN_STEPS; i++) {
            RnNote b = {RN_REST, 0};
            uint32_t kick = r->cls[r->plan[i].slice] == 0u && !r->plan[i].gap, d = rn_draw(r->seed, i, 9), e = rn_draw(r->seed, i, 10);
            const int away = rn_draw(r->seed, i, 12) < wd;
            if (r->line == LINE_KICK) { if (kick) b.deg = 0; }
            else if (r->line == LINE_LONG) {
                if (!i) b.deg = 0;
                else if (i == 8u && d < 110u + dn * 9u) b.deg = away ? AWAY[e >> 5] : 0;
                else if (i == 14u && d < dn * 9u) { b.deg = away ? AWAY[e >> 5] : 0; b.slide = 1; }
                else if ((i == 5u || i == 13u) && d < dn * 5u) b.deg = 0;
            } else if (r->line == LINE_RIFF) {
                if (!i) b.deg = 0;
                else if (kick ? d < 60u + dn * 14u : i % 4u != 2u && d < dn * 5u) { b.deg = away ? STEPS[e >> 5] : 0; b.slide = rn_draw(r->seed, i, 11) < 80u; }
            }
            r->bline[i] = b;
        }
    }
}
static const uint8_t RN_MINOR[7] = {0, 2, 3, 5, 7, 8, 10};
void rinse_from_line(Rinse *r)
{
    uint32_t i, k;
    for (i = 0; i < 8u; i++) {
        int d = r->bline[i].deg, o = BT_ROOT;
        if (d == RN_REST) continue;
        while (d < 0) d += 7, o -= 12;
        while (d > 6) d -= 7, o += 12;
        for (k = i + 1u; k < 8u && r->bline[k].deg == RN_REST; k++) {}
        r->bt_note[4u * i] = (uint8_t)(o + RN_MINOR[d]);
        r->bt_len[4u * i] = (uint8_t)(2u * (k - i));
        r->bt_feel[4u * i] = (uint8_t)((i ? 0u : BF_ACCENT) | (r->bline[i].slide ? BF_SLIDE : 0u));
    }
}

/* ---- the harmony, the bass and the pad ---- */
int rinse_note(const Rinse *r, int deg, int low)
{
    int o = 0, n;
    while (deg < 0) deg += 7, o -= 12;
    while (deg > 6) deg -= 7, o += 12;
    n = low ? 28 + (r->key + 8) % 12 + 12 * r->boct : (r->key > 7 ? 36 : 48) + r->key;     /* (the bass: E1 .. D#2) */
    n += o + RN_MINOR[deg];
    return n < 12 ? 12 : n > 115 ? 115 : n;
}
/* ---- the chord progressions (Theo 2026-12-31: "more chord progression options available for the pads, to work with song
 * mode"): the ready-made ones by their degrees, minor's: 1 the key's chord, 4 and 5 minor, 3, 6 and 7 major ---- */
static const char PG_READY_S[PG_READY][5] = {"16", "17", "14", "1637", "1674", "1467", "1763", "1645", "1375", "6717", "1147", "6451"};
static int pg_deg(uint32_t n) { return n > 5u ? (int)n - 8 : (int)n - 1; }     /* 1 .. 7 */
uint32_t rinse_prog_len(const Rinse *r)
{
    uint32_t n = 0;
    if (!r->prog) return 0;
    if (r->prog < PG_OWN) while (PG_READY_S[r->prog - 1u][n]) n++;
    else while (n < PG_MAX && r->pg_own[n]) n++;
    return n;
}
int rinse_prog(const Rinse *r, uint32_t i) { return pg_deg(r->prog < PG_OWN ? (uint32_t)(PG_READY_S[r->prog - 1u][i] - '0') : r->pg_own[i]); }
int rinse_bass_root(const Rinse *r) { return r->pgbas && rinse_prog_len(r) ? 0 : r->root; }
int rinse_step_note(const Rinse *r, uint32_t v) { return rinse_note(r, rinse_bass_root(r), 1) + (int)v - BT_ROOT; }
RN_HOT static void rn_bass_note(Rinse *r, int note, int slide, float vel, int32_t left)
{
    RnBass *b = &r->b;
    b->to = mtof((float)note);
    if (!(slide && b->env > 0.04f)) {
        if (b->amp < 0.01f) { b->ph = 0.0f; b->lp = 0.0f; }   /* (from silence at 0; else its phase runs on: no click) */
        b->hz = b->to; b->pe = 1.0f; b->env = 1.0f;
    } else if (b->env < 0.6f) b->env = 0.6f;            /* (a slide gives a fading note some life back) */
    b->held = 1; b->vel = vel; b->left = left;
    r->bass_note = (int16_t)note;
    if (!r->mute_bass) ev_bass(note, 0.94f * vel);
}
RN_HOT void rinse_bass(Rinse *r, int note, int slide) { rn_bass_note(r, note, slide, 1.0f, 0); }
RN_HOT void rinse_bass_off(Rinse *r) { r->b.held = 0; r->b.left = 0; ev_bass_off(); }
/* EVOLVE, as Soft Wax's (its app.c): on each bar line the pad may move away from its chord (home) and back, a phrase at a time. A
 * phrase's first bar is home, its last leans home (a voicing or a colour at most). It opens the moves in steps (EV_FROM): voicings, the
 * lowest note up an octave or the highest down; colour, the third a step up or down, or the root up to its ninth; shades, all of it a
 * third up or down; drift, a fourth or a fifth up, a step down. All in KEY's scale (but MIN9 and MAJ7: one shape on every root,
 * so colours are no use on them), and never a note a semitone from the bass's root that
 * wasn't there. The same from PLAY each time; higher, a bar moves more often */
static const uint8_t EV_FROM[EVM_N] = {0, 1, 1, 6, 6, 6, 11, 11, 16, 16, 16};
static const int8_t EV_DEG[EVM_N] = {0, 0, 0, 0, 0, 0, 2, -2, 3, 4, -1};
static uint32_t ev_pcs(const float *f, int n) { uint32_t m = 0; int i; for (i = 0; i < n; i++) m |= 1u << ((uint32_t)f[i] % 12u); return m; }
int rinse_chord_notes(const Rinse *r, int root, uint32_t m, float *f, int *top)
{
    static const int8_t C[6][4] = {{0, 2, 4, 7}, {0, 2, 4, 6}, {0, 4, 6, 8}, {0, 3, 4, 7}, {0, 4, 7, 11}, {0, 2, 6, 10}}, SAME[2][4] = {{0, 3, 10, 14}, {0, 4, 7, 11}};   /* degrees; MIN9 and MAJ7, semitones: jungle's parallel chords */
    const uint32_t c = r->chord >= CHORDS ? 0u : r->chord, bass = (uint32_t)rinse_note(r, rinse_bass_root(r), 0) % 12u;
    const int same = c > 5u;
    int d[4], i, n = 0;
    uint32_t home, near;
    for (i = 0; i < 4; i++) { d[i] = same ? SAME[c - 6u][i] : C[c][i]; f[i] = (float)(same ? rinse_note(r, root, 0) + d[i] : rinse_note(r, root + d[i], 0)); }
    if (top) *top = root;
    if (m == EVM_HOME || m >= EVM_N) return 4;
    home = ev_pcs(f, 4);
    near = (1u << (bass + 1u) % 12u | 1u << (bass + 11u) % 12u) & ~home;
    if (same && m >= EVM_SUS4 && m <= EVM_NINE) return 0;
    if (m == EVM_INV_UP) d[0] += same ? 12 : 7;
    else if (m == EVM_INV_DN) d[3] -= same ? 12 : 7;
    else if (m == EVM_NINE) d[0] = 8;
    else if (m == EVM_SUS4 || m == EVM_SUS2) { for (i = 0; i < 4 && d[i] != 2; i++) {} if (i > 3) return 0; d[i] += m == EVM_SUS4 ? 1 : -1; }
    else if (!same) for (i = 0; i < 4; i++) d[i] += EV_DEG[m];
    for (i = 0; i < 4; i++) { const int v = same ? rinse_note(r, root + EV_DEG[m], 0) + d[i] : rinse_note(r, root + d[i], 0); if (!(near >> (uint32_t)v % 12u & 1u)) f[n++] = (float)v; }
    if (n < 2 || (m > EVM_INV_DN && ev_pcs(f, n) == home)) return 0;     /* (too thin, or nothing new) */
    if (top && ev_pcs(f, n) >> (uint32_t)rinse_note(r, root + EV_DEG[m], 0) % 12u & 1u) *top = root + EV_DEG[m];
    return n;
}
int rinse_pad_notes(const Rinse *r, uint32_t m, float *f, int *top) { return rinse_chord_notes(r, r->root, m, f, top); }
static void rn_evolve(Rinse *r)                         /* a bar's top: this bar's move */
{
    const uint32_t amt = r->pevol > 20u ? 20u : r->pevol, len = 4u << (r->pebar > 2u ? 2u : r->pebar), bar = r->bars % len, was = r->ev;
    uint32_t h, k, c = 0, ok = 0, now, m = EVM_HOME;
    const uint32_t top = bar == len - 1u && amt > 6u ? 6u : amt;
    float f[4];
    int n;
    r->ev = EVM_HOME;
    if (!amt || !bar) return;
    h = (r->bars / len) * 0x9E3779B1u ^ bar * 0x85EBCA77u ^ (amt | len << 5 | (uint32_t)r->key << 10 | (uint32_t)r->chord << 14) * 0xC2B2AE3Du;
    h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 12; h *= 0x297A2D39u; h ^= h >> 15;
    if (h % 100u >= (bar == len - 1u ? 15u : 30u) + 3u * amt) return;
    n = rinse_pad_notes(r, was, f, 0); now = n ? ev_pcs(f, n) : 0u;
    for (k = 1; k < EVM_N; k++) {
        if (EV_FROM[k] > top || k == was || !(n = rinse_pad_notes(r, k, f, 0))) continue;
        if (k > EVM_INV_DN && ev_pcs(f, n) == now) continue;                    /* (it would sound the same) */
        ok |= 1u << k; c++;
    }
    if (!c) return;
    c = (h >> 8) % c;
    for (k = 1; k < EVM_N; k++) if (ok >> k & 1u && !c--) { m = k; break; }
    r->ev = (uint8_t)m;
}
float rinse_glide_s(uint32_t k) { return k ? 0.1f * fm_exp2f(0.3f * (float)(k > 20u ? 20u : k)) : 0.0f; }   /* 0.12 .. 6.4 s, as Soft Wax's */
void rinse_chord(Rinse *r)
{
    float n[4];
    int c = rinse_pad_notes(r, r->ev, n, 0);
    if (!c) c = rinse_pad_notes(r, EVM_HOME, n, 0);     /* (a chord the move is no use on) */
    r->pad.level = r->pad_own ? (float)r->pad_level * (1.0f / 20.0f) : 0.0f;    /* (now: a pad just turned up hears this chord) */
    r->pad.max = r->pnotes > 3u ? 4 : r->pnotes + 1;
    pad_chord(&r->pad, n, c);
}
RN_INLINE uint32_t rn_len(const Rinse *r)               /* a step: frames, Q8 */
{
    return r->f16 * ((r->half != 0) != (r->h_half != 0) ? 4u : 2u);
}
/* SWIM in time (SRAT, Theo 2026-12-31): one swing every RS_16 16ths of the pattern, from its lowest on the bar (the longer
 * ones from PLAY, or from the bar a scene comes in on; 3/16 starting over on each bar, as the pad's RATE), so a locked chop
 * sounds the same each time round. Stopped, under a held key, from the key */
static const uint8_t RS_16[RS_N] = {0, 64, 32, 16, 8, 4, 3, 2, 1};
static float rn_swim(Rinse *r)                          /* a block: where the filter should be, -1 .. 1 */
{
    RnBass *b = &r->b;
    const uint32_t l = RS_16[r->rrate < RS_N ? r->rrate : 0u];
    float at;
    b->sl[0] += (0.19f * (float)RN_BLOCK) / (float)RN_SR; if (b->sl[0] >= 1.0f) b->sl[0] -= 1.0f;
    b->sl[1] += (0.47f * (float)RN_BLOCK) / (float)RN_SR; if (b->sl[1] >= 1.0f) b->sl[1] -= 1.0f;
    if (!l) return 0.65f * pad_sin(b->sl[0]) + 0.35f * pad_sin(b->sl[1]);
    if (r->play && r->bars) {
        const uint32_t len = rn_len(r) >> 1, q = r->q8 < 2u * len ? r->q8 : 2u * len - 1u, bars = l > 16u ? l / 16u : 1u;
        at = (float)((r->bars - 1u) % bars * 16u + r->step % 8u * 2u) + (float)q / (float)len;
        b->st = 0.0f;
    } else { at = b->st; b->st += (float)(RN_BLOCK * 256u) / (float)r->f16; if (b->st >= 192.0f) b->st -= 192.0f; }     /* (192: every rate comes out even) */
    at *= 1.0f / (float)l; at -= (float)(uint32_t)at;
    return -fm_cosf(TWO_PI * at);
}
/* the REESE's block (Theo 2026-12-31: "more reese-style bass"). Three saws, one on the note and one each side of it (DETN), so
 * they beat, the high end faster than the low; their own low end
 * out before the drive and after it, as beating down there is a bass that comes and goes; a two-pole low-pass, TONE its cutoff,
 * swung slowly by two sines that never line up (SWIM), or in time (SRAT). Under them the
 * 808's sine, clean and in the middle (SUB). The outer two lean left and right. It holds while the note is held: DEC from
 * plucked to as good as endless. SLID, ACNT, DUCK, OCT and the notes as the 808's; PNCH a much smaller drop */
static RN_HOT void rn_reese_block(Rinse *r, float *L, float *R, float sw)
{
    RnBass *b = &r->b;
    uint32_t i, k;
    const float dk = (float)r->drive * (1.0f / 20.0f), pre = 1.8f + 4.5f * dk * dk, post = (r->mute_bass || !r->bass_own ? 0.0f : (float)r->bass_level * (1.0f / 16.0f));
    const float gs = post * (0.64f - 0.21f * dk), gb = post * 0.041f * (float)r->rsub;
    const float kd = b->held ? fm_expf(-1.0f / ((float)RN_SR * RB_DECAY(r->decay))) : fm_expf(-1.0f / ((float)RN_SR * 0.03f));
    const float kg = r->slide ? 1.0f - fm_expf(-1.0f / ((float)RN_SR * 0.006f * fm_exp2f((float)r->slide * 0.25f))) : 1.0f;
    const float kp = fm_expf(-1.0f / ((float)RN_SR * 0.022f)), pd = 0.02f * (float)r->punch, dip = 0.03f * (float)r->bduck, ds = (sw - b->sw) * (1.0f / (float)RN_BLOCK);
    const float dt = (float)r->rdet * (1.2f + 0.065f * (float)r->rdet) * (1.0f / 1200.0f), up = fm_exp2f(dt), dn = 1.0f / up;   /* (0 .. 50 cents each way) */
    const float kh = 1.0f - fm_expf(-6.2831853f * 110.0f / (float)RN_SR);
    float g = b->sw;
    b->sm += (rn_swim(r) - b->sm) * 0.3f;               /* (2 ms: no step where it starts over) */
    float fc = 140.0f * fm_exp2f((float)r->btone * 0.26f + (float)r->rswim * 0.075f * b->sm);
    if (fc > 9000.0f) fc = 9000.0f;
    const float fg = fm_tanf(3.14159265f * fc / (float)RN_SR), fk = 0.9f, a1 = 1.0f / (1.0f + fg * (fg + fk)), a2 = fg * a1, a3 = fg * a2;
    for (i = 0; i < RN_BLOCK; i++) {
        float x[2], s[3];
        b->hz += (b->to - b->hz) * kg;
        const float inc = b->hz * (1.0f + pd * b->pe) * (1.0f / (float)RN_SR), in[3] = {inc, inc * up, inc * dn};
        b->pe *= kp; b->env *= kd;
        b->amp += (b->env * b->vel - b->amp) * 0.014f;
        for (k = 0; k < 3u; k++) { s[k] = pad_saw(b->sp[k], in[k]); b->sp[k] += in[k]; if (b->sp[k] >= 1.0f) b->sp[k] -= 1.0f; }
        b->ph += inc; if (b->ph >= 1.0f) b->ph -= 1.0f;
        const float am = b->amp * pre;                  /* (into the drive, as the 808: a loud note is dirtier) */
        x[0] = am * (0.55f * s[0] + 0.62f * s[1] + 0.26f * s[2]);
        x[1] = am * (0.55f * s[0] + 0.26f * s[1] + 0.62f * s[2]);
        for (k = 0; k < 2u; k++) {
            float *f = b->lf[k], *h = b->lh[k];
            h[0] += (x[k] - h[0]) * kh; x[k] = rn_soft(x[k] - h[0]);
            const float v3 = x[k] - f[1], v1 = a1 * f[0] + a2 * v3, v2 = f[1] + a2 * f[0] + a3 * v3;
            f[0] = 2.0f * v1 - f[0]; f[1] = 2.0f * v2 - f[1];
            h[1] += (v2 - h[1]) * kh; x[k] = v2 - h[1];
        }
        const float p = b->ph * 256.0f; const uint32_t n = (uint32_t)p & 255u;
        const float sub = (rn_sin[n] + (rn_sin[n + 1u] - rn_sin[n]) * (p - (float)(uint32_t)p)) * b->amp * gb;
        b->duck += (b->duck_to - b->duck) * 0.011f; b->duck_to *= 0.99965f;
        const float o = (1.0f - dip * b->duck) * g;
        g += ds;
        L[i] += (x[0] * gs + sub) * o; R[i] += (x[1] * gs + sub) * o;
    }
    b->sw = sw;
}
/* the bass's block, added into L and R, dry: under everything, not into the echo. Here the 808 */
static RN_HOT void rn_bass_block(Rinse *r, float *L, float *R)
{
    RnBass *b = &r->b;
    uint32_t i;
    if (b->left > 0 && (b->left -= (int32_t)RN_BLOCK) <= 0) rinse_bass_off(r);   /* (its LENGTH) */
    if (b->env < 0.0004f && b->amp < 0.0004f) {
        b->env = b->amp = 0.0f; b->snd = r->bsnd; b->sw = 1.0f; b->st = 0.0f;
        b->lf[0][0] = b->lf[0][1] = b->lf[1][0] = b->lf[1][1] = b->lh[0][0] = b->lh[0][1] = b->lh[1][0] = b->lh[1][1] = 0.0f;
        return;
    }
    /* SND turned, or a scene with the other one, while a note sounds: out over 3 ms, and in as the other */
    if (b->snd != r->bsnd && b->sw <= 0.0f) { b->snd = r->bsnd; b->lp = 0.0f; b->lf[0][0] = b->lf[0][1] = b->lf[1][0] = b->lf[1][1] = b->lh[0][0] = b->lh[0][1] = b->lh[1][0] = b->lh[1][1] = 0.0f; }
    const float sw = b->snd != r->bsnd ? (b->sw > 0.25f ? b->sw - 0.25f : 0.0f) : b->sw < 0.75f ? b->sw + 0.25f : 1.0f;
    if (b->snd == BS_REESE) { rn_reese_block(r, L, R, sw); return; }
    const float ds = (sw - b->sw) * (1.0f / (float)RN_BLOCK);
    float g = b->sw;
    b->sw = sw;
    const float dk = (float)r->drive * (1.0f / 20.0f), pre = 1.0f + 7.0f * dk * dk, post = (1.0f - 0.38f * dk) * (r->mute_bass || !r->bass_own ? 0.0f : (float)r->bass_level * (0.78f / 16.0f));
    const float kd = b->held ? fm_expf(-1.0f / ((float)RN_SR * 0.07f * fm_exp2f((float)r->decay * 0.27f))) : fm_expf(-1.0f / ((float)RN_SR * 0.03f));
    const float kg = r->slide ? 1.0f - fm_expf(-1.0f / ((float)RN_SR * 0.006f * fm_exp2f((float)r->slide * 0.25f))) : 1.0f;
    const float kp = fm_expf(-1.0f / ((float)RN_SR * 0.022f)), pd = 0.16f * (float)r->punch;
    const float kl = 1.0f - fm_expf(-6.2831853f * 160.0f * fm_exp2f((float)r->btone * 0.23f) / (float)RN_SR);
    const float ka = 0.014f, kda = 0.011f, kdr = 0.99965f, dip = 0.03f * (float)r->bduck;
    for (i = 0; i < RN_BLOCK; i++) {
        b->hz += (b->to - b->hz) * kg;
        b->ph += b->hz * (1.0f + pd * b->pe) * (1.0f / (float)RN_SR);
        if (b->ph >= 1.0f) b->ph -= 1.0f;
        b->pe *= kp; b->env *= kd;
        b->amp += (b->env * b->vel - b->amp) * ka;               /* (1.6 ms: no click) */
        float p = b->ph * 256.0f; uint32_t k = (uint32_t)p;
        float s = rn_sin[k & 255u] + (rn_sin[(k & 255u) + 1u] - rn_sin[k & 255u]) * (p - (float)k);
        s *= b->amp;                                    /* (into the drive: a loud note is dirtier, and cleans as it fades) */
        s = rn_soft(pre * s + 0.18f * dk * s * s);
        b->lp += (s - b->lp) * kl;
        b->duck += (b->duck_to - b->duck) * kda; b->duck_to *= kdr;
        s = b->lp * post * (1.0f - dip * b->duck) * g; g += ds;
        L[i] += s; R[i] += s;
    }
}

static void kit_init(RnKit *k);                         /* (kit.c) */
static const RinseBreak *rn_brk[BREAKS];                /* (0: the image's) */
const RinseBreak *rinse_break(uint32_t n)
{
    const RinseBreak *b = rn_brk[n] ? rn_brk[n] : n == 0u ? &RINSE_BREAK : n == 1u ? &RINSE_BREAK_B : &RINSE_BREAK_C;
    __asm__ volatile("" : "+r"(b));                     /* (read from the block, never folded: another break can be in its place) */
    return b;
}
const uint8_t *rinse_ring(uint32_t slice) { return rinse_break(slice / BRK_SLICES)->ring + slice % BRK_SLICES * BRK_BARS_A_SLICE; }
void rinse_use_break(Rinse *r, uint32_t n, const RinseBreak *b)
{
    uint32_t i;
    rn_brk[n] = b;
    for (i = 0; i < BRK_SLICES; i++) r->cls[n * BRK_SLICES + i] = rinse_break(n)->cls[i] > 2u ? 2u : rinse_break(n)->cls[i];
}
#include "verb.c"
void rinse_init(Rinse *r, const uint8_t *data, int16_t *echo_mem)
{
    uint32_t i;
    uint8_t *p = (uint8_t *)r;
    for (i = 0; i < sizeof *r; i++) p[i] = 0;
    for (i = 0; i < 256u; i++) {
        uint32_t u = ~i & 255u;
        float v = (float)(int32_t)((((u & 15u) << 3) + 0x84u << (u >> 4 & 7u)) - 0x84u) * (1.0f / 32768.0f);
        rn_mu[i] = u & 0x80u ? -v : v;
    }
    {   /* (the sine by rotating: no libm) */
        float s = 0.0f, c = 1.0f, ks = 0.0245412285f, kc = 0.9996988187f;
        for (i = 0; i <= 256u; i++) { float t = s * kc + c * ks; rn_sin[i] = s; c = c * kc - s * ks; s = t; }
    }
    rn_semi[12] = 1.0f;
    for (i = 1; i <= 12u; i++) { rn_semi[12u + i] = rn_semi[11u + i] * 1.0594630944f; rn_semi[12u - i] = rn_semi[13u - i] * (1.0f / 1.0594630944f); }
    for (i = 0; i < RN_ECHO; i++) echo_mem[i] = 0;
    r->data = data; r->echo_mem = echo_mem;
    for (i = 0; i < BREAKS; i++) rinse_use_break(r, i, rn_brk[i]);
    r->mix[0] = 20; r->hold = 1;
    pad_init(&r->pad);
    kit_init(&r->kit);
    r->bend = 6; r->bend_many = 8;
    r->kit_x = 8; r->kit_y = 4;  r->k_kick = 16; r->k_tune = 8; r->k_dec = 9; r->k_hard = 9; r->k_stone = 10; r->k_hdec = 5;
    r->pnotes = 3; r->poct = 2; r->pspread = 14; r->prate = 1; r->pgate = 10; r->psbars = 1; r->pp_at = -1; r->kit_own = 1; r->filt = 20; r->pfbar = 1;
    r->pad.send = 0.3f; r->pad.spread = 0.7f; r->pad.keep_len = 0x7FFFFFFF;
    r->brk_own = r->bass_own = r->pad_own = 1; r->bass_level = 12; r->line = LINE_LONG; r->decay = 13; r->slide = 8; r->punch = 8; r->drive = 6;
    r->btone = 8; r->wander = 10; r->density = 10; r->accent = 8; r->phrase = 1; r->bt_at = -1; r->b.vel = r->b.sw = 1.0f;
    r->rdet = 8; r->rswim = 8; r->rsub = 12; r->b.sp[1] = 0.37f; r->b.sp[2] = 0.71f;   /* (the saws apart: not all three at once on the first note) */
    r->btone = 8; r->bduck = 10; r->chord = 2; r->ptone = 7; r->swell = 8; r->pduck = 10;
    r->tail = 12; r->rbrk = 4; memset(rv_ln, 0, sizeof rv_ln); memset(rv_ap, 0, sizeof rv_ap);
    r->brk_level = 16; r->echo = 12; r->every = 1; r->stutter_div = 1;
    r->f16 = 4864u * 256u;                              /* (136 BPM, the break's own; app.c sets it) */
    r->seed = 1; r->glide = 1.0f; r->e_fb = 0.0f; r->head = 255;
    rinse_plan(r);
}

/* ---- voices ---- */
#define FADE_IN (1.0f / 14.0f)                          /* 0.3 ms: a slice starts a little before its hit, so none is lost */
#define FADE_OUT (-1.0f / 96.0f)                        /* 2.2 ms */
/* HALFTIME's tail: a slice fills half its step, so from its end it rings on to the next one, back and forth over its last
 * third (past the 16th in its middle), dying away */
#define TAIL_END (BRK_SLICE - 40)                       /* (just before the next slice's hit) */
#define TAIL_SPAN (BRK_SLICE / 3)
#define TAIL_DIE (3.0f / (float)BRK_SLICE)              /* a source sample: -26 dB over a slice's length */
RN_INLINE uint32_t rn_rate(const Rinse *r)              /* a slice in an eighth (halftime too: it keeps its pitch), and TUNE */
{
    int32_t t = r->tune < -12 ? -12 : r->tune > 12 ? 12 : r->tune;
    return (uint32_t)((float)BRK_SLICE * 256.0f * 65536.0f / ((float)r->f16 * 2.0f) * rn_semi[t + 12]);
}
static RN_HOT void rn_fade(Rinse *r, uint32_t key)      /* the voices of a key (0: the pattern's) let go */
{
    uint32_t i;
    for (i = 0; i < RN_VOICES; i++) if (r->v[i].on && r->v[i].key == key) r->v[i].denv = FADE_OUT;
}
static RN_HOT RnVoice *rn_start(Rinse *r, uint32_t slice, uint32_t rate, uint32_t rev, uint32_t key, uint32_t send, float gain)
{
    uint32_t i, at = 0;
    float low = 9.0f;
    rn_fade(r, key);
    for (i = 0; i < RN_VOICES; i++) {
        if (!r->v[i].on) { at = i; break; }
        if (r->v[i].env < low && r->v[i].denv < 0.0f) { low = r->v[i].env; at = i; }
    }
    RnVoice *v = &r->v[at];
    v->slice = (int32_t)slice; v->at = 0; v->len = BRK_SLICE; v->fr = 0; v->rate = rate; v->rev = (uint8_t)rev;
    v->gain = gain; v->env = 0.0f; v->denv = FADE_IN; v->key = (uint8_t)key; v->send = (uint8_t)send; v->on = 1; v->sw = v->half = 0;
    return v;
}
static RN_HOT int tn_full(const Rinse *r);
/* SWING: q8 of a step as the 16ths inside it count: its second begins 50 to 75 % of the way through. 50: as it is */
static RN_HOT uint32_t rn_swung(const Rinse *r, uint32_t q, uint32_t len)
{
    const uint32_t at = len / 100u * (50u + r->swing), h = len >> 1;
    if (!r->swing) return q;
    if (q >= len) q = len - 1u;
    if (q < at) return (uint32_t)((float)q * (float)h / (float)at);
    q = h + (uint32_t)((float)(q - at) * (float)(len - h) / (float)(len - at));
    return q < len ? q : len - 1u;
}
#include "kit.c"
static RN_HOT void rn_struck(Rinse *r, uint32_t slice, float vel)   /* a slice sounds: the ducks, the drums that follow it, and who listens */
{
    if (!r->dropped && !r->struck_rev) {                /* (MUTE BREAK leaves the drums; a slice backwards starts with no hit) */
        const int own = !(r->bd_len && r->bd_part), turn = tn_full(r);     /* (a build strikes them itself) */
        if (own && r->cls[slice] == 0u && (r->kit_fol != KIT_MAP_ALL || turn)) kit_kick(r, vel);
        else if (own && r->cls[slice] == 1u && (r->kit_fol == KIT_ALL || turn)) kit_snare(r, vel);
    }
    if (r->mute_brk || r->dropped || r->struck_shut) return;
    if (r->cls[slice] == 0u) { r->b.duck_to = 1.0f; r->ksc = 1.0f; }
    ev_slice(slice, vel);
}
/* the break's own SWING. A slice is an eighth with two 16ths in it: the first half plays, rings on, and the second half starts late. Not in halftime (a step is
 * two eighths there), in a roll or backwards; tuned down, a slice that isn't at its middle yet plays on as it is */
RN_INLINE int rn_sw_brk(const Rinse *r) { return r->swing && r->sw_brk && r->hits == 1u && rn_len(r) <= r->f16 * 2u; }
static RN_HOT void rn_swing(Rinse *r, uint32_t len)
{
    uint32_t i;
    if (r->q8 < len / 100u * (50u + r->swing)) return;
    for (i = 0; i < RN_VOICES; i++) {
        RnVoice *v = &r->v[i];
        if (!v->on || !v->sw || v->key) continue;
        v->sw = 0;
        if (v->on == 2u && v->denv >= 0.0f) { const uint32_t sl = (uint32_t)v->slice, send = v->send, rate = v->rate; rn_start(r, sl, rate, 0, 0, send, 1.0f)->at = BRK_SLICE / 2; }
        return;
    }
}
RN_HOT int rn_bend_of(const Rinse *r, const RnStep *s)
{
    if (s->rolls < 2u || s->gap || s->bend >= r->bend_many * 13u) return 0;
    return s->flip < r->bend_flip * 13u ? -r->bend : r->bend;
}
#include "turn.c"
RN_INLINE uint32_t rn_shut(const Rinse *r) { return r->solo ? r->solo == 4u ? 7u : 0u : r->mute3 & 7u; }   /* the breaks silent now, a bit each */
static RN_HOT void rn_hit(Rinse *r)                     /* the pattern's step, or one hit of its roll */
{
    const RnStep *s = rinse_step(r, r->step);
    /* PERFORM: ONLY a break, each step from the same place in that one; a muted break's steps are silent, though the DRUMS that follow it go on */
    const uint32_t slice = r->solo && r->solo < 4u ? (r->solo - 1u) * BRK_SLICES + s->slice % BRK_SLICES : s->slice;
    const uint32_t shut = rn_shut(r) >> slice / BRK_SLICES & 1u;
    uint32_t rev = s->rev, send = 0, cls = r->cls[slice], rate = rn_rate(r), i;
    int n;
    r->pat_now = (uint8_t)slice;
    const int aside = r->h_stutter || r->keys || (r->bd_len && r->bd_part == 2u);     /* (a stutter, the keys or a build's 16ths play instead) */
    if (s->gap || r->hush) { rn_fade(r, 0); r->head = 255; if (!aside) ev_slice_off(); return; }
    r->struck_rev = (uint8_t)(rev || r->h_rev); r->struck_shut = (uint8_t)shut;
    if (!aside) rn_struck(r, slice, r->hit ? 0.72f : 0.9f);
    r->struck_rev = r->struck_shut = 0;
    if (shut) { rn_fade(r, 0); r->head = 255; if (!aside) ev_slice_off(); return; }
    if (cls == 1u && r->throw_next) { r->throw_next = 0; r->throw_was = 1; send = 1; }
    if (r->h_rev) rev = 1;
    if (r->hit && (n = rn_bend_of(r, s)) != 0) rate = (uint32_t)((float)rate * fm_exp2f((float)(n * (int)r->hit) / (12.0f * (float)(s->rolls - 1u))));
    r->head = (uint8_t)slice; r->head_rev = (uint8_t)rev; r->head_roll = (uint8_t)(s->rolls > 1u);
    if (r->hits == 1u && !rev && !send)                 /* the slice that follows the one playing: it just runs on, untouched */
        for (i = 0; i < RN_VOICES; i++) {
            RnVoice *v = &r->v[i];
            int32_t off = v->at - BRK_SLICE;
            if (v->on == 1u && !v->key && !v->rev && !v->send && v->denv >= 0.0f && v->rate == rate && off > -64 && off < 64 &&
                (((uint32_t)v->slice + 1u) % BRK_SLICES | ((uint32_t)v->slice & ~15u)) == slice) { v->slice = (int32_t)slice; v->at = off; v->sw = (uint8_t)rn_sw_brk(r); return; }
        }
    rn_start(r, slice, rate, rev, 0, send, 1.0f)->sw = (uint8_t)(!rev && rn_sw_brk(r));
}
static RN_HOT void rn_bar(Rinse *r)                     /* a bar's top: DROP ends, EDIT EVERY */
{
    if (!r->h_drop) r->dropped = 0;
    if (r->every < 4u && r->bars && !(r->bars & ((1u << r->every) - 1u))) { r->seed = r->seed * 1664525u + 1013904223u; rinse_plan(r); }
    if (!r->bars) { r->rw_seed = r->seed; r->rw_seed_on = 1; }           /* (what a REWIND goes back to) */
    const uint32_t pn = rinse_prog_len(r);
    if (pn) {                                           /* PROG: every CBAR bars its next chord, from the first as a scene comes in or PLAY starts; MOVE rests */
        const uint32_t n = r->bars >> (r->pgbar & 3u), i = n % pn, at = 1u + (n << 8 | i << 4 | r->prog);
        const int d = rinse_prog(r, i);
        if (!r->bars || at != r->pg_at) r->root = (int8_t)d;
        r->pg_at = at;
    } else if (r->pg_at && !r->move) { r->pg_at = 0; r->root = 0; }      /* (turned off: home) */
    else if (r->pg_at = 0, r->move && !(r->bars & ((2u << (r->move - 1u)) - 1u))) {     /* MOVE: away, home, away .. */
        static const int8_t TO[4] = {-2, -1, 3, -2};
        uint32_t n = r->bars >> r->move;
        r->root = n & 1u ? TO[rn_draw(7u, n, 0) >> 6] : 0;
    } else if (!r->bars && !r->move) r->root = 0;
    rn_evolve(r);
    rinse_chord(r);
    r->bars++;
}
RN_INLINE float rn_plain(const Rinse *r) { return 1.0f - 0.03f * (float)r->accent; }   /* a note without an accent */
static RN_HOT void rn_bt_play(Rinse *r, uint32_t v, uint32_t len, uint32_t feel)
{
    int n = rinse_step_note(r, v);
    if (n < 0) n = 0;
    rn_bass_note(r, n, (feel & BF_SLIDE) != 0u, feel & BF_ACCENT ? 1.0f : rn_plain(r), (int32_t)(((len ? len : 1u) * (rn_len(r) >> 1)) >> 8));
}
RN_HOT uint32_t rinse_place(const Rinse *r, uint32_t *q8)
{
    uint32_t len = rn_len(r), w = len >> 2, q = rn_swung(r, r->q8 < len ? r->q8 : len - 1u, len), k = q / w, ph = r->phrase ? r->phrase : 1u;
    if (k > 3u) k = 3u;
    if (q8) *q8 = ((q - k * w) << 8) / w;
    return (r->bars ? (r->bars - 1u) % ph : 0u) * BT_BAR + r->step % 8u * 4u + k;
}
static RN_HOT void rn_steps(Rinse *r)                   /* STEPS: the places the block reached */
{
    uint32_t n = r->phrase * BT_BAR, at = rinse_place(r, 0), guard = 4u;
    if (r->bt_at < 0 || (uint32_t)r->bt_at >= n) r->bt_at = (int32_t)(at ? at - 1u : n - 1u);
    while ((uint32_t)r->bt_at != at && guard--) {
        uint32_t i = ((uint32_t)r->bt_at + 1u) % n;
        r->bt_at = (int32_t)i;
        if (r->bt_skip == i + 1u) { r->bt_skip = 0; continue; }
        if (r->bt_note[i] && r->line == LINE_STEPS && !r->bkeys && !r->hush) rn_bt_play(r, r->bt_note[i], r->bt_len[i], r->bt_feel[i]);
    }
    r->bt_at = (int32_t)at;                             /* (a phrase made shorter, a clock that jumped: from here) */
}
static RN_HOT void rn_step_on(Rinse *r)
{
    r->step = (r->step + 1u) % RN_STEPS;
    if (r->step % 8u == 0u) { const int e = ev_scene(r); if (e == 2) { r->play = 0; r->step = RN_STEPS - 1u; return; } if (e) r->step = r->bars % 2u * 8u; rn_bar(r); tn_bar(r); } else fl_ask(r);
    bd_where(r);
    r->hit = 0; r->hits = rinse_step(r, r->step)->rolls;
    rn_hit(r);
    if (!r->bkeys && !r->hush && r->line != LINE_STEPS && r->bline[r->step].deg != RN_REST)
        rn_bass_note(r, rinse_note(r, rinse_bass_root(r) + r->bline[r->step].deg, 1), r->bline[r->step].slide, r->step % 8u ? rn_plain(r) : 1.0f, 0);
}
RN_INLINE uint32_t rn_pulses(const Rinse *r) { return rn_len(r) > r->f16 * 2u ? 24u : 12u; }   /* MIDI clocks a step */
static RN_HOT void rn_next(Rinse *r)                    /* the next step; after a Song Position the bar's top, and on to the place */
{
    uint32_t p, n;
    rn_step_on(r);
    if (!(p = r->go_pulses)) return;
    r->go_pulses = 0;
    for (n = rn_pulses(r); r->play && p >= n && r->step % 8u != 7u; p -= n) rn_step_on(r);
    r->pulse = p < n ? p : 0u; r->q8 = r->pulse * (rn_len(r) / n);
}
#include "rewind.c"
RN_HOT void rinse_pulse(Rinse *r)
{
    if (!r->play) return;
    if (r->rw) { if (rw_pulse(r)) { r->pulse = 0; r->q8 = 0; rn_next(r); } return; }
    if (++r->pulse >= rn_pulses(r)) { r->pulse = 0; r->q8 = 0; rn_next(r); }
}

/* where the voices are after the last block's end: the clock's part of a block (hits fall on a block, 0.7 ms) */
static RN_HOT void rn_clock(Rinse *r)
{
    uint32_t i, len = rn_len(r), keys = r->keys;
    {   /* a break just muted: what sounds of it, out now */
        const uint32_t s = rn_shut(r), now = s & ~r->shut_was;
        r->shut_was = (uint8_t)s;
        if (now) for (i = 0; i < RN_VOICES; i++) if (r->v[i].on && !r->v[i].key && now >> (uint32_t)r->v[i].slice / BRK_SLICES & 1u) r->v[i].denv = FADE_OUT;
    }
    if (r->restart) { r->restart = 0; if (r->rw) { r->rw = RW_NO; r->hush = 0; rn_fade(r, RW_KEY); } r->rw_seed_on = 0; r->bt_at = -1; r->bt_skip = 0; r->bars = r->go_bars; r->go_bars = 0; r->step = r->bars % 2u ? 7u : RN_STEPS - 1u; r->q8 = len; r->dropped = 0; r->pulse = 23u; if (r->sync) r->q8 = 0; }
    if (r->play ? !r->rw && (r->h_rew || r->rd_rew) && r->bars : r->rw != RW_NO) { if (r->play) rw_begin(r); else { r->rw = RW_NO; r->hush = 0; rn_fade(r, RW_KEY); r->hits = 1; } }   /* (stopped in it: as any stop) */
    if (r->play && r->rw) rw_clock(r);
    else if (r->play) {
        r->q8 += RN_BLOCK * 256u;
        if (r->sync) { if (r->q8 >= len) r->q8 = len - 1u; }
        else if (r->q8 >= len) { r->q8 -= len; if (r->q8 >= len) r->q8 = 0; rn_next(r); }
        if (r->hits > 1u && r->hit + 1u < r->hits && (r->hits == 3u ? r->q8 : rn_swung(r, r->q8, len)) >= len / r->hits * (r->hit + 1u)) { r->hit++; rn_hit(r); }
        if (r->bars && r->play) rn_steps(r);
        kit_clock(r);
        rn_swing(r, len);
        bd_clock(r);
    } else if (r->tn_len = r->bd_len = r->hush = 0, r->kit.at = -1, r->hits) { rn_fade(r, 0); rn_fade(r, BD_KEY); r->hits = 0; if (!keys) r->head = 255; ev_slice_off(); rinse_bass_off(r); if (!r->pkeys) pad_off(&r->pad); }
    /* STUTTER: the slice sounding, again and again, on its own grid; let go, the pattern is where it would have been */
    if (r->h_stutter) {
        static const float D[5] = {2.0f, 1.0f, 0.6666667f, 0.5f, 0.25f};
        uint32_t every = (uint32_t)((float)r->f16 * D[r->stutter_div > 4u ? 4u : r->stutter_div]);
        if (!r->st_was) { r->st_was = 1; r->st_held = 0.0f; r->st_q8 = every; r->st_slice = r->head < BRK_ALL ? r->head : r->pat_now; }
        r->st_q8 += RN_BLOCK * 256u; r->st_held += (float)(RN_BLOCK * 64u) / (float)r->f16;
        if (r->st_q8 >= every) { r->st_q8 -= every; if (r->st_q8 >= every) r->st_q8 = 0; rn_start(r, r->st_slice, (uint32_t)((float)rn_rate(r) * fm_exp2f(rn_clamp(r->st_held * (float)r->st_bend * (1.0f / 12.0f), -2.0f, 2.0f))), r->h_rev, 60, 0, 1.0f); rn_struck(r, r->st_slice, 0.8f); }
    } else if (r->st_was) { r->st_was = 0; rn_fade(r, 60); }
    /* the white keys: a slice each, and held, again every eighth */
    for (i = 0; i < BRK_SLICES; i++) {
        const uint32_t sl = r->key_brk * BRK_SLICES + i;
        uint32_t on = keys >> i & 1u, was = r->keys_was >> i & 1u;
        if (on) {
            r->key_q8[i] += RN_BLOCK * 256u;
            if (!was || r->key_q8[i] >= r->f16 * 2u) {
                r->key_q8[i] = was ? r->key_q8[i] - r->f16 * 2u : 0u;
                rn_start(r, sl, rn_rate(r), r->h_rev, 1u + i, r->cls[sl] == 1u && r->throw_next, 1.0f);
                if (r->cls[sl] == 1u && r->throw_next) { r->throw_next = 0; r->throw_was = 1; }
                rn_struck(r, sl, 0.9f);
                r->head = (uint8_t)sl; r->head_rev = r->h_rev; r->head_roll = 0;
            }
        } else if (was) { rn_fade(r, 1u + i); if (!r->play) { r->head = 255; if (!keys) ev_slice_off(); } }
    }
    r->keys_was = keys;
    if (r->audition) { rn_bt_play(r, r->audition, r->aud_len, r->aud_feel & BF_ACCENT); r->audition = 0; }
    /* the white keys on BASS: the line steps aside; a second key while one is held slides */
    if (r->bkeys != r->bkeys_was) {
        uint32_t now = r->bkeys, down = now & ~r->bkeys_was;
        if (down) { for (i = 0; !(down >> i & 1u); i++) {} rinse_bass(r, rinse_note(r, rinse_bass_root(r) + (int)i, 1) + 12 * r->bk_shift, (now & r->bkeys_was) != 0u); }
        else if (!now) rinse_bass_off(r);
        r->bkeys_was = now;
    }
    /* on PAD: the chord on that degree, and the bass's root with it, until MOVE's next */
    if (r->pkeys != r->pkeys_was) {
        uint32_t now = r->pkeys, down = now & ~r->pkeys_was;
        if (down) { for (i = 0; !(down >> i & 1u); i++) {} i %= 7u; r->root = (int8_t)(i > 4u ? (int)i - 7 : (int)i); r->ev = EVM_HOME; rinse_chord(r); }
        else if (!now && !r->play) pad_off(&r->pad);
        r->pkeys_was = now;
    }
    if (r->h_drop && r->play) r->dropped = 1;
    if (!r->play) r->dropped = r->h_drop;
}

/* the pad's PLAY and its sweep: on the pattern's 16ths, 3/16 starting over on each bar; stopped, under a held key, in a time of its own */
static const uint8_t PP_16[6] = {1, 2, 3, 4, 8, 16};
static void rn_pad_clock(Rinse *r)
{
    const uint32_t len = rn_len(r) >> 1, l = PP_16[r->prate > 5u ? 1u : r->prate];      /* (a 16th of the pattern: halftime's is twice as long) */
    uint32_t bar, in, q, at16;                          /* (at16: the 16th its notes are at, swung; the sweep goes on evenly) */
    if (r->play && r->bars) { q = r->q8 < 2u * len ? r->q8 : 2u * len - 1u; bar = r->bars - 1u; in = r->step % 8u * 2u + q / len; at16 = r->step % 8u * 2u + rn_swung(r, q, 2u * len) / len; q = (q % len << 8) / len; r->pp_free = 0; }
    else {
        if (!pad_n(&r->pad)) { r->pp_free = 0; r->pp_at = -1; }
        else r->pp_free += (RN_BLOCK * 65536u) / r->f16;
        bar = r->pp_free >> 12; at16 = in = r->pp_free >> 8 & 15u; q = r->pp_free & 255u;
    }
    if (r->pp_at != (int32_t)at16) {
        r->pp_at = (int32_t)at16;
        if (at16 % l == 0u) { const float w = (float)l * (float)(len >> 8), h = (0.05f + 0.045f * (float)r->pgate) * w; pad_step(&r->pad, bar * ((15u + l) / l) + at16 / l, (int)h); }
    }
    r->pad.mv = 0.0f;
    if (r->psweep) {
        const uint32_t n = 1u << (r->psbars & 3u);
        const float ph = ((float)(bar % n) + ((float)in + (float)q * (1.0f / 256.0f)) * (1.0f / 16.0f)) / (float)n;
        r->pad.mv = 0.05f * (float)r->psweep * (0.5f - 0.5f * fm_cosf(TWO_PI * ph));
    }
}
static RN_HOT void rn_voice(Rinse *r, RnVoice *v, float *mix, float *send, float level, float glide)
{
    uint32_t i, fr = v->fr, rate = (uint32_t)((float)v->rate * glide);
    int32_t at = v->at, len = v->len, brk = v->slice / BRK_SLICES, base = v->slice % BRK_SLICES * BRK_SLICE;
    float env = v->env, denv = v->denv;
    const uint8_t *d = r->data + brk * BRK_N;           /* (its own break: the ends below go round in it) */
    const float g = v->gain, sg = v->send ? 1.0f : 0.0f;
    const int32_t fade = (int32_t)(96u * rate >> 16);
    if (v->on == 1u && !v->key && !v->rev && denv >= 0.0f && at < TAIL_END && at + (int32_t)(RN_BLOCK * rate >> 16) + 1 >= TAIL_END && r->play && (r->half != 0) != (r->h_half != 0)) {
        const uint32_t step = rn_len(r), left = step > r->q8 ? (step - r->q8) >> 8 : 0u;
        if ((float)left * (float)rate * (1.0f / 65536.0f) > 240.0f) v->on = 2;     /* (at TUNE -12 it fills the step, and may run on) */
    }
    const int32_t end = v->sw || (v->on == 2u && v->half) ? TAIL_END - BRK_SLICE / 2 : TAIL_END, span = end < TAIL_END ? TAIL_SPAN / 2 : TAIL_SPAN;
    if (v->sw && v->on == 1u && at < end && at + (int32_t)(RN_BLOCK * rate >> 16) + 1 >= end) { v->on = 2; v->half = 1; }   /* (SWING: its first half done, it rings till the second) */
    const int tail = v->on == 2u;
    const float die = 1.0f - TAIL_DIE * (float)rate * (1.0f / 65536.0f);
    for (i = 0; i < RN_BLOCK; i++) {
        /* its own end: it runs on into the next slice only if the next step takes it over (a block's grace) */
        if (at >= len + 80 - fade && denv >= 0.0f && !tail) denv = FADE_OUT;
        int32_t p = v->rev ? base + len - 1 - at : base + at, q = v->rev ? p - 1 : p + 1;
        if (tail && at >= end) {
            const int32_t in = (at - end) % (2 * span), back = in < span;
            p = base + end - (back ? in : 2 * span - in); q = back ? p - 1 : p + 1;
            env *= die;
        }
        if (p < 0) p += BRK_N; else if (p >= BRK_N) p -= BRK_N;
        if (q < 0) q += BRK_N; else if (q >= BRK_N) q -= BRK_N;
        float a = rn_mu[d[p]], x = a + (rn_mu[d[q]] - a) * (float)fr * (1.0f / 65536.0f);
        env += denv;
        if (env >= 1.0f) { env = 1.0f; if (denv > 0.0f) denv = 0.0f; }
        if (env <= 0.0f && denv < 0.0f) { v->on = 0; break; }
        x *= env * g;
        mix[i] += x * level;
        send[i] += x * sg;
        fr += rate; at += (int32_t)(fr >> 16); fr &= 0xFFFFu;
    }
    v->fr = fr; v->at = at; v->env = env; v->denv = denv;
}

#include "radio.c"
RN_HOT void rinse_block(Rinse *r, float *L, float *R)
{
    static float wl[RN_BLOCK], wr[RN_BLOCK], mix[RN_BLOCK], send[RN_BLOCK], pl[RN_BLOCK], pr[RN_BLOCK], ps[RN_BLOCK], bl_[RN_BLOCK], br_[RN_BLOCK];
    uint32_t i, n = 0, any_key = r->keys != 0;
    rn_clock(r);
    /* under a build the break goes as loud as in the scene to come, or as here if that is louder: its hits by that, the chop at its own */
    const uint32_t lvl = r->mute_brk ? 0u : r->brk_level, brk = r->rw == RW_SPIN && lvl < 12u ? 12u : lvl, top = r->bd_len && r->bd_lvl > brk ? r->bd_lvl : brk;
    const float own = r->bd_len && top ? (float)brk / (float)top : 1.0f;
    for (i = 0; i < RN_BLOCK; i++) mix[i] = send[i] = pl[i] = pr[i] = ps[i] = bl_[i] = br_[i] = 0.0f;
    /* PITCH: held, the break slows down as a record does; let go, back at once */
    r->glide += ((r->h_pitch ? 0.35f : 1.0f) - r->glide) * (r->h_pitch ? 0.0016f : 0.05f);
    if (!r->h_pitch && r->glide > 0.998f) r->glide = 1.0f;
    for (i = 0; i < RN_VOICES; i++) {
        RnVoice *v = &r->v[i];
        if (!v->on) continue;
        /* the pattern steps aside for a stutter, and for the keys; each keeps its place */
        float lv = v->key == 0u ? (r->h_stutter || any_key ? 0.0f : r->bd_len ? own * r->bd_pat : 1.0f) : v->key == BD_KEY ? 1.0f : own;
        rn_voice(r, v, mix, send, lv, r->glide);
        n++;
    }
    r->voices = (uint8_t)n;
    {   /* the head, for the screen */
        uint32_t len = rn_len(r), h = r->hits > 1u ? r->hits : 1u;
        r->head_ph = r->play ? (r->q8 % (len / h + 1u)) / ((len / h >> 8) + 1u) : 128u;
    }
    /* CRUNCH: a sampler's slower clock and fewer bits */
    uint32_t cr = r->crunch + (r->h_crunch ? 14u : 0u);
    if (cr) {
        if (cr > 20u) cr = 20u;
        uint32_t hold = 2u + cr / 3u;
        float q = (float)(1u << (12u - cr * 8u / 20u)), iq = 1.0f / q;
        for (i = 0; i < RN_BLOCK; i++) {
            if (++r->crush_n >= hold) { r->crush_n = 0; r->crush_h = (float)(int32_t)(mix[i] * q + (mix[i] < 0.0f ? -0.5f : 0.5f)) * iq; }
            mix[i] = r->crush_h;
        }
    }
    /* FILTER: held, a resonant high-pass climbs, for a drop; let go, open again */
    r->hp_f += ((r->h_filter ? 0.26f : r->bd_len ? (r->bd_hit ? 0.012f : 0.035f) * (1.0f - (float)r->bd_left / (float)(r->bd_len * 32u)) : 0.0f) - r->hp_f) * (r->h_filter ? 0.0011f : 0.02f);
    if (r->hp_f > 0.0015f) {
        float f = r->hp_f, lo = r->hp[0], bd = r->hp[1];
        for (i = 0; i < RN_BLOCK; i++) {
            lo += f * bd;
            float hi = mix[i] - lo - 0.55f * bd;
            bd += f * hi;
            mix[i] = hi;
        }
        r->hp[0] = lo; r->hp[1] = bd;
    } else { r->hp[0] = r->hp[1] = 0.0f; }
    /* FILT: a DJ's filter on the break, one knob: left closes a low-pass, right a high-pass; in the middle nothing (and it costs nothing) */
    r->fpos += (((float)r->filt - 20.0f) * (1.0f / 20.0f) - r->fpos) * 0.03f;
    if (r->fpos > 0.02f || r->fpos < -0.02f) {
        const float fc = r->fpos < 0.0f ? 14000.0f * fm_exp2f(7.2f * r->fpos) : 25.0f * fm_exp2f(8.0f * r->fpos), g = fm_tanf(3.14159265f * fc / (float)RN_SR), k = 0.9f;
        const float a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2;
        float s1 = r->df[0], s2 = r->df[1];
        for (i = 0; i < RN_BLOCK; i++) {
            const float x = mix[i], v3 = x - s2, v1 = a1 * s1 + a2 * v3, v2 = s2 + a2 * s1 + a3 * v3;
            s1 = 2.0f * v1 - s1; s2 = 2.0f * v2 - s2;
            mix[i] = r->fpos < 0.0f ? v2 : x - k * v1 - v2;
        }
        r->df[0] = s1; r->df[1] = s2;
    } else r->df[0] = r->df[1] = 0.0f;
    float bl = r->dropped || !r->brk_own ? 0.0f : (float)top * (1.0f / 16.0f);
    rn_bass_block(r, bl_, br_);
    if (r->bd_len) for (i = 0; i < RN_BLOCK; i++) { bl_[i] *= r->bd_bass; br_[i] *= r->bd_bass; }
    kit_block(r, bl_, br_, mix);
    r->rw_out += ((r->rw ? 0.0f : 1.0f) - r->rw_out) * (r->rw ? 0.1f : 1.0f);      /* (a REWIND: the bass and the drums' tails out) */
    if (r->rw) for (i = 0; i < RN_BLOCK; i++) { bl_[i] *= r->rw_out; br_[i] *= r->rw_out; }
    r->pad.level = (float)r->pad_level * (1.0f / 20.0f) * (r->pad_own ? 1.0f : 0.0f);
    r->pad.tone = (float)r->ptone * (1.0f / 20.0f); r->pad.swell = 0.05f + 0.01f * (float)r->swell * (float)r->swell;
    r->pad.duck = (float)r->pduck * (1.0f / 20.0f); r->pad.sc = r->ksc; r->ksc *= 0.9f;
    r->pad.reso = (float)r->preso * (1.0f / 20.0f); r->pad.sound = r->psound; r->pad.play = r->pplay; r->pad.spread = 0.05f * (float)r->pspread; r->pad.shift = 12.0f * ((float)r->poct - 2.0f) + (float)r->psemi;
    if (r->poct != r->oct_was) { r->oct_was = r->poct; r->oct_go = 1; }
    if (r->oct_go && fm_fabsf(r->pad.shift - r->pad.sh) < 0.01f) r->oct_go = 0;
    r->pad.glide = r->oct_go ? 0.0f : rinse_glide_s(r->pglid);                  /* (GLIDE is the semitones') */
    fl_clock(r); rn_pad_clock(r);
    pad_block(&r->pad, pl, pr, ps, RN_BLOCK);
    r->pgain += ((r->dropped || r->hush ? 0.0f : 1.0f) - r->pgain) * 0.05f;
    float er = (float)r->echo * (1.0f / 16.0f), sp = r->h_space ? 0.7f : 0.0f;
    rn_verb(r, wl, wr);                                 /* (a block late: 0.7 ms) */
    const float rs = 0.05f * (float)r->rverb, rq = rs * (0.4f + 0.6f * rs) * RV_IN * fm_exp2f(-0.35f * 0.225f * ((float)r->tail - 12.0f)), rb = rq * 0.0025f * (float)(r->rbrk * r->rbrk);   /* (longer: a little less in, or it only gets louder) */
    /* the echo: a dotted eighth, mono at half rate, darker each time; THROW and SPACE feed it */
    uint32_t d = (uint32_t)((float)r->f16 * (3.0f / 512.0f));
    while (d >= RN_ECHO - 2u) d /= 2u;
    if (!d) d = 1u;
    for (i = 0; i < RN_BLOCK; i++) {
        r->duck += (bl - r->duck) * 0.02f;              /* (mutes and DROP without a click) */
        float x = mix[i] * r->duck;
        if (!(i & 1u)) {
            float in = send[i] * 0.8f + x * sp + (ps[i] + ps[i + 1u]) * r->pgain, w = (float)r->echo_mem[(r->ew - d) & (RN_ECHO - 1u)] * (1.0f / 16384.0f);
            r->e_lp += (w - r->e_lp) * 0.38f;
            r->e_hp += (r->e_lp - r->e_hp) * 0.045f;
            float y = r->e_lp - r->e_hp;
            r->echo_mem[r->ew & (RN_ECHO - 1u)] = (int16_t)(rn_clamp(rn_soft(in + y * 0.62f), -1.0f, 1.0f) * 16383.0f);
            r->ew++;
            r->verb.in[i >> 1] = rq * ((ps[i] + ps[i + 1u]) * r->pgain * RV_PAD + 0.25f * y * er) + rb * x;
            r->e_fb = r->e_up; r->e_up = y;             /* (between the two, for the odd sample) */
        }
        float e = (i & 1u ? r->e_up : 0.5f * (r->e_fb + r->e_up)) * er;
        float m = x * 0.8f;
        r->verb.gate += ((r->hush ? 0.0f : 1.0f) - r->verb.gate) * 0.004f;     /* (GAP's silence is one: the wash is back on the drop) */
        L[i] = rn_soft(m + bl_[i] + pl[i] * r->pgain * 5.0f + e * 0.9f + wl[i] * r->verb.gate); R[i] = rn_soft(m + br_[i] + pr[i] * r->pgain * 5.0f + e * 0.7f + wr[i] * r->verb.gate);
    }
    rn_radio(r, L, R);
}
