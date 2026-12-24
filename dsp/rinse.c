/* SPDX-License-Identifier: GPL-3.0-only
 * Rinse: the engine (rinse.h). */
#include "rinse.h"
#include "break_data.h"

#ifndef RN_INLINE
#define RN_INLINE static inline __attribute__((always_inline))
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

/* ---- the chopper: every choice is drawn from the seed and the step, so CHOP turned up adds edits to the ones there
 * and turned back takes them away again, and a locked chop stays the same one ---- */
static uint32_t rn_draw(uint32_t seed, uint32_t step, uint32_t what)   /* 0 .. 255 */
{
    uint32_t h = seed * 2654435761u ^ (step + 1u) * 40503u ^ (what + 1u) * 2246822519u;
    h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; h *= 3266489917u; h ^= h >> 16;
    return h & 255u;
}
void rinse_plan(Rinse *r)
{
    static const uint8_t DIV[4] = {2, 3, 4, 6};
    uint32_t i, k, chop = r->chop, rolls = r->rolls, gaps = r->gaps;
    for (i = 0; i < RN_STEPS; i++) {
        RnStep s = {(uint8_t)i, 1, 0, 0, 0};
        uint32_t back = i % 4u == 2u, end = i % 8u >= 6u, cls = BRK_CLASS[i];
        /* CHOP: another slice of the same kind; from 12 on, now and then any at all, though the backbeat stays a snare */
        if (i && rn_draw(r->seed, i, 0) < chop * 10u) {
            uint32_t any = chop > 12u && !back && rn_draw(r->seed, i, 1) < (chop - 12u) * 16u, n = 0, at;
            for (k = 0; k < RN_STEPS; k++) n += any || BRK_CLASS[k] == cls;
            at = rn_draw(r->seed, i, 2) * n >> 8;
            for (k = 0; k < RN_STEPS; k++)
                if ((any || BRK_CLASS[k] == cls) && !at--) { s.slice = (uint8_t)k; break; }
            if (rn_draw(r->seed, i, 3) < chop * 2u) s.rev = 1;
        }
        /* ROLLS: at the ends of the bars first, and anywhere but the first beat when far up */
        if (rn_draw(r->seed, i, 4) < (end ? rolls * 11u : rolls > 10u && i > 1u ? (rolls - 10u) * 8u : 0u)) {
            s.rolls = DIV[rn_draw(r->seed, i, 5) * (rolls > 6u ? 4u : 2u) >> 8];
            s.rise = rn_draw(r->seed, i, 6) < 96u;
        }
        /* GAPS: the ghosts go first, then kicks; never the first step, the backbeat only near the top */
        if (i && rn_draw(r->seed, i, 7) < (back ? (gaps > 15u ? (gaps - 15u) * 16u : 0u) : cls == 2u ? gaps * 12u : gaps * 8u)) s.gap = 1;
        r->plan[i] = s;
    }
}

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
    r->brk_level = 16; r->echo = 12; r->every = 1; r->stutter_div = 1;
    r->f16 = 4864u * 256u;                              /* (136 BPM, the break's own; app.c sets it) */
    r->seed = 1; r->glide = 1.0f; r->e_fb = 0.0f; r->head = 255;
    rinse_plan(r);
}

/* ---- voices ---- */
#define FADE_IN (1.0f / 14.0f)                          /* 0.3 ms: a slice starts a little before its hit, so none is lost */
#define FADE_OUT (-1.0f / 96.0f)                        /* 2.2 ms */
RN_INLINE uint32_t rn_len(const Rinse *r)               /* a step: frames, Q8 */
{
    return r->f16 * ((r->half != 0) != (r->h_half != 0) ? 4u : 2u);
}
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
static RN_HOT void rn_start(Rinse *r, uint32_t slice, uint32_t rate, uint32_t rev, uint32_t key, uint32_t send, float gain)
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
    v->gain = gain; v->env = 0.0f; v->denv = FADE_IN; v->key = (uint8_t)key; v->send = (uint8_t)send; v->on = 1;
}
static RN_HOT void rn_sub(Rinse *r, float vel)
{
    r->sub_env = vel; r->sub_f = 118.0f; r->sub_ph = 0.0f;
}
static RN_HOT void rn_hit(Rinse *r)                     /* the pattern's step, or one hit of its roll */
{
    const RnStep *s = &r->plan[r->step];
    uint32_t slice = s->slice, rev = s->rev, send = 0, cls = BRK_CLASS[slice], rate = rn_rate(r), i;
    r->pat_now = (uint8_t)slice;
    if (s->gap) { rn_fade(r, 0); r->head = 255; return; }
    if (cls == 0u && !r->hit) rn_sub(r, 1.0f);
    if (cls == 1u && r->throw_next) { r->throw_next = 0; r->throw_was = 1; send = 1; }
    if (r->h_rev) rev = 1;
    if (s->rise && r->hit) rate = (uint32_t)((float)rate * rn_semi[12u + (r->hit * 2u > 12u ? 12u : r->hit * 2u)]);
    r->head = (uint8_t)slice; r->head_rev = (uint8_t)rev; r->head_roll = (uint8_t)(s->rolls > 1u);
    if (r->hits == 1u && !rev && !send)                 /* the slice that follows the one playing: it just runs on, untouched */
        for (i = 0; i < RN_VOICES; i++) {
            RnVoice *v = &r->v[i];
            int32_t off = v->at - BRK_SLICE;
            if (v->on && !v->key && !v->rev && !v->send && v->denv >= 0.0f && v->rate == rate && off > -64 && off < 64 &&
                ((uint32_t)v->slice + 1u) % BRK_SLICES == slice) { v->slice = (int32_t)slice; v->at = off; return; }
        }
    rn_start(r, slice, rate, rev, 0, send, 1.0f);
}
static RN_HOT void rn_bar(Rinse *r)                     /* a bar's top: DROP ends, EDIT EVERY */
{
    if (!r->h_drop) r->dropped = 0;
    if (r->every < 4u && r->bars && !(r->bars & ((1u << r->every) - 1u))) { r->seed = r->seed * 1664525u + 1013904223u; rinse_plan(r); }
    r->bars++;
}
static RN_HOT void rn_step_on(Rinse *r)
{
    r->step = (r->step + 1u) % RN_STEPS;
    if (r->step % 8u == 0u) rn_bar(r);
    r->hit = 0; r->hits = r->plan[r->step].rolls;
    rn_hit(r);
}
RN_HOT void rinse_pulse(Rinse *r)
{
    if (!r->play) return;
    if (++r->pulse >= (rn_len(r) > r->f16 * 2u ? 24u : 12u)) { r->pulse = 0; r->q8 = 0; rn_step_on(r); }
}

/* where the voices are after the last block's end: the clock's part of a block (hits fall on a block, 0.7 ms) */
static RN_HOT void rn_clock(Rinse *r)
{
    uint32_t i, len = rn_len(r), keys = r->keys;
    if (r->restart) { r->restart = 0; r->step = RN_STEPS - 1u; r->q8 = len; r->bars = 0; r->dropped = 0; r->pulse = 23u; if (r->sync) r->q8 = 0; }
    if (r->play) {
        r->q8 += RN_BLOCK * 256u;
        if (r->sync) { if (r->q8 >= len) r->q8 = len - 1u; }
        else if (r->q8 >= len) { r->q8 -= len; if (r->q8 >= len) r->q8 = 0; rn_step_on(r); }
        if (r->hits > 1u && r->hit + 1u < r->hits && r->q8 >= len / r->hits * (r->hit + 1u)) { r->hit++; rn_hit(r); }
    } else if (r->hits) { rn_fade(r, 0); r->hits = 0; if (!keys) r->head = 255; }
    /* STUTTER: the slice sounding, again and again, on its own grid; let go, the pattern is where it would have been */
    if (r->h_stutter) {
        static const float D[5] = {2.0f, 1.0f, 0.6666667f, 0.5f, 0.25f};
        uint32_t every = (uint32_t)((float)r->f16 * D[r->stutter_div > 4u ? 4u : r->stutter_div]);
        if (!r->st_was) { r->st_was = 1; r->st_q8 = every; r->st_slice = r->head < BRK_SLICES ? r->head : r->pat_now; }
        r->st_q8 += RN_BLOCK * 256u;
        if (r->st_q8 >= every) { r->st_q8 -= every; if (r->st_q8 >= every) r->st_q8 = 0; rn_start(r, r->st_slice, rn_rate(r), r->h_rev, 60, 0, 1.0f); }
    } else if (r->st_was) { r->st_was = 0; rn_fade(r, 60); }
    /* the white keys: a slice each, and held, again every eighth */
    for (i = 0; i < BRK_SLICES; i++) {
        uint32_t on = keys >> i & 1u, was = r->keys_was >> i & 1u;
        if (on) {
            r->key_q8[i] += RN_BLOCK * 256u;
            if (!was || r->key_q8[i] >= r->f16 * 2u) {
                r->key_q8[i] = was ? r->key_q8[i] - r->f16 * 2u : 0u;
                rn_start(r, i, rn_rate(r), r->h_rev, 1u + i, BRK_CLASS[i] == 1u && r->throw_next, 1.0f);
                if (BRK_CLASS[i] == 1u && r->throw_next) { r->throw_next = 0; r->throw_was = 1; }
                if (BRK_CLASS[i] == 0u) rn_sub(r, 1.0f);
                r->head = (uint8_t)i; r->head_rev = r->h_rev; r->head_roll = 0;
            }
        } else if (was) { rn_fade(r, 1u + i); if (!r->play) r->head = 255; }
    }
    r->keys_was = keys;
    if (r->h_drop && r->play) r->dropped = 1;
    if (!r->play) r->dropped = r->h_drop;
}

static RN_HOT void rn_voice(Rinse *r, RnVoice *v, float *mix, float *send, float level, float glide)
{
    uint32_t i, fr = v->fr, rate = (uint32_t)((float)v->rate * glide);
    int32_t at = v->at, len = v->len, base = v->slice * BRK_SLICE;
    float env = v->env, denv = v->denv;
    const uint8_t *d = r->data;
    const float g = v->gain, sg = v->send ? 1.0f : 0.0f;
    const int32_t fade = (int32_t)(96u * rate >> 16);
    for (i = 0; i < RN_BLOCK; i++) {
        /* its own end: it runs on into the next slice only if the next step takes it over (a block's grace) */
        if (at >= len + 80 - fade && denv >= 0.0f) denv = FADE_OUT;
        int32_t p = v->rev ? base + len - 1 - at : base + at, q = v->rev ? p - 1 : p + 1;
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

RN_HOT void rinse_block(Rinse *r, float *L, float *R)
{
    static float mix[RN_BLOCK], send[RN_BLOCK];
    uint32_t i, n = 0, any_key = r->keys != 0;
    rn_clock(r);
    for (i = 0; i < RN_BLOCK; i++) mix[i] = send[i] = 0.0f;
    /* PITCH: held, the break slows down as a record does; let go, back at once */
    r->glide += ((r->h_pitch ? 0.35f : 1.0f) - r->glide) * (r->h_pitch ? 0.0016f : 0.05f);
    if (!r->h_pitch && r->glide > 0.998f) r->glide = 1.0f;
    for (i = 0; i < RN_VOICES; i++) {
        RnVoice *v = &r->v[i];
        if (!v->on) continue;
        /* the pattern steps aside for a stutter, and for the keys; each keeps its place */
        float lv = v->key == 0u ? (r->h_stutter || any_key ? 0.0f : 1.0f) : 1.0f;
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
    r->hp_f += ((r->h_filter ? 0.26f : 0.0f) - r->hp_f) * (r->h_filter ? 0.0011f : 0.02f);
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
    float bl = r->mute_brk || r->dropped ? 0.0f : (float)r->brk_level * (1.0f / 16.0f);
    float sl = r->mute_sub ? 0.0f : (float)r->sub_level * (0.75f / 16.0f), er = (float)r->echo * (1.0f / 16.0f), sp = r->h_space ? 0.7f : 0.0f;
    /* the echo: a dotted eighth, mono at half rate, darker each time; THROW and SPACE feed it */
    uint32_t d = (uint32_t)((float)r->f16 * (3.0f / 512.0f));
    while (d >= RN_ECHO - 2u) d /= 2u;
    if (!d) d = 1u;
    for (i = 0; i < RN_BLOCK; i++) {
        r->duck += (bl - r->duck) * 0.02f;              /* (mutes and DROP without a click) */
        float x = mix[i] * r->duck, s = 0.0f;
        if (!(i & 1u)) {
            float in = send[i] * 0.8f + x * sp, w = (float)r->echo_mem[(r->ew - d) & (RN_ECHO - 1u)] * (1.0f / 16384.0f);
            r->e_lp += (w - r->e_lp) * 0.38f;
            r->e_hp += (r->e_lp - r->e_hp) * 0.045f;
            float y = r->e_lp - r->e_hp;
            r->echo_mem[r->ew & (RN_ECHO - 1u)] = (int16_t)(rn_clamp(rn_soft(in + y * 0.62f), -1.0f, 1.0f) * 16383.0f);
            r->ew++;
            r->e_fb = r->e_up; r->e_up = y;             /* (between the two, for the odd sample) */
        }
        float e = (i & 1u ? r->e_up : 0.5f * (r->e_fb + r->e_up)) * er;
        if (r->sub_env > 0.0005f) {                     /* the sub: a sine under every kick, falling to 49 Hz (G1) */
            r->sub_ph += r->sub_f * (1.0f / (float)RN_SR);
            if (r->sub_ph >= 1.0f) r->sub_ph -= 1.0f;
            r->sub_f += (49.0f - r->sub_f) * 0.0009f;
            r->sub_env *= 0.99991f;
            float p = r->sub_ph * 256.0f; uint32_t k = (uint32_t)p;
            s = (rn_sin[k] + (rn_sin[k + 1u] - rn_sin[k]) * (p - (float)k)) * r->sub_env * sl;
        }
        float m = x * 0.8f + s;
        L[i] = rn_soft(m + e * 0.9f); R[i] = rn_soft(m + e * 0.7f);
    }
}
