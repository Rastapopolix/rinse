/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis (after Soft Wax's BSTEP) */
/* BSTEP: the bass a step at a time, as Soft Wax's. STEP: the place, a 16th a click (OCT- held: a 32nd); NOTE: the note
 * there, fully left none; LEN: 1 .. 16 16ths; FEEL: PLAIN, ACCENT, SLIDE, BOTH. A white key puts its note at STEP; the
 * same key again sounds it again (it took it off till Theo 2026-12-29: two presses in a row lost the note). NOTE fully
 * left takes a note off, and SAVE + OCT- one just placed. Placing a note turns LINE to STEPS. Playing, the ring turns with the bass, and stops at
 * STEP for 2 s when a knob or a key edits. REC on any BASS page: the keys recorded as played, to the nearest 16th.
 * Notes are kept as intervals from the bass's root, so the line follows KEY and MOVE. */
static uint32_t bt_pos, bt_edit_ms;                     /* STEP's place; the last edit */
static uint8_t bt_l = 2, bt_f;                          /* LEN and FEEL for a new note */
static uint8_t bt_arm, bt_undo_n;                       /* REC; there is something to undo */
static uint8_t bt_was[3][BT_MAX];                       /* before CLEAR, REC, a key's note or NOTE's turn */
static int8_t bk_oct;                                   /* the white keys on BASS: OCT- and OCT+, an octave each way */
static uint8_t rk_v, rk_at; static uint32_t rk_t;       /* the key being recorded: its note, place + 1, and when (16ths Q8) */
static uint32_t bt_n(void) { return (uint32_t)RN.phrase * BT_BAR; }
static uint32_t bt_count(void) { uint32_t i, n = 0; for (i = 0; i < BT_MAX; i++) n += RN.bt_note[i] != 0; return n; }
static int bt_still(void) { return !RN.play || (!bt_arm && bt_edit_ms && fm1_ms - bt_edit_ms < 2000u); }
static void bt_keep(void) { memcpy(bt_was[0], (const void *)RN.bt_note, BT_MAX); memcpy(bt_was[1], (const void *)RN.bt_len, BT_MAX); memcpy(bt_was[2], (const void *)RN.bt_feel, BT_MAX); bt_undo_n = 1; }
static void bt_undo(void)                               /* the steps as they were; again, back */
{
    uint8_t *const now[3] = {(uint8_t *)RN.bt_note, (uint8_t *)RN.bt_len, (uint8_t *)RN.bt_feel};
    uint32_t i, k;
    if (!bt_undo_n) { say("NONE"); return; }
    for (k = 0; k < 3u; k++) for (i = 0; i < BT_MAX; i++) { const uint8_t v = now[k][i]; now[k][i] = bt_was[k][i]; bt_was[k][i] = v; }
    say(bt_undo_n == 1u ? "UNDO" : "REDO"); bt_undo_n ^= 3u;
}
static void bt_steps_on(void) { if (kn[K_LINE] != LINE_STEPS) kn[K_LINE] = LINE_STEPS; }
static void bt_hear(uint32_t at)                        /* stopped: the place's note, briefly (the needle drop) */
{
    if (RN.play || !RN.bt_note[at]) return;
    RN.aud_len = RN.bt_len[at] > 4u ? 4u : RN.bt_len[at]; RN.aud_feel = RN.bt_feel[at]; RN.audition = RN.bt_note[at];
}
static uint32_t bt_drop;                                /* stopped, STEP turned: when, till the place is heard */
static void bt_rest(void)                               /* a frame: STEP at rest 0.12 s, the place's note is heard, as Soft Wax's needle drop */
{
    if (rn_page != PG_BSTEP || RN.play) bt_drop = 0;
    if (bt_drop && fm1_ms - bt_drop >= 120u) { bt_drop = 0; bt_hear(bt_pos); }
}
static void bt_put(uint32_t at, uint32_t v)
{
    if (v && !RN.bt_note[at]) { RN.bt_len[at] = bt_l; RN.bt_feel[at] = bt_f; }
    RN.bt_note[at] = (uint8_t)v;
    if (v) { bt_steps_on(); bt_hear(at); }
}
static void bt_turn(uint32_t i, int32_t t, uint32_t fine)   /* BSTEP's knob i */
{
    const uint32_t at = bt_pos, v = RN.bt_note[at];
    static uint32_t of;                                 /* (the place NOTE's turn is at, + 1: one turn, one UNDO) */
    int32_t n;
    if (i == 1u && (of != at + 1u || fm1_ms - bt_edit_ms > 1500u)) { bt_keep(); of = at + 1u; }
    if (i != 1u) of = 0;
    bt_edit_ms = fm1_ms ? fm1_ms : 1u;
    if (i == 0u) {
        n = (int32_t)bt_n();
        if (fine) t += (int32_t)at; else t = (t > 0 ? (int32_t)(at & ~1u) + 2 * t : (int32_t)((at + 1u) & ~1u) + 2 * t);
        t %= n; if (t < 0) t += n;
        bt_pos = (uint32_t)t;
        if (RN.bt_note[bt_pos]) { bt_l = RN.bt_len[bt_pos]; bt_f = RN.bt_feel[bt_pos]; }
        bt_drop = bt_edit_ms;
    } else if (i == 1u) {
        n = v ? (int32_t)v + t : t > 0 ? BT_ROOT + t - 1 : 0;   /* (from none: the root first) */
        bt_put(at, (uint32_t)(n < 0 ? 0 : n > BT_TOP ? BT_TOP : n));
    } else if (i == 2u) {
        n = (int32_t)(v ? RN.bt_len[at] : bt_l) + t; n = n < 1 ? 1 : n > 16 ? 16 : n;
        bt_l = (uint8_t)n; if (v) RN.bt_len[at] = bt_l;
    } else {
        n = (int32_t)(v ? RN.bt_feel[at] : bt_f) + t; n = n < 0 ? 0 : n > 3 ? 3 : n;
        bt_f = (uint8_t)n; if (v) { RN.bt_feel[at] = bt_f; bt_hear(at); }
    }
}
static void bt_text(uint32_t i, char *b)
{
    static const char *const F[4] = {"PLAIN", "ACNT", "SLIDE", "BOTH"};
    const uint32_t at = bt_pos, v = RN.bt_note[at];
    if (i == 0u) { num(b, (int32_t)(at / BT_BAR) + 1); str_cpy(b + str_len(b), ":", 2); num(b + str_len(b), (int32_t)(at % BT_BAR) / 2 + 1); if (at & 1u) str_cpy(b + str_len(b), "+", 2); }
    else if (i == 1u) { int m; if (!v) { str_cpy(b, "NONE", 5); return; } m = rinse_step_note(&RN, v); if (m < 0) m = 0; str_cpy(b, KEY_NAME[m % 12], 4); num(b + str_len(b), m / 12 - 1); }
    else if (i == 2u) { num(b, v ? RN.bt_len[at] : bt_l); str_cpy(b + str_len(b), "/16", 4); }
    else str_cpy(b, F[(v ? RN.bt_feel[at] : bt_f) & 3u], 8);
}
static int bt_key_note(uint32_t key)                    /* a white key's interval, kept (v): the first the root, then up the key's scale */
{
    int v = BT_ROOT + rinse_note(&RN, rinse_bass_root(&RN) + (int)key, 1) - rinse_note(&RN, rinse_bass_root(&RN), 1) + 12 * bk_oct;
    return v < 1 ? 1 : v > BT_TOP ? BT_TOP : v;
}
static uint32_t bt_now(uint32_t *place)                 /* where the bass is, 16ths Q8 on since the phrase began; the nearest 16th's place */
{
    uint32_t q, f = irq_save(), p = rinse_place(&RN, &q), t;
    irq_restore(f);
    t = p * 128u + q / 2u;
    *place = ((t + 128u) / 256u * 2u) % bt_n();
    return t;
}
static void bt_key(uint32_t key)                        /* a white key on BSTEP, or on any BASS page with REC on */
{
    const uint32_t v = (uint32_t)bt_key_note(key);
    uint32_t at;
    if (bt_arm && RN.play) {
        rk_t = bt_now(&at); rk_v = (uint8_t)v; rk_at = (uint8_t)(at + 1u);
        RN.bt_len[at] = 1; RN.bt_feel[at] = at % BT_BAR ? 0u : BF_ACCENT;
        if (at * 128u > rk_t || (!at && rk_t > 256u)) RN.bt_skip = (uint8_t)(at + 1u);   /* (rounded on: heard as played, not again) */
        RN.bt_note[at] = (uint8_t)v;
        return;
    }
    bt_edit_ms = fm1_ms ? fm1_ms : 1u;
    bt_drop = 0;
    if (RN.bt_note[bt_pos] != v) bt_keep();
    bt_put(bt_pos, v);
}
static void bt_key_up(void)                             /* the recorded key let go: its length */
{
    uint32_t at, n;
    if (!rk_at) return;
    n = (bt_now(&at) + bt_n() * 128u - rk_t) % (bt_n() * 128u);
    n = (n + 128u) / 256u;
    RN.bt_len[rk_at - 1u] = (uint8_t)(n < 1u ? 1u : n > 16u ? 16u : n);
    rk_at = 0;
}
static void bt_line_turn(int32_t t)                     /* LINE: on past STEPS it asks CLEAR?, and again within 1.5 s clears them */
{
    static uint32_t ask;
    int32_t v = (int32_t)kn[K_LINE] + t;
    if (v >= LINE_N) {
        if (kn[K_LINE] != LINE_STEPS || !bt_count()) v = LINE_STEPS;
        else if (ask && fm1_ms - ask < 1500u) { bt_keep(); memset((void *)RN.bt_note, 0, BT_MAX); ask = 0; say("CLEARED"); return; }
        else { ask = fm1_ms ? fm1_ms : 1u; say("CLEAR?"); return; }
    }
    if (v < 0) v = 0;
    if (v == LINE_STEPS && kn[K_LINE] != LINE_STEPS && !bt_count()) { uint32_t f = irq_save(); rinse_from_line(&RN); irq_restore(f); kn[K_PHRS] = 0; say("COPIED"); }   /* (nothing placed: the made line's bar, to start from) */
    kn[K_LINE] = (uint8_t)v;
}
static void bt_phrase(uint32_t was, uint32_t now)       /* PHRS turned up: the bars there copied on into empty ones */
{
    uint32_t b, i;
    for (b = was; b < now; b++) {
        for (i = 0; i < BT_BAR && !RN.bt_note[b * BT_BAR + i]; i++) {}
        if (i < BT_BAR) continue;
        for (i = 0; i < BT_BAR; i++) { const uint32_t to = b * BT_BAR + i, from = (b % was) * BT_BAR + i; RN.bt_len[to] = RN.bt_len[from]; RN.bt_feel[to] = RN.bt_feel[from]; RN.bt_note[to] = RN.bt_note[from]; }
    }
    if (bt_pos >= now * BT_BAR) bt_pos = 0;
}
