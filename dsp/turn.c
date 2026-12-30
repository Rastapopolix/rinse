/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis
 * Rinse: TURNS and BUILDS, what a drummer does because of where the tune is (Theo 2026-12-29: "drum hit lead ups .. placed
 * naturally in a complete piece .. what about turns?"). Decided at each bar's top:
 *   a TURN over the end of a phrase: two steps every 4 bars, four every 8, the whole bar every 16 and at the end of a
 *   song's row. Cut from the break's own slices, over the chop, from the seed and the bar: a locked chop turns the same way.
 *   a BUILD over the last bars before a fuller scene (ev_ahead, the app's: only it knows what comes): the break's snare or
 *   kick in quarters, 8ths, 16ths, louder and a little higher as it goes, the chop and the bass thinning under it; then
 *   GAP's silence, and the drop. */
#define BD_KEY 61u                                      /* (the build's voice) */

/* upper case a hit, lower case two, '=' the chop's own step, '.' nothing. K kick, S snare, H hat */
static const char TN_2[6][3] = {"=s", ".S", "Ks", ".=", "hs", "=t"};       /* (t: a snare in three) */
static const char TN_4[6][5] = {"K.SS", "KsSs", "SKss", "HSsS", "kSsS", "S.ss"};
static const char TN_8[6][9] = {"KHSKsKSs", "K.SkSSss", "KSKSkSss", "KHS.KSss", "KKS.S.ss", "K=S=KsSs"};

const RnStep *rinse_step(const Rinse *r, uint32_t i)    /* what plays on a step: the turn's, or the chop's */
{
    const uint32_t from = 8u - r->tn_len;
    return r->play && r->tn_len && (i ^ r->step) < 8u && i % 8u >= from ? &r->tn[i % 8u - from] : &r->plan[i];
}
static uint32_t tn_pick(const Rinse *r, uint32_t brk, uint32_t c, uint32_t i)   /* a slice that starts with c, from that break (BY DRUM's first) */
{
    const uint8_t *cl;
    uint32_t k, n = 0, at;
    if (r->from[c]) brk = r->from[c] - 1u;
    cl = r->cls + brk * BRK_SLICES;
    for (k = 0; k < BRK_SLICES; k++) n += cl[k] == c;
    if (!n) return brk * BRK_SLICES + i;
    at = rn_draw(r->seed + r->bars, i, 22) * n >> 8;
    for (k = 0; k < BRK_SLICES; k++) if (cl[k] == c && !at--) break;
    return brk * BRK_SLICES + k;
}
static void tn_bar(Rinse *r)                            /* a bar's top, after rn_bar: r->bars is this one, from 1 */
{
    const uint32_t b = r->bars, t = r->turn, sd = r->seed + b, was = r->bd_len;
    uint32_t lift = 0, i, n = 0;
    const uint32_t left = ev_ahead(r, &lift);           /* bars to the next scene, this one too (0: not known); lift: its break's level + 1 if it is fuller */
    r->tn_len = r->bd_len = r->hush = 0; r->bd_left = 0;
    r->fl_left = (uint8_t)(lift ? left > 255u ? 255u : left : 0u);
    if (!lift || b == 1u) r->fl_span = 0.0f;            /* (a scene has just come in: this fall is over) */
    if (left && lift && r->build) {
        uint32_t len = 1u << (r->build - 1u);
        while (len > b + left - 1u) len >>= 1;          /* (a row shorter than its build) */
        if (left <= len) { r->bd_len = (uint8_t)len; r->bd_at = (uint8_t)(len - left); r->bd_lvl = (uint8_t)(lift - 1u); r->bd_tick = -1; }
    }
    if (was && !r->bd_len) {                            /* the drop: all open, at once */
        r->bd_pat = r->bd_bass = 1.0f; rn_fade(r, BD_KEY);
        if (!r->h_filter) r->hp_f = 0.0f;
    }
    if (r->bd_len) {
        if (!was) {
            r->bd_pat = r->bd_bass = 1.0f; r->bd_sl[0] = 0; r->bd_sl[1] = 2;
            for (n = 0; n < 2u; n++) for (i = 0; i < RN_STEPS; i++) { const uint32_t s = r->plan[(i + 2u * n) % RN_STEPS].slice; if (r->cls[s] == n) { r->bd_sl[n] = (uint8_t)s; break; } }
        }
        return;
    }
    if (!t) return;
    if (!(b & 15u) || (left == 1u && b >= 4u)) n = 8;
    else if (!(b & 7u)) n = rn_draw(sd, 0, 20) < 60u + t * 20u ? 4u : 0u;
    else if (!(b & 3u) || left == 1u) n = rn_draw(sd, 0, 20) < t * 14u ? 2u : 0u;
    if (!n) return;
    {
        const uint32_t k = rn_draw(sd, 0, 21) * 6u >> 8, base = (r->step & 8u) + 8u - n;
        const char *p = n == 8u ? TN_8[k] : n == 4u ? TN_4[k] : TN_2[k];
        for (i = 0; i < n; i++) {
            const uint32_t at = base + i, brk = r->plan[at].slice / BRK_SLICES;
            const char c = p[i];
            RnStep s = {0, 1, 0, 0, 0, 0};
            if (c == '=') { r->tn[i] = r->plan[at]; continue; }
            if (c == '.') { s = r->plan[at]; s.gap = 1; s.rolls = 1; r->tn[i] = s; continue; }
            s.slice = (uint8_t)tn_pick(r, brk, c == 'K' || c == 'k' ? 0u : c == 'H' || c == 'h' ? 2u : 1u, at);
            if (c == 't') s.rolls = 3;
            else if (c >= 'a') s.rolls = c == 's' && i + 1u == n && rn_draw(sd, at, 23) < t * 8u ? 4u : 2u;
            else if (c == 'S' && t > 10u && rn_draw(sd, at, 23) < (t - 10u) * 12u) s.rolls = 2;
            s.bend = (uint8_t)rn_draw(sd, at, 6); s.flip = (uint8_t)rn_draw(sd, at, 13);
            r->tn[i] = s;
        }
    }
    r->tn_len = (uint8_t)n;
}
static RN_HOT int tn_full(const Rinse *r) { return r->tn_len > 2u && r->step % 8u >= 8u - r->tn_len; }   /* a big turn sounding: the DRUMS play it too */

/* where in the build: what is left of it, in 32nds */
static RN_HOT void bd_where(Rinse *r)
{
    static const uint8_t GAP[4] = {0, 4, 8, 16};
    const uint32_t len = rn_len(r), q = r->q8 * 4u / len, tick = r->step % 8u * 4u + (q > 3u ? 3u : q), two = len > r->f16 * 2u ? 1u : 0u;
    if (!r->bd_len) return;
    r->bd_left = (uint8_t)(r->bd_len * 32u - (r->bd_at * 32u + tick));
    {
        const uint32_t n = r->bd_left, eighths = r->bd_len == 1u ? 24u : r->bd_len == 2u ? 48u : 64u, gap = (uint32_t)GAP[r->bd_gap & 3u] >> two;   /* (halftime: as long to the ear) */
        r->bd_part = n > eighths ? 0u : n > (r->bd_len == 1u ? 16u : 32u) ? 1u : 2u;
        r->hush = n <= gap;
        r->bd_last = (uint8_t)gap;
    }
}
static RN_HOT void bd_clock(Rinse *r)                   /* the clock's part of a block */
{
    static const float PAT[3] = {1.0f, 0.6f, 0.0f}, BASS[3] = {1.0f, 0.6f, 0.35f};
    const uint32_t was = r->hush;
    float x;
    if (!r->bd_len) return;
    bd_where(r);
    r->bd_pat += (PAT[r->bd_part] - r->bd_pat) * 0.02f;
    r->bd_bass += ((r->hush ? 0.0f : BASS[r->bd_part]) - r->bd_bass) * (r->hush ? 0.1f : 0.02f);
    if (r->hush) {
        if (!was || !r->bd_out) { r->bd_out = 1; rn_fade(r, 0); rn_fade(r, BD_KEY); rinse_bass_off(r); ev_slice_off(); }
        return;
    }
    r->bd_out = 0;
    if (r->bd_tick == (int32_t)r->bd_left) return;
    r->bd_tick = r->bd_left;
    {
        const uint32_t tick = r->bd_len * 32u - r->bd_left, every = (8u >> r->bd_part) >> (rn_len(r) > r->f16 * 2u), beat = 8u >> (rn_len(r) > r->f16 * 2u);
        uint32_t snare = r->bd_hit != 1u;
        if (tick % every || r->h_stutter) return;
        if (r->bd_hit == 2u) snare = r->bd_part ? tick % beat != 0u : tick / beat & 1u;     /* BOTH: kick and snare by turns, then the kick on the beats */
        x = (float)tick / (float)(r->bd_len * 32u);
        rn_start(r, r->bd_sl[snare], (uint32_t)((float)rn_rate(r) * fm_exp2f(x * (4.0f / 12.0f))), 0, BD_KEY, r->bd_left <= r->bd_last + every, 0.5f + 0.5f * x);   /* (the last into the echo) */
        if (r->dropped) return;
        if (snare) kit_snare(r, 0.45f + 0.5f * x); else kit_kick(r, 0.5f + 0.5f * x);
        ev_slice(r->bd_sl[snare], 0.5f + 0.5f * x);
    }
}
/* FALL (Theo 2026-12-31: "a pitch-down glide option for a pad in the bar before a drop"): over the last 1/2 to 4 bars before
 * a fuller scene (as a BUILD: ev_ahead) the pad slides down, slowly at first, and is at the bottom as the drop comes, or as
 * GAP's silence does; on the drop it is back in key at once. A scene asked for late: a shorter fall, all of it */
static void fl_ask(Rinse *r)                            /* a step inside a bar: a fuller scene just asked for by hand */
{
    uint32_t lift = 0;
    const uint32_t left = r->pfall && !r->fl_left ? ev_ahead(r, &lift) : 0u;
    if (lift) r->fl_left = (uint8_t)(left > 255u ? 255u : left);
}
static void fl_clock(Rinse *r)
{
    static const float LEN[4] = {0.5f, 1.0f, 2.0f, 4.0f};
    if (!r->play) { if (!pad_n(&r->pad) || r->pkeys) { r->pad.fall = 0.0f; r->fl_span = 0.0f; } return; }   /* (stopped: it fades where it is) */
    if (!r->pfall || !r->fl_left || !r->bars) { r->pad.fall = 0.0f; r->fl_span = 0.0f; return; }
    {
        const uint32_t len = rn_len(r), q = r->q8 < len ? r->q8 : len;
        static const float GAP[4] = {0.0f, 0.125f, 0.25f, 0.5f};
        const float gap = !r->build ? 0.0f : len > r->f16 * 2u ? 0.5f * GAP[r->bd_gap & 3u] : GAP[r->bd_gap & 3u];   /* (the silence to come, before its build has begun too) */
        const float left = (float)r->fl_left - ((float)(r->step % 8u) + (float)q / (float)len) * 0.125f - gap;
        float x;
        if (r->fl_span <= 0.0f) { if (left > LEN[r->pfbar & 3u]) { r->pad.fall = 0.0f; return; } r->fl_span = left > 0.05f ? left : 0.05f; }
        x = rn_clamp(1.0f - left / r->fl_span, 0.0f, 1.0f);
        r->pad.fall = -(float)r->pfall * x * (0.4f + 0.6f * x);
    }
}
