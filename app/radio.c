/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis */
/* The RADIO (EDIT, a fourth time): Rinse left alone, as a pirate station all night. It goes from scene to scene of those you have kept, each for
 * LONG bars, never the same twice running, with a new chop every so often and now and then a REWIND, as a crowd would ask for. dsp/radio.c is how
 * it sounds from the street. It needs two scenes. Nothing is written to the flash and no scene is changed; the SONG rests meanwhile. A scene you
 * bring in by hand, with its key or PRESETS, takes it over: the RADIO is off. Off at every power-on. */
static const uint8_t RD_BARS[4] = {8, 16, 32, 64};
static volatile uint8_t rd_next;                        /* the scene to come (+ 1; 0: none) */
static uint8_t rd_new, rd_rew;                          /* a scene has just come in; it has had its REWIND, or won't */
static uint32_t rd_rng = 0x9E3779B9u, rd_until;
static uint32_t rd_draw(uint32_t n) { rd_rng ^= rd_rng << 13; rd_rng ^= rd_rng >> 17; rd_rng ^= rd_rng << 5; return (rd_rng >> 8) % n; }
static uint32_t rd_count(void) { uint32_t i, n = 0; for (i = 0; i < SC_N; i++) n += (uint32_t)sc_has(i); return n; }
static int rd_on(void) { return kn[K_RADIO] != 0; }
static uint32_t rd_len(void) { return RD_BARS[kn[K_RDLONG] & 3u]; }
static void rd_pick(void)                               /* the next: any kept but the one playing */
{
    uint32_t n = 0, i, k;
    for (i = 0; i < SC_N; i++) n += sc_has(i) && i + 1u != sc_now;
    if (!n) { rd_next = 0; return; }
    k = rd_draw(n);
    for (i = 0; i < SC_N; i++) if (sc_has(i) && i + 1u != sc_now && !k--) break;
    rd_next = (uint8_t)(i + 1u);
}
static void rd_off(void) { if (rd_on()) { kn[K_RADIO] = 0; rd_next = 0; } }
static void rd_turn(int32_t t)                          /* its first knob */
{
    if (t < 0) { if (rd_on()) say("OFF AIR"); rd_off(); return; }
    if (!t || rd_on()) return;
    if (rd_count() < 2u) { say("KEEP TWO"); return; }
    rd_rng ^= fm1_ms * 2654435761u; if (!rd_rng) rd_rng = 1u;
    sc_q = 0; sg_ask = 0; kn[K_RADIO] = 1; rd_new = 1; rd_pick(); say("ON AIR");
    if (!RN.play) { sg_off = RN.go_bars = RN.go_pulses = 0; RN.restart = 1; RN.play = 1; }
}
/* a bar's top, in the audio (scenes.c ev_scene): 1, a scene came in */
static int rd_scene(Rinse *r)
{
    const uint32_t n = rd_next;
    if (n && sc_has(n - 1u) && r->bars >= rd_len()) {
        sc_apply(sc_slot(n - 1u)); sc_now = (uint8_t)n; sc_came = 1; rd_next = 0; rd_new = 1; r->rd_slip = 1;
        return 1;
    }
    if (r->bars && !(r->bars & 7u) && rn_draw(r->seed, r->bars, 40) < 150u) { r->seed = r->seed * 1664525u + 1013904223u; rinse_plan(r); }   /* (a scene with its EDIT on LOCK moves on too) */
    return 0;
}
static void rd_frame(void)                              /* every frame */
{
    RN.rd_on = kn[K_RADIO]; RN.rd_static = kn[K_RDSTAT]; RN.rd_drift = kn[K_RDDRF];
    if (!rd_on() || !RN.play) { RN.rd_rew = 0; return; }
    if (rd_count() < 2u) { rd_off(); say("OFF AIR"); return; }        /* (one was emptied) */
    if (!rd_next || !sc_has(rd_next - 1u) || rd_next == sc_now) rd_pick();
    if (rd_new) { rd_new = 0; rd_rew = rd_draw(6u) != 0u; }           /* one scene in six is pulled up once, in its third bar */
    if (!rd_rew && RN.bars == 3u && RN.step % 8u == 4u && !RN.rw) { rd_rew = 1; RN.rd_rew = 1; rd_until = fm1_ms + 1100u; say("REWIND"); }
    if (RN.rd_rew && (int32_t)(fm1_ms - rd_until) >= 0) RN.rd_rew = 0;
}
