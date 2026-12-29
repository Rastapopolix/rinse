/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis */
/* PERFORM and the MACROS (FX), for playing Rinse live (Theo 2026-12-29).
 * PERFORM's white keys: 1-4, held: ONLY break A, B, C or the DRUMS; 5-8: each of them muted, or back; 9-16: the scenes.
 * BLND goes from A through B to C over the three's own knobs on BREAKS: nothing of its own to keep.
 * A MACRO turns up to four settings together, each from its FROM to its TO. It moves them only while it turns, so each can
 * still be turned by hand. What it moves is kept with the scene (sc_pack). */
enum { MC_N = 4, MC_SLOTS = 4 };
typedef struct { uint8_t to, a, b; } McSlot;            /* the setting (+ 1; 0 none), at the macro's 0 and at its top */
static const McSlot MC_0[MC_N][MC_SLOTS] = {            /* at power-on: CHAOS, DIRT, SPACE, DRUMS */
    {{K_CHOP + 1, 0, 18}, {K_ROLLS + 1, 0, 12}, {K_GAPS + 1, 0, 6}, {0, 0, 0}}, {{K_CRUNCH + 1, 0, 14}, {K_DRIVE + 1, 6, 18}, {K_KHARD + 1, 9, 18}, {0, 0, 0}},
    {{K_PAD + 1, 0, 15}, {K_PTONE + 1, 4, 20}, {K_ECHO + 1, 12, 20}, {0, 0, 0}}, {{K_KX + 1, 0, 20}, {K_KHATS + 1, 3, 13}, {K_TURN + 1, 0, 16}, {0, 0, 0}}};
static McSlot mc[MC_N][MC_SLOTS];
static uint8_t mc_was[MC_N], mc_at;                     /* each macro as it last moved its own; MAP's slot, 0 .. 15 */
static int mc_can(uint32_t k) { return k < K_SOUNDS && !(k >= K_MAC1 && k <= K_MAC4) && k != K_LINE && k != K_PHRS; }   /* (those two copy steps as they turn; a macro no macro) */
static void mc_seen(void) { uint32_t i; for (i = 0; i < MC_N; i++) mc_was[i] = kn[K_MAC1 + i]; }
static void mc_run(void)                                /* a macro turned, by hand, a CC or crow: its settings with it */
{
    uint32_t m, i, f = irq_save();                      /* (a scene may come in on the bar meanwhile) */
    for (m = 0; m < MC_N; m++) {
        const int32_t p = kn[K_MAC1 + m], top = KN[K_MAC1].max;
        if (p == mc_was[m]) continue;
        mc_was[m] = (uint8_t)p;
        for (i = 0; i < MC_SLOTS; i++) {
            const McSlot *s = &mc[m][i];
            if (s->to) { const int32_t d = ((int32_t)s->b - (int32_t)s->a) * p; kn[s->to - 1u] = (uint8_t)((int32_t)s->a + (d + (d < 0 ? -top / 2 : top / 2)) / top); }
        }
    }
    irq_restore(f);
}
static void mc_pack(uint8_t *s)                         /* in a scene: 1, then the sixteen */
{
    uint32_t i;
    *s++ = 1;
    for (i = 0; i < MC_N * MC_SLOTS; i++) { const McSlot *m = &mc[0][0] + i; *s++ = m->to; *s++ = m->a; *s++ = m->b; }
}
static void mc_load(const uint8_t *s)                   /* and back, every value checked; a scene from before them: as at power-on */
{
    uint32_t i;
    const int own = *s++ == 1u;
    for (i = 0; i < MC_N * MC_SLOTS; i++, s += 3) {
        McSlot m = *(&MC_0[0][0] + i);
        if (own) { m.to = s[0]; m.a = s[1]; m.b = s[2]; }
        if (!m.to || !mc_can(m.to - 1u)) m.to = m.a = m.b = 0;
        else { const uint8_t top = KN[m.to - 1u].max; if (m.a > top) m.a = top; if (m.b > top) m.b = top; }
        *(&mc[0][0] + i) = m;
    }
}
static uint32_t mc_as(uint32_t k, int32_t *v)
{
    const McSlot *s = &mc[0][0] + mc_at;
    if ((k != K_MMFROM && k != K_MMTO) || !s->to) return k;
    *v = k == K_MMFROM ? s->a : s->b;
    return s->to - 1u;
}
static void mc_turn(uint32_t k, int32_t t)              /* MAP: SLOT, SET, FROM, TO. A setting just picked goes from where it is to its top; FROM and TO are heard as they turn */
{
    McSlot *s = &mc[0][0] + mc_at;
    int32_t v;
    if (k == K_MMAT) { v = (int32_t)mc_at + t; mc_at = (uint8_t)(v < 0 ? 0 : v > 15 ? 15 : v); return; }
    if (k == K_MMSET) {
        const int32_t d = t > 0 ? 1 : -1;
        for (v = s->to; t; t -= d) { do v += d; while (v > 0 && v <= (int32_t)K_SOUNDS && !mc_can((uint32_t)v - 1u)); if (v < 0) v = 0; if (v > (int32_t)K_SOUNDS) v = K_SOUNDS; }
        if (v == s->to) return;
        s->to = (uint8_t)v; s->a = v ? kn[v - 1] : 0u; s->b = v ? KN[v - 1].max : 0u;
        return;
    }
    if (!s->to) return;
    {
        uint8_t *p = k == K_MMFROM ? &s->a : &s->b;
        v = (int32_t)*p + t; v = v < 0 ? 0 : v > KN[s->to - 1u].max ? KN[s->to - 1u].max : v;
        *p = (uint8_t)v; kn[s->to - 1u] = (uint8_t)v;
    }
}

/* ---- BLND: 0 A, 10 B, 20 C ---- */
static int32_t pf_place(void) { const int32_t a = kn[K_MIXA], b = kn[K_MIXB], c = kn[K_MIXC], n = a + b + c; return n ? (10 * b + 20 * c + n / 2) / n : 0; }
static void pf_blend(int32_t t)
{
    int32_t p = pf_place() + t;
    p = p < 0 ? 0 : p > 20 ? 20 : p;
    kn[K_MIXA] = (uint8_t)(p < 10 ? 20 - 2 * p : 0); kn[K_MIXB] = (uint8_t)(p <= 10 ? 2 * p : 40 - 2 * p); kn[K_MIXC] = (uint8_t)(p > 10 ? 2 * p - 20 : 0);
}
static void sc_go(uint32_t i);
static void pf_keys(uint32_t held, uint32_t down)       /* PERFORM's white keys (none on another page: ONLY lets go) */
{
    static const char *const ON[4] = {"A OFF", "B OFF", "C OFF", "DRUM OFF"}, *const BACK[4] = {"A BACK", "B BACK", "C BACK", "DRUM BACK"};
    static uint8_t last;                                /* (two held: the later) */
    uint32_t i;
    for (i = 0; i < 4u; i++) if (down >> i & 1u) last = (uint8_t)i;
    if (!(held >> last & 1u)) for (i = 0; i < 4u; i++) if (held >> i & 1u) { last = (uint8_t)i; break; }
    RN.solo = held >> last & 1u ? (uint8_t)(last + 1u) : 0u;
    for (i = 0; i < 4u; i++) if (down >> (4u + i) & 1u) { RN.mute3 ^= (uint8_t)(1u << i); say(RN.mute3 >> i & 1u ? ON[i] : BACK[i]); }
    for (i = 0; i < 8u; i++) if (down >> (8u + i) & 1u) sc_go(i);
}
