/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis */
/* CHORDS (SEQ again): the harmony as a progression, a ready-made one or your own (dsp/rinse.c has how it plays). OWN: up to
 * eight, by the white keys: a key sets SLOT's chord, a degree of KEY's scale, and goes to the next; SAVE + REC takes one out,
 * SAVE + OCT- undoes. A scene keeps it (scenes.c, byte 409) */
static uint8_t pg_was[PG_MAX], pg_und;                  /* before the last edit */
static uint32_t pg_len(void) { uint32_t n = 0; while (n < PG_MAX && RN.pg_own[n]) n++; return n; }
static void pg_keep(void) { memcpy(pg_was, (const void *)RN.pg_own, PG_MAX); pg_und = 1; }
static void pg_rest(void) { const uint32_t n = pg_len(), top = n < PG_MAX ? n : PG_MAX - 1u; if (pg_slot > top) pg_slot = (uint8_t)top; }   /* SLOT: on a chord, or the first empty place */
static void pg_undo(void)
{
    uint32_t i;
    if (!pg_und) { say("NONE"); return; }
    for (i = 0; i < PG_MAX; i++) { const uint8_t v = RN.pg_own[i]; RN.pg_own[i] = pg_was[i]; pg_was[i] = v; }
    say(pg_und == 1u ? "UNDO" : "REDO"); pg_und ^= 3u; pg_rest();
}
static void pg_turn(int32_t t) { const int32_t v = (int32_t)pg_slot + t; pg_slot = (uint8_t)(v < 0 ? 0 : v > 7 ? 7 : v); pg_rest(); }
static void pg_key(uint32_t i)                          /* a white key: its chord here, then the next place; PROG goes to OWN */
{
    pg_rest(); pg_keep();
    RN.pg_own[pg_slot] = (uint8_t)(i % 7u + 1u);
    kn[K_PROG] = PG_OWN;
    if (pg_slot + 1u < PG_MAX) pg_slot++;
}
static void pg_out(void)                                /* SAVE + REC: SLOT's chord out */
{
    uint32_t i, f;
    if (pg_slot >= pg_len()) return;
    pg_keep();
    f = irq_save();
    for (i = pg_slot; i + 1u < PG_MAX; i++) RN.pg_own[i] = RN.pg_own[i + 1u];
    RN.pg_own[PG_MAX - 1u] = 0;
    irq_restore(f);
    pg_rest(); say("CHORD OUT");
}
