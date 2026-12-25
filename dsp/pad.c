/* SPDX-License-Identifier: GPL-3.0-only
 * Soft Wax: the pad (pad.h). */
#include "pad.h"
#ifndef CHORD_MAX
#define CHORD_MAX 8                                     /* (a chord's notes at most: chord.h) */
#endif

void pad_init(Pad *p)
{
    *p = (Pad){0};
    p->tone = 0.4f; p->swell = 1.2f; p->send = 0.45f; p->spread = 0.4f; p->ml = 1.0f;
    p->room = PAD_NOTES; p->max = p->max_was = PAD_NOTES;
    p->keep_len = (int)(4.0f * SR);
    p->rng.s = 0x9AD5u;
}

SW_INLINE int pad_n(const Pad *p)                       /* (inlined into the audio's RAM code: no call out to flash) */
{
    int n = 0;
    for (int k = 0; k < PAD_V; k++) n += p->v[k].gate > 0.0f;
    return n;
}
SW_INLINE void pad_go(Pad *p) { p->keep = 0; for (int k = 0; k < PAD_V; k++) p->v[k].gate = 0.0f; }
int pad_count(const Pad *p) { return pad_n(p); }

/* the chord's notes in the order the pad keeps them: the root (the lowest), its fifth, then the rest from the bottom
 * up; each once. So PAD NOTES 2 is the dub bed, root and fifth, and an overload thins it from the top of that list */
static int pad_pick(const float *notes, int n, float *out, int most)
{
    float d[CHORD_MAX];
    int m = 0, k = 0, used[CHORD_MAX] = {0}, i, j;
    for (i = 0; i < n && m < CHORD_MAX; i++) {           /* each once, low to high */
        int dup = 0;
        for (j = 0; j < m; j++) dup |= fm_fabsf(d[j] - notes[i]) < 0.01f;
        if (dup) continue;
        d[m++] = notes[i];
        for (j = m - 1; j > 0 && d[j] < d[j - 1]; j--) { float t = d[j]; d[j] = d[j - 1]; d[j - 1] = t; }
    }
    if (!m || most <= 0) return 0;
    out[k++] = d[0]; used[0] = 1;
    for (i = 1; i < m && k < most; i++) {                /* its fifth (or a fifth above in any octave) */
        int st = (int)(d[i] - d[0] + 0.5f) % 12;
        if (st == 7) { out[k++] = d[i]; used[i] = 1; break; }
    }
    for (i = 1; i < m && k < most; i++) if (!used[i]) out[k++] = d[i];
    return k;
}
static void pad_want(Pad *p, const float *notes, int n)  /* the chord's notes, kept in pad_pick's order (PAD_NOTES of them) */
{
    p->nwant = pad_pick(notes, n, p->want, PAD_NOTES);
}
static void pad_move(Pad *p, const float *notes, int n)  /* the voices to the notes picked: PAD NOTES, or fewer if an overload left less room */
{
    float s[PAD_NOTES];
    int room = p->room < PAD_NOTES ? p->room : PAD_NOTES, m, j;
    if (p->max < room) room = p->max < 1 ? 1 : p->max;
    if (notes != p->want) pad_want(p, notes, n);
    m = pad_pick(p->want, p->nwant, s, room);
    for (int k = 0; k < PAD_V; k++) {                     /* a note the chord no longer has: it fades */
        PadVoice *v = &p->v[k];
        int keep = 0;
        for (j = 0; j < m; j++) keep |= fm_fabsf(v->note - s[j]) < 0.01f;
        if (!keep) v->gate = 0.0f;
    }
    for (j = 0; j < m; j++) {
        int k, at = -1;
        for (k = 0; k < PAD_V; k++)                       /* still sounding (or fading): it goes on */
            if ((p->v[k].gate > 0.0f || p->v[k].env > 1e-3f) && fm_fabsf(p->v[k].note - s[j]) < 0.01f) { at = k; break; }
        if (at < 0)                                       /* else a silent voice, else the quietest fading one */
            for (k = 0; k < PAD_V; k++)
                if (p->v[k].gate <= 0.0f && (at < 0 || p->v[k].env < p->v[at].env)) at = k;
        if (at < 0) continue;
        PadVoice *v = &p->v[at];
        if (fm_fabsf(v->note - s[j]) >= 0.01f) {          /* a new note: from a random point, so the saws don't line up */
            v->note = s[j];
            v->ph[0] = 0.5f + 0.5f * rng_f(&p->rng);
            v->ph[1] = 0.5f + 0.5f * rng_f(&p->rng);
        }
        v->gate = 1.0f;
    }
}

void pad_chord(Pad *p, const float *notes, int n)
{
    if (p->level <= 0.0f && !p->track) return;
    p->keep = p->keep_len;
    if (p->level > 0.0f) pad_move(p, notes, n);
    else pad_want(p, notes, n);                         /* (LEVEL OFF, +PAD: the chord followed, nothing sounding) */
}

void pad_retune(Pad *p, const float *notes, int n) { if (pad_n(p)) pad_move(p, notes, n); else if (p->keep > 0 && p->track) pad_want(p, notes, n); }
SW_HOT void pad_hold(Pad *p) { if (p->keep > 0) p->keep = p->keep_len; }   /* (engine_post's: RAM code) */
void pad_off(Pad *p) { pad_go(p); }
void pad_cut(Pad *p) { pad_go(p); for (int k = 0; k < PAD_V; k++) p->v[k].env = p->v[k].gate = 0.0f; }

void pad_room(Pad *p, int room)                         /* (Theo: the pad stayed gone, or one quiet note, after an overload) */
{
    p->room = room < 0 ? 0 : room > PAD_NOTES ? PAD_NOTES : room;
    if (p->keep > 0 && p->level > 0.0f && p->nwant) pad_move(p, p->want, p->nwant);
}

void pad_shed(Pad *p, int max)
{
    while (pad_n(p) > max) {
        int hi = -1, j;
        for (int k = 0; k < PAD_V; k++) {                 /* the last picked first (the root, then its fifth, stay longest) */
            if (p->v[k].gate <= 0.0f) continue;
            if (hi < 0) { hi = k; continue; }
            int a = PAD_NOTES, b = PAD_NOTES;
            for (j = 0; j < p->nwant; j++) { if (fm_fabsf(p->want[j] - p->v[k].note) < 0.01f) a = j; if (fm_fabsf(p->want[j] - p->v[hi].note) < 0.01f) b = j; }
            if (a > b || (a == b && p->v[k].note > p->v[hi].note)) hi = k;
        }
        p->v[hi].gate = 0.0f;
    }
}

SW_INLINE float pad_saw(float ph, float dt)               /* a saw, its jump smoothed (polyBLEP) */
{
    float s = 2.0f * ph - 1.0f;
    if (ph < dt) { float t = ph / dt; s -= t + t - t * t - 1.0f; }
    else if (ph > 1.0f - dt) { float t = (ph - 1.0f) / dt; s -= t * t + t + t + 1.0f; }
    return s;
}

SW_HOT void pad_block(Pad *p, float *L, float *R, float *rv, int n)
{
    int k, i, on = 0;
    if (p->keep > 0 && (p->keep -= n) <= 0) pad_go(p);   /* two bars after the last stab: let go */
    for (k = 0; k < PAD_V; k++) {
        PadVoice *v = &p->v[k];
        if (v->gate <= 0.0f && v->env <= 0.0f) continue;
        on = 1;
    }
    p->lvl += (p->level - p->lvl) * 0.05f;                /* (no zipper on LEVEL) */
    if (p->level <= 0.0f && p->lvl < 1e-3f && pad_n(p)) {   /* LEVEL down to OFF: let go (it costs nothing then) */
        if (p->track) for (k = 0; k < PAD_V; k++) p->v[k].gate = 0.0f;   /* (+PAD: silent, but the chord still held) */
        else pad_go(p);
    }
    if (!on) { p->y[0] = p->y[1] = 0.0f; p->lp[0][0] = p->lp[0][1] = p->lp[1][0] = p->lp[1][1] = 0.0f; return; }
    p->sh += (p->shift - p->sh) * (p->glide > 0.0f ? tc(p->glide * 0.25f, SR / (float)n) : 0.015f);   /* OCTAVE, PITCH: a semitone over GLIDE (0: ~50 ms) */
    if (fm_fabsf(p->shift - p->sh) < (p->glide > 0.0f ? 0.02f : 0.001f)) p->sh = p->shift;   /* (the last 2 cents: there) */
    p->drift += (float)n * (0.11f / SR);
    if (p->drift >= 1.0f) p->drift -= 1.0f;
    const float wide = clampf(p->spread - 0.4f, 0.0f, 0.6f) * (1.0f / 0.6f);   /* SPREAD past where it was: 0 .. 1 */
    const float lean = 0.5f + 0.5f * clampf(p->spread, 0.0f, 1.0f), fan = 0.6f * wide;   /* (0.4: 0.7, no fan, as before) */
    float cents = (6.0f + 3.0f * fm_sinf(TWO_PI * p->drift)) * (1.0f + 1.2f * wide), dc = cents * (1.0f / 100.0f);
    for (k = 0; k < PAD_V; k++) {                         /* each saw's step this block (half rate) */
        PadVoice *v = &p->v[k];
        if (v->gate <= 0.0f && v->env <= 0.0f) continue;
        float f = mtof(v->note + p->sh);
        v->inc[0] = f * fm_exp2f(dc * (1.0f / 12.0f)) * (1.0f / DR);
        v->inc[1] = f * fm_exp2f(-dc * (1.0f / 12.0f)) * (1.0f / DR);
        if (v->inc[0] > 0.45f) v->inc[0] = v->inc[1] = 0.0f;   /* (too high for half rate: silent) */
    }
    const float ka = tc(p->swell, DR), kr = tc(1.5f * p->swell, DR);
    const float kl = onepole(250.0f * fm_exp2f(4.0f * clampf(p->tone + p->mv + 0.5f * p->mt, 0.0f, 1.0f)), DR);   /* (MOVE: TONE swept up; an LFO) */
    const float g = PAD_GAIN * p->lvl * p->ml, pg = clampf(p->mp, -1.0f, 1.0f);   /* (an LFO on LEVEL, PAN) */
    const float sc = clampf(p->sc, 0.0f, 1.0f), dr = tc(0.12f, DR);   /* DUCK: the dip falls with the kick, back over ~0.1 s */
    for (i = 0; i + 1 < n; i += 2) {
        float a = 0.0f, b = 0.0f;
        for (k = 0; k < PAD_V; k++) {
            PadVoice *v = &p->v[k];
            if (v->gate <= 0.0f && v->env <= 0.0f) continue;
            if (v->gate > v->env) v->env += (v->gate - v->env) * ka;
            else v->env += (v->gate - 0.05f - v->env) * kr;   /* (aiming a little under: it ends, ~3 swells after) */
            if (v->env <= 0.0f) { v->env = 0.0f; continue; }
            float s0 = pad_saw(v->ph[0], v->inc[0]), s1 = pad_saw(v->ph[1], v->inc[1]);
            v->ph[0] += v->inc[0]; if (v->ph[0] >= 1.0f) v->ph[0] -= 1.0f;
            v->ph[1] += v->inc[1]; if (v->ph[1] >= 1.0f) v->ph[1] -= 1.0f;
            float pf = k & 1 ? fan : -fan;                /* (SPREAD: the notes fanned, every other one each way) */
            a += v->env * (1.0f - pf) * (lean * s0 + (1.0f - lean) * s1);   /* (each saw leans to its side: width) */
            b += v->env * (1.0f + pf) * ((1.0f - lean) * s0 + lean * s1);
        }
        p->lp[0][0] += (a - p->lp[0][0]) * kl; p->lp[0][1] += (p->lp[0][0] - p->lp[0][1]) * kl;
        p->lp[1][0] += (b - p->lp[1][0]) * kl; p->lp[1][1] += (p->lp[1][0] - p->lp[1][1]) * kl;
        if (sc > p->dk) p->dk += (sc - p->dk) * 0.5f; else p->dk += (sc - p->dk) * dr;
        float gd = g * (1.0f - 0.9f * p->duck * p->dk);
        float yl = p->lp[0][1] * gd * (1.0f - pg), yr = p->lp[1][1] * gd * (1.0f + pg);
        float ml = 0.5f * (p->y[0] + yl), mr = 0.5f * (p->y[1] + yr);   /* back to the full rate: halfway, then the sample */
        L[i] += ml; R[i] += mr; L[i + 1] += yl; R[i + 1] += yr;
        rv[i] += p->send * 0.5f * (ml + mr); rv[i + 1] += p->send * 0.5f * (yl + yr);
        p->y[0] = yl; p->y[1] = yr;
    }
}
