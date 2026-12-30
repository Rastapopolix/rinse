/* SPDX-License-Identifier: GPL-3.0-only
 * Soft Wax: the pad (pad.h). */
#include "pad.h"
#ifndef CHORD_MAX
#define CHORD_MAX 8                                     /* (a chord's notes at most: chord.h) */
#endif

void pad_init(Pad *p)
{
    *p = (Pad){0};
    p->tone = p->tn = 0.4f; p->swell = 1.2f; p->send = 0.45f; p->spread = 0.4f; p->ml = 1.0f;
    p->room = PAD_NOTES; p->max = p->max_was = PAD_NOTES;
    p->keep_len = (int)(4.0f * SR);
    p->rng.s = 0x9AD5u;
    for (int k = 0; k < PAD_V; k++) { p->v[k].lr[0] = 4.7f + 0.23f * (float)k; p->v[k].lr[1] = 5.9f - 0.17f * (float)k; }   /* STRINGS' vibratos, Hz (GLASS: a fourteenth of them) */
    p->pa = tc(0.005f, DR); p->pr = tc(0.045f, DR); p->kh = onepole(170.0f, DR);   /* PLAY: open in 5 ms, shut over ~50 */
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
    float s[PAD_NOTES], on = 0.0f;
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
    for (int k = 0; k < PAD_V; k++) if (p->v[k].env > on) on = p->v[k].env;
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
            if (v->env <= 0.0f) v->pe = 0.0f;
            if (p->play != PP_HOLD && on > v->env) { v->env = on; v->pe = 0.0f; }   /* (pulsed, a new chord comes in at the last one's level: SWELL is the whole's, from silence) */
        }
        v->gate = 1.0f;
        if (p->play == PP_HOLD) v->pe = 1.0f;
    }
}

int pad_open(const Pad *p, float note) { return p->play == PP_HOLD || (p->left > 0 && (p->play == PP_PULSE || fm_fabsf(note - p->at) < 0.01f)); }

/* the notes held stay held (the chord, EVOLVE, SWELL as ever); PLAY only opens and shuts them. The ARP goes by the step's
 * number, not by a count of its own, so a bar plays the same each time round */
void pad_step(Pad *p, uint32_t n, int hold)
{
    float s[PAD_NOTES];
    int m = 0, i, j;
    if (p->play == PP_HOLD || p->fresh || p->keep <= 0) return;
    for (i = 0; i < PAD_V && m < PAD_NOTES; i++) if (p->v[i].gate > 0.0f) s[m++] = p->v[i].note;   /* (what an overload left) */
    if (!m) for (i = 0; i < p->nwant && i < p->max; i++) s[m++] = p->want[i];   /* (silent here, its notes out) */
    if (!m) return;
    for (i = 1; i < m; i++) for (j = i; j > 0 && s[j] < s[j - 1]; j--) { float t = s[j]; s[j] = s[j - 1]; s[j - 1] = t; }
    i = (int)(n % (uint32_t)m);
    if (p->play == PP_DOWN) i = m - 1 - i;
    else if (p->play == PP_RND) {
        uint32_t h = n * 0x9E3779B1u; h ^= h >> 15; h *= 0x85EBCA77u; h ^= h >> 13;
        i = (int)(h % (uint32_t)m);
        if (m > 1 && fm_fabsf(s[i] - p->at) < 0.01f) i = (i + 1) % m;   /* (never the same twice running) */
    }
    p->at = s[i];
    p->left = hold < BLOCK ? BLOCK : hold;
}

void pad_chord(Pad *p, const float *notes, int n)
{
    const int was = p->keep > 0;
    if (p->level <= 0.0f && !p->track) return;
    p->keep = p->keep_len;
    if (p->level > 0.0f) pad_move(p, notes, n);
    else pad_want(p, notes, n);                         /* (LEVEL OFF, +PAD: the chord followed, nothing sounding) */
    if (!was && p->play != PP_HOLD) { pad_step(p, 0u, (int)(0.12f * SR)); p->fresh = 1; }   /* (from silence: heard at once, not at the next step) */
}

void pad_retune(Pad *p, const float *notes, int n) { if (pad_n(p)) pad_move(p, notes, n); else if (p->keep > 0 && p->track) pad_want(p, notes, n); }
SW_HOT void pad_hold(Pad *p) { if (p->keep > 0) p->keep = p->keep_len; }   /* (engine_post's: RAM code) */
void pad_off(Pad *p) { pad_go(p); }
void pad_cut(Pad *p) { pad_go(p); for (int k = 0; k < PAD_V; k++) p->v[k].env = p->v[k].gate = 0.0f; p->left = 0; }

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

SW_INLINE float pad_sin(float ph)                         /* a sine from two parabolas (its harmonics under -60 dB): cheap */
{
    float x = 1.0f - 2.0f * ph, y = 4.0f * x * (1.0f - fm_fabsf(x));
    return y * (0.775f + 0.225f * fm_fabsf(y));
}

SW_HOT void pad_block(Pad *p, float *L, float *R, float *rv, int n)
{
    int k, i, on = 0;
    float to[PAD_V];                                      /* PLAY: open or shut, each note (one the chord has left: shut) */
    for (k = 0; k < PAD_V; k++) to[k] = p->play == PP_HOLD || (p->v[k].gate > 0.0f && pad_open(p, p->v[k].note)) ? 1.0f : 0.0f;
    if (p->left > 0) p->left -= n;                        /* (counted with nothing sounding too: its notes may be going out) */
    p->fresh = 0;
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
    if (!on) { p->sh = p->shift; p->y[0] = p->y[1] = 0.0f; p->lp[0][0] = p->lp[0][1] = p->lp[1][0] = p->lp[1][1] = p->hp[0] = p->hp[1] = 0.0f; return; }   /* (silent: it comes back where it belongs, no slide) */
    p->sh += (p->shift - p->sh) * (p->glide > 0.0f ? tc(p->glide * 0.25f, SR / (float)n) : 0.015f);   /* OCTAVE, PITCH: a semitone over GLIDE (0: ~50 ms) */
    if (fm_fabsf(p->shift - p->sh) < (p->glide > 0.0f ? 0.02f : 0.001f)) p->sh = p->shift;   /* (the last 2 cents: there) */
    p->drift += (float)n * (0.11f / SR);
    if (p->drift >= 1.0f) p->drift -= 1.0f;
    const float wide = clampf(p->spread - 0.4f, 0.0f, 0.6f) * (1.0f / 0.6f);   /* SPREAD past where it was: 0 .. 1 */
    const int snd = p->sound;
    const float lean = 0.5f + 0.5f * clampf(p->spread, 0.0f, 1.0f), fan = 0.6f * wide;   /* (0.4: 0.7, no fan, as before) */
    float cents = (6.0f + 3.0f * fm_sinf(TWO_PI * p->drift)) * (1.0f + 1.2f * wide), dc = cents * (1.0f / 100.0f);
    const float bt = (float)n * (1.0f / SR) * (snd == PS_GLASS ? 0.07f : 1.0f);
    for (k = 0; k < PAD_V; k++) {                         /* each saw's step this block (half rate) */
        PadVoice *v = &p->v[k];
        if (v->gate <= 0.0f && v->env <= 0.0f) continue;
        float f = mtof(v->note + p->sh + p->fall);
        v->inc[0] = f * fm_exp2f(dc * (1.0f / 12.0f)) * (1.0f / DR);
        v->inc[1] = f * fm_exp2f(-dc * (1.0f / 12.0f)) * (1.0f / DR);
        if (snd != PS_SAW) {                              /* (once a block: slow enough) */
            for (i = 0; i < 2; i++) {
                v->lf[i] += bt * v->lr[i]; if (v->lf[i] >= 1.0f) v->lf[i] -= 1.0f;
                v->mo[i] = pad_sin(v->lf[i]);
            }
            if (snd == PS_STRINGS) {                      /* each saw its own player: wider apart, its own vibrato (~8 cents), in as the note swells */
                v->inc[0] *= 1.0f + 0.003f + 0.0045f * v->env * v->mo[0];
                v->inc[1] *= 1.0f - 0.003f + 0.0045f * v->env * v->mo[1];
            } else {                                      /* the note itself, and two octaves over it a hair wide of true */
                v->inc[1] = v->inc[0] * 4.0f; v->inc[0] = f * (1.0f / DR);
                v->mo[0] = 0.5f + 0.5f * v->mo[0]; v->mo[1] = 0.5f + 0.5f * v->mo[1];
                if (v->inc[1] > 0.45f) { v->inc[1] = 0.0f; v->ph[1] = 0.0f; }
            }
        }
        if (v->inc[0] > 0.45f) v->inc[0] = v->inc[1] = 0.0f;   /* (too high for half rate: silent) */
    }
    const float ka = tc(p->swell, DR), kr = tc(1.5f * p->swell, DR);
    p->tn += (p->tone - p->tn) * 0.06f; p->rs += (p->reso - p->rs) * 0.06f;
    /* CUT and RESO: a two-pole low-pass (trapezoidal state-variable, steady under a sweep). With RESO at 0 its two poles
     * lie together, as the two one-poles it takes the place of */
    float fc = (snd == PS_GLASS ? 700.0f : snd == PS_STRINGS ? 480.0f : 250.0f) * fm_exp2f((snd == PS_GLASS ? 3.4f : 3.6f + 0.4f * (float)(snd == PS_SAW)) * clampf(p->tn + p->mv + 0.5f * p->mt, 0.0f, 1.25f));   /* (MOVE: swept up; an LFO) */
    if (fc > 9000.0f) fc = 9000.0f;
    const float fg = fm_tanf(0.5f * TWO_PI * fc / DR), fk = 2.0f * fm_exp2f(-3.8f * clampf(p->rs, 0.0f, 1.0f)), a1 = 1.0f / (1.0f + fg * (fg + fk)), a2 = fg * a1, a3 = fg * a2;
    const float pa = p->pa, pr = p->pr, kh = p->kh;
    const float g = (1.0f - 0.35f * p->rs) * (snd == PS_GLASS ? 0.62f : 1.0f) * PAD_GAIN * p->lvl * p->ml, pg = clampf(p->mp, -1.0f, 1.0f);   /* (an LFO on LEVEL, PAN) */
    const float sc = clampf(p->sc, 0.0f, 1.0f), dr = tc(0.12f, DR);   /* DUCK: the dip falls with the kick, back over ~0.1 s */
    for (i = 0; i + 1 < n; i += 2) {
        float a = 0.0f, b = 0.0f;
        for (k = 0; k < PAD_V; k++) {
            PadVoice *v = &p->v[k];
            if (v->gate <= 0.0f && v->env <= 0.0f) continue;
            if (v->gate > v->env) v->env += (v->gate - v->env) * ka;
            else v->env += (v->gate - 0.05f - v->env) * kr;   /* (aiming a little under: it ends, ~3 swells after) */
            if (v->env <= 0.0f) { v->env = 0.0f; continue; }
            if (p->play != PP_HOLD || v->pe < 1.0f) {
                v->pe += (to[k] - v->pe) * (to[k] > v->pe ? pa : pr);
                if (v->pe < 1e-4f) { v->pe = 0.0f; continue; }   /* (shut: it costs nothing) */
                if (v->pe > 0.9999f) v->pe = 1.0f;
            }
            const float en = v->env * v->pe;
            float s0, s1;
            if (snd == PS_GLASS) {                        /* a sine, its twelfth (sin 3x, from it) and its second octave, each coming and going on its own */
                const float s = pad_sin(v->ph[0]), h = pad_sin(v->ph[1]), t3 = s * (3.0f - 4.0f * s * s);
                const float c = 0.8f * s, hh = 0.42f * h, tt = 0.2f * t3;
                s0 = c + v->mo[0] * hh + v->mo[1] * tt; s1 = c + v->mo[1] * hh + v->mo[0] * tt;
            } else { s0 = pad_saw(v->ph[0], v->inc[0]); s1 = pad_saw(v->ph[1], v->inc[1]); }
            v->ph[0] += v->inc[0]; if (v->ph[0] >= 1.0f) v->ph[0] -= 1.0f;
            v->ph[1] += v->inc[1]; if (v->ph[1] >= 1.0f) v->ph[1] -= 1.0f;
            float pf = k & 1 ? fan : -fan;                /* (SPREAD: the notes fanned, every other one each way) */
            a += en * (1.0f - pf) * (lean * s0 + (1.0f - lean) * s1);   /* (each saw leans to its side: width) */
            b += en * (1.0f + pf) * ((1.0f - lean) * s0 + lean * s1);
        }
        const float ax = a - p->lp[0][1], ab = a1 * p->lp[0][0] + a2 * ax, al = p->lp[0][1] + a2 * p->lp[0][0] + a3 * ax;
        const float bx = b - p->lp[1][1], bb = a1 * p->lp[1][0] + a2 * bx, bl = p->lp[1][1] + a2 * p->lp[1][0] + a3 * bx;
        p->lp[0][0] = 2.0f * ab - p->lp[0][0]; p->lp[0][1] = 2.0f * al - p->lp[0][1];
        p->lp[1][0] = 2.0f * bb - p->lp[1][0]; p->lp[1][1] = 2.0f * bl - p->lp[1][1];
        float oa = al, ob = bl;
        if (snd == PS_STRINGS) { p->hp[0] += (oa - p->hp[0]) * kh; p->hp[1] += (ob - p->hp[1]) * kh; oa -= p->hp[0]; ob -= p->hp[1]; }
        if (sc > p->dk) p->dk += (sc - p->dk) * 0.5f; else p->dk += (sc - p->dk) * dr;
        float gd = g * (1.0f - 0.9f * p->duck * p->dk);
        float yl = oa * gd * (1.0f - pg), yr = ob * gd * (1.0f + pg);
        float ml = 0.5f * (p->y[0] + yl), mr = 0.5f * (p->y[1] + yr);   /* back to the full rate: halfway, then the sample */
        L[i] += ml; R[i] += mr; L[i + 1] += yl; R[i + 1] += yr;
        rv[i] += p->send * 0.5f * (ml + mr); rv[i + 1] += p->send * 0.5f * (yl + yr);
        p->y[0] = yl; p->y[1] = yr;
    }
}
