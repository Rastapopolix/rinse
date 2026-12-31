/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis (after Soft Wax's reverb: its diffusers and four-line network)
 * Rinse: the REVERB (Theo 2026-12-31: "a more 90s atmospheric jungle sound"): a long, dark wash for the pad. Half rate, mono in,
 * two sides out. Four diffusers, then four lines feeding each other (a Hadamard mix), each with a diffuser of its own, so a long
 * tail stays smooth, a top that dies sooner than the rest, and all of them swaying a little, a quarter turn apart, so no note of its own stands out.
 * RVRB is what goes in, not what comes out: turned down, or a scene without it, what is ringing rings on. The pad always feeds
 * it, the echo a little, the break as much as RBRK says. It costs nothing until fed, nor once it has rung out. */
#define RV_ONE 8192.0f                                  /* 1.0 in its memory: room for 4; cut toward zero, so a tail ends */
#define RV_LN 2048u
#define RV_IN 1.4f                                       /* RVRB 20 */
#define RV_PAD 14.0f                                     /* the pad's send, beside the break's */
#define RV_AP 512u
static int16_t rv_ln[4][RV_LN], rv_ap[8][RV_AP];        /* 24 KB: .bss, not the arena, which the breaks fill */
static const uint16_t RV_LEN[4] = {1151, 1373, 1613, 1907}, RV_DF[8] = {149, 113, 389, 263, 337, 431, 283, 479};
float rinse_tail_s(uint32_t k) { return 0.6f * fm_exp2f(0.225f * (float)(k > 20u ? 20u : k)); }   /* TAIL 0 .. 20: 0.6 .. 13.6 s, to -60 dB */
RN_INLINE int16_t rv_put(float x) { return (int16_t)rn_clamp(x * RV_ONE, -32767.0f, 32767.0f); }
RN_INLINE float rv_diff(uint32_t j, uint32_t w, float x, float g)   /* an all-pass, RV_DF[j] long */
{
    const float d = (float)rv_ap[j][(w - RV_DF[j]) & (RV_AP - 1u)] * (1.0f / RV_ONE), v = x + g * d;
    rv_ap[j][w & (RV_AP - 1u)] = rv_put(v);
    return d - g * v;
}
static void rv_clear(RnVerb *v) { memset(rv_ln, 0, sizeof rv_ln); memset(rv_ap, 0, sizeof rv_ap); { const float g = v->gate; memset(v, 0, sizeof *v); v->gate = g; } }
/* what the block before put into v->in; its two sides into L, R (all of them written) */
static RN_HOT void rn_verb(Rinse *r, float *L, float *R)
{
    RnVerb *v = &r->verb;
    const float dr = 0.5f * (float)RN_SR, s = rinse_tail_s(r->tail), per = -9.965784f / (dr * s);
    const float da = 1.0f - fm_expf(-6.2831853f * 3600.0f / dr), kh = 1.0f - fm_expf(-6.2831853f * 180.0f / dr);
    uint32_t i, k, fed = 0, at[4];
    float g[4], t[4], pk = 0.0f;
    for (i = 0; i < RN_BLOCK / 2u; i++) if (v->in[i] > 1e-6f || v->in[i] < -1e-6f) fed = 1;
    if (!v->on && !fed) { for (i = 0; i < RN_BLOCK; i++) L[i] = R[i] = 0.0f; return; }
    v->on = 1;
    v->sway += 0.5f * (float)RN_BLOCK / (float)RN_SR; if (v->sway >= 1.0f) v->sway -= 1.0f;
    for (k = 0; k < 4u; k++) {
        const float p = v->sway + 0.25f * (float)k, off = (float)RV_LEN[k] - 9.0f - 8.0f * pad_sin(p >= 1.0f ? p - 1.0f : p);
        at[k] = (uint32_t)off; t[k] = off - (float)at[k];
        g[k] = fm_exp2f(per * (float)(RV_LEN[k] + RV_DF[4u + k]));
    }
    for (i = 0; i < RN_BLOCK; i += 2u) {
        const uint32_t w = v->w++;
        float x = v->in[i >> 1], y[4], h[4], a, b;
        v->hp[0] += (x - v->hp[0]) * kh; x -= v->hp[0]; v->hp[1] += (x - v->hp[1]) * kh; x -= v->hp[1];   /* (no low end in it: the kick and the bass stay clean) */
        for (k = 0; k < 4u; k++) x = rv_diff(k, w, x, 0.65f);
        for (k = 0; k < 4u; k++) {
            const float p = (float)rv_ln[k][(w - at[k]) & (RV_LN - 1u)], q = (float)rv_ln[k][(w - at[k] - 1u) & (RV_LN - 1u)];
            v->lp[k] += ((p + (q - p) * t[k]) * (1.0f / RV_ONE) - v->lp[k]) * da;
            y[k] = v->lp[k] * g[k];
        }
        a = y[0] + y[1]; b = y[2] + y[3]; h[0] = 0.5f * (a + b); h[2] = 0.5f * (a - b);
        a = y[0] - y[1]; b = y[2] - y[3]; h[1] = 0.5f * (a + b); h[3] = 0.5f * (a - b);
        for (k = 0; k < 4u; k++) rv_ln[k][w & (RV_LN - 1u)] = rv_put(rv_diff(4u + k, w, x + h[k], 0.5f));
        a = y[0] + y[2]; b = y[1] + y[3];
        L[i] = 0.5f * (v->y[0] + a); R[i] = 0.5f * (v->y[1] + b); L[i + 1u] = v->y[0] = a; R[i + 1u] = v->y[1] = b;
        if (a > pk) pk = a; else if (-a > pk) pk = -a;
        if (b > pk) pk = b; else if (-b > pk) pk = -b;
    }
    if (fed || pk > 4e-4f) v->quiet = 0;
    else if (++v->quiet > 200u) rv_clear(v);            /* (rung out: under -68 dB for 0.15 s) */
}
