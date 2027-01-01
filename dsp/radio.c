/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis
 * Rinse: the RADIO's sound, the last thing before the way out: a pirate station heard from a few streets away. A hiss that is always there a
 * little; every so often the signal slips: the hiss comes up, the two sides fall together, the music sinks into it, and it finds its way back.
 * And its pitch drifts, all of it as one: a short delay whose length sways. All made here, from noise and slow sines. Off, it costs nothing. From the flash (RN_COLD, rewind.c): in RAM it pushed the third break out. */
#define RD_LN 512u                                      /* 11.6 ms, two sides: 2 KB of .bss */
#define RD_MID 240.0f
static int16_t rd_ln[RD_LN][2];
RN_INLINE float rd_rnd(Rinse *r) { r->rd_rng = r->rd_rng * 1664525u + 1013904223u; return (float)(int32_t)r->rd_rng * (1.0f / 2147483648.0f); }   /* -1 .. 1 */
static RN_COLD void rn_radio(Rinse *r, float *L, float *R)
{
    const float to = r->rd_on && r->play ? 1.0f : 0.0f, sec = (float)RN_BLOCK / (float)RN_SR;
    uint32_t i;
    if (r->rd_mix <= 0.0f && to <= 0.0f) { r->rd_loss = r->rd_want = 0.0f; r->rd_left = 6.0f; return; }
    if (r->rd_mix <= 0.0f) { memset(rd_ln, 0, sizeof rd_ln); r->rd_ph[0] = r->rd_ph[1] = 0.0f; r->rd_at = RD_MID; }
    const float was = r->rd_mix;
    r->rd_mix = to > was ? (was + 0.02f < 1.0f ? was + 0.02f : 1.0f) : to < was ? (was > 0.02f ? was - 0.02f : 0.0f) : was;      /* (in and out over 40 ms) */
    /* the slips: one every 6 to 26 seconds, a third to two seconds long; a change of scene is one too (rd_slip) */
    r->rd_left -= sec;
    if (r->rd_slip) { r->rd_slip = 0; r->rd_want = 1.0f; r->rd_left = 0.5f; }
    else if (r->rd_left <= 0.0f) {
        const float a = 0.5f + 0.5f * rd_rnd(r);
        if (r->rd_want > 0.0f) { r->rd_want = 0.0f; r->rd_left = 6.0f + 20.0f * a; }
        else { r->rd_want = 0.35f + 0.5f * a; r->rd_left = 0.33f + 1.7f * (0.5f + 0.5f * rd_rnd(r)); }
    }
    r->rd_loss += (r->rd_want + 0.25f * r->rd_want * rd_rnd(r) - r->rd_loss) * (r->rd_want > r->rd_loss ? 0.02f : 0.006f);
    /* the drift: two slow sines that never meet, and a pull as it slips. DRFT 20: about 20 cents each way */
    const float d = 0.05f * (float)r->rd_drift;
    r->rd_ph[0] += 0.55f * sec; if (r->rd_ph[0] >= 1.0f) r->rd_ph[0] -= 1.0f;
    r->rd_ph[1] += 0.17f * sec; if (r->rd_ph[1] >= 1.0f) r->rd_ph[1] -= 1.0f;
    const float aim = RD_MID + d * (150.0f * pad_sin(r->rd_ph[0]) + 60.0f * pad_sin(r->rd_ph[1])), at0 = r->rd_at;
    r->rd_at += (aim - r->rd_at) * 0.2f;
    const float st = 0.05f * (float)r->rd_static, loss = rn_clamp(r->rd_loss, 0.0f, 1.0f) * (st > 0.0f ? 0.35f + 0.65f * st : 0.0f), hiss = st * (0.006f + 0.16f * loss), dip = 1.0f - 0.75f * loss, side = 1.0f - loss;
    const float dm = (r->rd_mix - was) * (1.0f / (float)RN_BLOCK), da = (r->rd_at - at0) * (1.0f / (float)RN_BLOCK);
    float m = was, at = at0;
    for (i = 0; i < RN_BLOCK; i++, m += dm, at += da) {
        const uint32_t w = r->rd_w++ & (RD_LN - 1u), k = (uint32_t)at, a = (w - k) & (RD_LN - 1u), b = (a - 1u) & (RD_LN - 1u);
        const float f = at - (float)k;
        rd_ln[w][0] = (int16_t)(rn_clamp(L[i], -1.0f, 1.0f) * 32767.0f); rd_ln[w][1] = (int16_t)(rn_clamp(R[i], -1.0f, 1.0f) * 32767.0f);
        const float x = ((float)rd_ln[a][0] + (float)(rd_ln[b][0] - rd_ln[a][0]) * f) * (1.0f / 32767.0f), y = ((float)rd_ln[a][1] + (float)(rd_ln[b][1] - rd_ln[a][1]) * f) * (1.0f / 32767.0f);
        const float mid = 0.5f * (x + y), sd = 0.5f * (x - y) * side, n = rd_rnd(r);
        r->rd_lp += (n - r->rd_lp) * 0.45f; r->rd_hp += (r->rd_lp - r->rd_hp) * 0.06f;      /* (the hiss: neither boom nor fizz) */
        const float h = (r->rd_lp - r->rd_hp) * hiss;
        L[i] += (rn_clamp((mid + sd) * dip + h, -1.0f, 1.0f) - L[i]) * m; R[i] += (rn_clamp((mid - sd) * dip + h, -1.0f, 1.0f) - R[i]) * m;
    }
}
