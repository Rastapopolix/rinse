/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis
 * Rinse: the DRUMS, a second drum track of its own under the break (Theo 2026-12-29: "an atlas-style secondary drum track
 * tailored strongly to dnb so the kick has more 'kick'"). Three made voices, a map to play them from, and the break's own
 * kicks to land on.
 *   The map is Tessera's ATLAS cut to one genre, over two bars of 16ths: Y goes through six feels, each lane blended with
 *   the next feel's; X from the bare pattern to the full one. Written from the genre's common conventions, from no record.
 *   FOLLOW: the kick (or the kick and the snare) under the break's own instead, as they are chopped, rolled and played. */

/* a hit's importance, 1 .. 9 ('.' none): X lets them in from the strongest */
static const char KIT_MAP[KIT_FEELS][3][33] = {
    {"9.......""......4.""9.......""..5..3..", "........""9.......""........""9.....2.", "7.4.6.4.""7.4.6.4.""7.4.6.4.""7.4.6.43"},   /* HALF */
    {"9.......""..9.....""9.......""..9..3..", "....9...""....9...""....9...""....9..2", "7.5.7.5.""7.5.7.5.""7.5.7.5.""7.5.7.53"},   /* 2STEP */
    {"9.......""..9.....""9..4....""..9.....", "....9..3"".4..9..2""....9..3"".4..9.4.", "7.536.53""7.536.53""7.536.53""7.536.53"},   /* GHOST */
    {"9.......""..9..5..""9....5..""..9..6..", "....9...""2...9.3.""....9..2"".3..9..3", "84748474""84748474""84748474""84748474"},   /* ROLL */
    {"9.8.....""..86....""9.8.....""..8..6..", "....9..6"".6..9..5""....9..6"".6..9.74", "7.4.7.43""7.4.7.4.""7.4.7.43""7.4.7.5."},   /* JUNGL */
    {"9.....7.""..9...4.""9.....7.""..9...6.", "....9...""....9...""....9...""....9.3.", "5.8.5.8.""5.8.5.8.""5.8.5.8.""5.8.5.84"},   /* STEP */
};
RN_INLINE uint32_t kit_at(uint32_t feel, uint32_t lane, uint32_t s) { const char c = KIT_MAP[feel][lane][s & 31u]; return c == '.' ? 0u : (uint32_t)(c - '0'); }
/* what the map plays on 16th s of the two bars: 0 nothing, else how hard, to 100 */
RN_HOT uint32_t kit_step(const Rinse *r, uint32_t lane, uint32_t s)
{
    const uint32_t y = r->kit_y > 20u ? 20u : r->kit_y, f = y / 4u, t = y % 4u, x = r->kit_x > 20u ? 20u : r->kit_x;
    const uint32_t a = kit_at(f, lane, s), b = t ? kit_at(f + 1u, lane, s) : 0u;
    const uint32_t v = t ? a * (4u - t) + b * t : a * 4u;          /* 0 .. 36 */
    if (!v || v * 5u < 164u - 8u * x) return 0;                     /* (X 0: 33 and up; 20: 1 and up) */
    return 40u + v * 60u / 36u;
}

static void kit_init(RnKit *k)
{
    uint32_t i;
    uint8_t *p = (uint8_t *)k;
    for (i = 0; i < sizeof *k; i++) p[i] = 0;
    k->rng = 0x2545F491u; k->at = -1;
}
RN_HOT void kit_kick(Rinse *r, float vel)
{
    RnKit *k = &r->kit;
    if (!r->kit_level || !r->k_kick || r->mute3 & 8u) return;
    ev_drum(0, vel);
    if (!r->kit_own) { r->b.duck_to = 1.0f; r->ksc = 1.0f; return; }   /* (elsewhere: the bass and the pad still make room) */
    k->k_vel = vel; k->k_ph = 0.0f; k->k_amp = 1.0f; k->k_p1 = 1.0f; k->k_p2 = 1.0f; k->k_n = 1.0f; k->k_hold = 220u + 26u * r->k_dec; k->k_in = 0.0f;
    k->k_on = 1; k->sc = 1.0f; k->sc_hold = 2600u;
    r->b.duck_to = 1.0f; r->ksc = 1.0f;                 /* (the bass and the pad make room, as for the break's kicks) */
}
RN_HOT void kit_snare(Rinse *r, float vel)
{
    RnKit *k = &r->kit;
    if (!r->kit_level || !r->k_snare || r->mute3 & 8u) return;
    ev_drum(1, vel);
    if (!r->kit_own) return;
    k->s_vel = vel; k->s_ph = k->s_ph2 = 0.0f; k->s_amp = 1.0f; k->s_n = 1.0f; k->s_p = 1.0f; k->s_on = 1;
}
RN_HOT void kit_hat(Rinse *r, float vel)
{
    RnKit *k = &r->kit;
    if (!r->kit_level || !r->k_hats || r->mute3 & 8u) return;
    ev_drum(2, vel);
    if (!r->kit_own) return;
    k->h_vel = vel; k->h_amp = 1.0f; k->h_on = 1;
}
/* the clock's part of a block: the 16th reached, by the map; what follows the break is struck with it (rn_struck) */
static RN_HOT void kit_clock(Rinse *r)
{
    RnKit *k = &r->kit;
    int32_t s;
    uint32_t v;
    if (!r->play || !r->bars) { k->at = -1; return; }
    s = (int32_t)(r->step * 2u + (rn_swung(r, r->q8, rn_len(r)) * 2u >= rn_len(r)));
    if (s == k->at) return;
    k->at = s;
    if (r->dropped || r->h_stutter || r->hush) return;
    const int own = !tn_full(r) && !(r->bd_len && r->bd_part);  /* (a turn or a build has the kick and the snare: turn.c) */
    if (own && r->kit_fol == KIT_MAP_ALL && (v = kit_step(r, 0, (uint32_t)s)) != 0u) kit_kick(r, (float)v * 0.01f);
    if (own && r->kit_fol != KIT_ALL && (v = kit_step(r, 1, (uint32_t)s)) != 0u) kit_snare(r, (float)v * 0.01f);
    if ((v = kit_step(r, 2, (uint32_t)s)) != 0u) kit_hat(r, (float)v * 0.01f);
}
RN_INLINE float kit_noise(RnKit *k) { k->rng = k->rng * 1664525u + 1013904223u; return (float)(int32_t)k->rng * (1.0f / 2147483648.0f); }
RN_INLINE float kit_sin(float ph) { const float p = ph * 256.0f; const uint32_t i = (uint32_t)p; return rn_sin[i & 255u] + (rn_sin[(i & 255u) + 1u] - rn_sin[i & 255u]) * (p - (float)i); }
/* added into L and R, dry; mix (the break) loses its own low end while the kick is there, so the two never fight or cancel */
static RN_HOT void kit_block(Rinse *r, float *L, float *R, float *mix)
{
    RnKit *k = &r->kit;
    const float lv = (float)r->kit_level * (1.0f / 16.0f);
    uint32_t i;
    if (k->sc > 0.001f) {
        for (i = 0; i < RN_BLOCK; i++) {
            k->lo += (mix[i] - k->lo) * 0.03f; k->lo2 += (k->lo - k->lo2) * 0.03f;       /* (about 210 Hz) */
            mix[i] = (mix[i] - 0.95f * k->sc * k->lo2) * (1.0f - 0.22f * k->sc);
            if (k->sc_hold) k->sc_hold--; else k->sc *= 0.9994f;
        }
    } else k->sc = k->lo = k->lo2 = 0.0f;
    if (k->k_on) {
        /* a sine falling fast then slowly onto its pitch: the first fall is the knock, the second the punch; a tick of
         * noise in front; and HARD drives it, which small speakers hear */
        const float hz = 43.0f * fm_exp2f((float)r->k_tune * (1.0f / 16.0f)), hd = (float)r->k_hard * (1.0f / 20.0f);
        const float pre = 1.1f + 5.0f * hd * hd, post = 1.0f / rn_soft(pre * 0.8f) * 0.8f, g = lv * k->k_vel * (float)r->k_kick * (1.35f / 16.0f) * (1.0f - 0.25f * hd);
        const float ka = fm_expf(-1.0f / ((float)RN_SR * (0.018f + 0.0045f * (float)r->k_dec))), k1 = fm_expf(-1.0f / ((float)RN_SR * 0.0042f)), k2 = fm_expf(-1.0f / ((float)RN_SR * 0.030f));
        const float a1 = 7.0f + 6.0f * hd, a2 = 1.5f, tick = 0.10f + 0.38f * hd;
        for (i = 0; i < RN_BLOCK; i++) {
            k->k_ph += hz * (1.0f + a1 * k->k_p1 + a2 * k->k_p2) * (1.0f / (float)RN_SR);
            if (k->k_ph >= 1.0f) k->k_ph -= 1.0f;
            k->k_p1 *= k1; k->k_p2 *= k2;
            k->k_in += (1.0f - k->k_in) * 0.10f;        /* (0.2 ms: no step where one cuts another off) */
            float n = kit_noise(k), s;
            k->k_hp += (n - k->k_hp) * 0.35f;
            s = kit_sin(k->k_ph) * k->k_amp + (n - k->k_hp) * k->k_n * tick;
            k->k_n *= 0.984f;
            if (k->k_hold) k->k_hold--; else k->k_amp *= ka;
            s = rn_soft(pre * s) * post * g * k->k_in;
            L[i] += s; R[i] += s;
        }
        if (k->k_p1 < 1e-5f) k->k_p1 = 0.0f;
        if (k->k_p2 < 1e-5f) k->k_p2 = 0.0f;
        if (k->k_n < 1e-5f) k->k_n = 0.0f;
        if (k->k_amp < 0.0006f) k->k_on = 0;
    }
    if (k->s_on) {                                      /* a tight snare: two tones with a drop, and a bright, longer noise; TONE from fat to cracking */
        const float tn = (float)r->k_stone * (1.0f / 20.0f), hz = (165.0f + 85.0f * tn) * (1.0f / (float)RN_SR), g = lv * k->s_vel * (float)r->k_snare * (0.62f / 16.0f);
        const float ka = fm_expf(-1.0f / ((float)RN_SR * (0.050f - 0.024f * tn))), kn = fm_expf(-1.0f / ((float)RN_SR * 0.055f)), hc = 0.10f + 0.32f * tn;
        for (i = 0; i < RN_BLOCK; i++) {
            const float b = 1.0f + 0.9f * k->s_p;
            k->s_ph += hz * b; if (k->s_ph >= 1.0f) k->s_ph -= 1.0f;
            k->s_ph2 += hz * 1.78f * b; if (k->s_ph2 >= 1.0f) k->s_ph2 -= 1.0f;
            k->s_p *= 0.9945f;
            const float n = kit_noise(k);
            k->s_hp += (n - k->s_hp) * hc;
            const float s = rn_soft((0.95f * kit_sin(k->s_ph) + 0.45f * kit_sin(k->s_ph2)) * k->s_amp + (n - k->s_hp) * (0.75f + 0.35f * tn) * k->s_n) * g;
            k->s_amp *= ka; k->s_n *= kn;
            L[i] += s; R[i] += s;
        }
        if (k->s_p < 1e-5f) k->s_p = 0.0f;
        if (k->s_amp < 1e-5f) k->s_amp = 0.0f;
        if (k->s_n < 0.0006f) k->s_on = 0;
    }
    if (k->h_on) {                                      /* hats: noise with its lows off twice, a little to the right */
        const float g = lv * k->h_vel * (float)r->k_hats * (0.34f / 16.0f), ka = fm_expf(-1.0f / ((float)RN_SR * (0.006f + 0.0045f * (float)r->k_hdec)));
        for (i = 0; i < RN_BLOCK; i++) {
            const float n = kit_noise(k);
            k->h_1 += (n - k->h_1) * 0.62f;
            const float a = n - k->h_1;
            k->h_2 += (a - k->h_2) * 0.62f;
            const float s = (a - k->h_2) * k->h_amp * g;
            k->h_amp *= ka;
            L[i] += s * 0.8f; R[i] += s * 1.1f;
        }
        if (k->h_amp < 0.0006f) k->h_on = 0;
    }
}
