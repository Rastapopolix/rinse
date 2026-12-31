/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis */
/* SCENES (EDIT): eight whole sounds, each a part of a tune: every knob of the sound, the chop itself (its seed), your
 * bass steps, the two mutes. SAVE + one of the first eight white keys keeps what plays there; the key alone brings it in,
 * at the next 1, 2, 4 or 8 bars (WHEN), counted since the last one came in; stopped, at once. PRESETS, on any page: the
 * next scene kept. TEMPO, KEY and BITS are the tune's: a scene leaves them alone.
 *
 * Kept in one flash sector, SC_AT (0xF9000: Reel, Insular, Carpincho, Achuma, Ferric and Tessera MIDI use it too, so
 * whoever saved last has it). Another's is never written over without a second press. The image, SC_LEN bytes (the
 * sector's last 256 stay erased: the update loader reads them as an update record):
 *     0  "RNS1"   4 a count of saves   8 the CRC-32 of all SC_LEN, this field as 0   12 1   13 the scene kept last (+ 1)
 *    16  BPM, KEY, BITS   20 the FM-1's own (SC_DEV: WHEN, MIDI, CROW, the look), each the value + 1 (0: none kept)
 *    52  each break's fingerprint (u16)   58 what its slices start with (2 bits each, A's 16 first)   70 SONG (OFF, LOOP, ONCE), + 1
 *    71  the song, SG_ROWS rows: the scene (0: the end; + 1) | how long << 4 (SG_BARS)   87 1, then FADERS' 16 links (faders.c)   120 free (0)
 *   128  the scenes, SC_ONE bytes each:
 *          0 1: kept   1 how many knobs   2 the mutes (1 break, 2 bass, 4 A, 8 B, 16 C, 32 the DRUMS)   4 the seed   8 the knobs, in K_'s order (room for
 *          96)   104 the steps, u16 each: note 7 bits, length - 1 4, feel 2   360 1, then the MACROS' 16 slots (perform.c)
 *          409 1, then your own chords (chords.c), 8: 0 the end, else a degree + 1 in the low 4 bits, the high 4 free (0)   418 free (0)
 * SONG (EDIT again) plays them in an order, by itself.
 * FIXED from the first build that writes it: the sound's knobs keep their order (new ones only before K_SOUNDS), a list's
 * values keep their numbers. A scene from a build with fewer knobs gets the rest as at power-on.
 * One copy: a power cut in the 0.05 - 0.3 s of a save can lose them (the install page backs them up: backup.c). Written only while stopped (the erase stops the
 * sound); kept while playing, a scene is safe in RAM and goes to the flash at the next stop. */
#define SC_AT 0xF9000u
#define SC_LEN 3840u
#define SC_N 8u
#define SC_ONE 448u
#define SC_0 128u
#define SC_MAGIC 0x31534E52u                            /* "RNS1" */
#define SC_KN 8u
#define SC_ST 104u
#define SC_MC 360u                                      /* a scene's MACROS */
#define SC_PG 409u                                      /* its own chords */
#define FD_AT 87u                                       /* FADERS' links */
_Static_assert(SC_0 + SC_N * SC_ONE <= SC_LEN, "the scenes fit");
_Static_assert(SC_KN + K_SOUNDS <= SC_ST && SC_ST + 2u * BT_MAX <= SC_ONE, "a scene's knobs and steps fit");
_Static_assert(SC_ST + 2u * BT_MAX <= SC_MC && SC_MC + 1u + 3u * MC_N * MC_SLOTS <= SC_ONE && FD_AT + 33u <= SC_0, "the macros and the links fit");
_Static_assert(SC_MC + 1u + 3u * MC_N * MC_SLOTS <= SC_PG && SC_PG + 1u + PG_MAX <= SC_ONE, "the chords fit");
static void fd_boot(void);
static int st_read(uint32_t off, void *dst, uint32_t n);    /* storage_hw.c */
static uint8_t flash_ok;
static int sc_erase(uint32_t off);                      /* app.c, after the flash driver */
static int sc_prog(uint32_t off, const void *src, uint32_t n);
static uint8_t sc_im[SC_LEN], sc_was[SC_ONE];           /* the scenes (always whole); the one last written over, for UNDO */
static volatile uint8_t sc_q, sc_now, sc_came, sc_pc;   /* asked for, playing (both + 1); one just came in; asked for by MIDI (+ 1) */
static uint8_t sc_was_at, sc_dirty, sc_there, sc_ask, sc_told;  /* UNDO's scene + 1; to be written (1 the scenes, 2 the FM-1's own); the sector: SC_* below; a question open (scene + 1); what to say once written */
static uint32_t sc_ms, sc_ask_ms, sc_stop_ms;
static char sc_say[12];
enum { SC_EMPTY, SC_OURS, SC_OTHERS };                  /* what the sector holds */
static const char *sc_whose = "ANOTHER";
static const uint8_t SC_DEV[] = {K_WHEN, K_MO_CLOCK, K_MP_SLICE, K_MO_SCH, K_MO_MAP, K_MP_BASS, K_MP_BCH, K_MP_PAD, K_MP_PCH,
    K_CW_OUT1, K_CW_OUT2, K_CW_OUT3, K_CW_OUT4, K_CW_IN1, K_CW_IN2, K_CW_JF, K_CW_WS, K_CW_JFOCT, K_CW_WSOCT, K_MP_KIT, K_LN_MODE, K_LN_NOTE, K_LN_KCH, K_LN_SCH, K_LN_HCH};   /* FIXED: append only */
enum { SC_DEVS = sizeof SC_DEV, SC_DEV_LEN = 32 };      /* (SCREEN OFF, then the look: the last four bytes) */
_Static_assert(SC_DEVS + 4u <= SC_DEV_LEN, "the FM-1's own fit");
static uint8_t *sc_slot(uint32_t i) { return sc_im + SC_0 + i * SC_ONE; }
static int sc_has(uint32_t i) { return i < SC_N && sc_slot(i)[0] == 1u; }
static uint32_t sc_r32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static void sc_w32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }
static uint32_t sc_crc(const uint8_t *p, uint32_t n)    /* zlib's CRC-32; bytes 8 .. 11 as 0 */
{
    uint32_t c = 0xFFFFFFFFu, i, j;
    for (i = 0; i < n; i++) { c ^= i >= 8u && i < 12u ? 0u : p[i]; for (j = 0; j < 8u; j++) c = c & 1u ? (c >> 1) ^ 0xEDB88320u : c >> 1; }
    return ~c;
}
static int sc_tunes(uint32_t k) { return k == K_BPM || k == K_KEY || k == K_BITS; }   /* the tune's, not a scene's */

/* ---- a scene from the sound, and back ---- */
static void sc_pack(uint8_t *s)
{
    uint32_t i;
    memset(s, 0, SC_ONE);
    s[0] = 1; s[1] = K_SOUNDS; s[2] = (uint8_t)((RN.mute_brk ? 1u : 0u) | (RN.mute_bass ? 2u : 0u) | (RN.mute3 & 15u) << 2);
    mc_pack(s + SC_MC);
    s[SC_PG] = 1; for (i = 0; i < PG_MAX; i++) s[SC_PG + 1u + i] = RN.pg_own[i];
    sc_w32(s + 4, RN.seed);
    for (i = 0; i < K_SOUNDS; i++) s[SC_KN + i] = kn[i];
    for (i = 0; i < BT_MAX; i++) {
        const uint32_t v = RN.bt_note[i] ? (uint32_t)RN.bt_note[i] | ((RN.bt_len[i] - 1u) & 15u) << 7 | (RN.bt_feel[i] & 3u) << 11 : 0u;
        s[SC_ST + 2u * i] = (uint8_t)v; s[SC_ST + 2u * i + 1u] = (uint8_t)(v >> 8);
    }
}
static void sc_apply(const uint8_t *s)                  /* every value checked. From the audio's interrupt on the bar, or with it held off */
{
    uint32_t i;
    for (i = 0; i < K_SOUNDS; i++) {
        const uint32_t v = i < s[1] ? s[SC_KN + i] : KN[i].def;
        if (!sc_tunes(i)) kn[i] = (uint8_t)(v > KN[i].max ? KN[i].max : v);
        ctl_knob[i] = 0;
    }
    for (i = 0; i < BT_MAX; i++) {
        const uint32_t v = (uint32_t)s[SC_ST + 2u * i] | (uint32_t)s[SC_ST + 2u * i + 1u] << 8, n = v & 127u;
        RN.bt_note[i] = (uint8_t)(n > BT_TOP ? 0u : n); RN.bt_len[i] = (uint8_t)((v >> 7 & 15u) + 1u); RN.bt_feel[i] = (uint8_t)(v >> 11 & 3u);
    }
    RN.mute_brk = s[2] & 1u; RN.mute_bass = s[2] >> 1 & 1u; RN.mute3 = s[2] >> 2 & 15u;
    mc_load(s + SC_MC); mc_seen();
    { uint32_t go = s[SC_PG] == 1u; for (i = 0; i < PG_MAX; i++) { const uint32_t v = s[SC_PG + 1u + i] & 15u; if (!v || v > 7u) go = 0; RN.pg_own[i] = (uint8_t)(go ? v : 0u); } }   /* (to its end, or the first that is no degree) */
    RN.seed = sc_r32(s + 4); RN.bt_at = -1; RN.bt_skip = 0;
    RN.bars = 0;                                        /* (EDIT, MOVE, PHRS and WHEN count from here) */
    kn_apply();
    rinse_plan(&RN);
}
/* ---- SONG: the scenes in an order, each for its bars. It moves on at the bar in the audio; a scene brought in by hand
 * takes the song with it, to its next row with that scene, or holds it till a scene of the song comes back ---- */
enum { SG_ROWS = 16, SG_AT = 71, SG_HELD = 0xFF };
static const uint8_t SG_BARS[7] = {1, 2, 4, 8, 16, 32, 64};
static uint8_t *const sg_row = sc_im + SG_AT;
static volatile uint8_t sg_now, sg_ask, sg_from;        /* the row playing (SG_HELD: none); one asked for (+ 1); PLAY's first */
static uint32_t sg_off;                                 /* and the bar in it (a Song Position) */
static uint8_t sg_was[SG_ROWS], sg_und;                 /* before the last edit, for UNDO */
static uint32_t sg_at;                                  /* ROW */
static uint32_t sg_len(void) { uint32_t n = 0; while (n < SG_ROWS && sg_row[n] & 15u) n++; return n; }
static uint32_t sg_bars(uint32_t i) { const uint32_t b = sg_row[i] >> 4; return SG_BARS[b < 7u ? b : 6u]; }
static int sg_plays(uint32_t i) { return (sg_row[i] & 15u) && sc_has((sg_row[i] & 15u) - 1u); }
static uint32_t sg_find(uint32_t i, int32_t by, int round)   /* the first row from i on that has a scene to play; SG_HELD: none (left) */
{
    const uint32_t n = sg_len();
    uint32_t k;
    for (k = 0; k < n; k++, i = (uint32_t)((int32_t)i + by)) {
        if (i >= n) { if (!round) return SG_HELD; i = by > 0 ? 0u : n - 1u; }
        if (sg_plays(i)) return i;
    }
    return SG_HELD;
}
static int sg_half(uint32_t i) { const uint8_t *s = sc_slot((sg_row[i] & 15u) - 1u); return K_HALF < s[1] && s[SC_KN + K_HALF]; }
static int sg_on(void) { return !kn[K_RADIO] && kn[K_SONG] != 0 && sg_find(0, 1, 0) != SG_HELD; }
static int sg_going(void) { return RN.play && sg_on(); }
static void sg_in(uint32_t i) { const uint32_t s = sg_row[i] & 15u; sc_apply(sc_slot(s - 1u)); sc_now = (uint8_t)s; sc_came = 1; sg_now = (uint8_t)i; sg_ask = 0; }
#include "radio.c"
static int ev_scene(Rinse *r)                           /* a bar's top, in the audio (rinse.c rn_step_on): 1, a scene came in: from its first step */
{
    const uint32_t due = !(r->bars & ((1u << kn[K_WHEN]) - 1u)), q = sc_q;
    uint32_t i, from = sg_from;
    if (r->rw_again) { r->rw_again = 0; if (sg_now == SG_HELD && !q && sg_on()) return 0; from = sg_now == SG_HELD ? from : sg_now; }   /* (a REWIND, rewind.c: the row it was in, or the scene held, again) */
    if (q && due) {                                     /* by hand */
        sc_q = 0;
        if (sc_has(q - 1u)) {
            sc_apply(sc_slot(q - 1u)); sc_now = (uint8_t)q; sc_came = 1; sg_ask = 0;
            if (kn[K_SONG]) {
                const uint32_t n = sg_len(), at = sg_now < n ? sg_now : 0u;
                for (i = 0; i < n && (sg_row[(at + i) % n] & 15u) != q; i++) {}
                sg_now = i < n ? (uint8_t)((at + i) % n) : SG_HELD;
            }
            return 1;
        }
    }
    if (!sg_on()) { sg_now = SG_HELD; sg_ask = 0; return rd_on() ? rd_scene(r) : 0; }
    if (!r->bars && !q) { sg_in(sg_find(from < sg_len() ? from : 0u, 1, 1)); r->bars = sg_off; sg_off = 0; return 1; }   /* PLAY, a MIDI Start or Continue */
    if (sg_ask && due) { i = sg_ask - 1u; sg_ask = 0; if (i < SG_ROWS && sg_plays(i)) { sg_in(i); return 1; } }
    if (sg_now == SG_HELD || q || sg_ask) return 0;     /* (held; or something asked for by hand is on its way) */
    if (sg_now < sg_len() && r->bars < sg_bars(sg_now)) return 0;
    i = sg_find(sg_now + 1u, 1, kn[K_SONG] == 1u);
    if (i == SG_HELD) return 2;
    sg_in(i);
    return 1;
}

/* a MIDI Continue from a Song Position, in 16ths: the bar, and the clocks into it; with a SONG, its row too. A scene at HALF
 * has bars of 32. 0: past the end of a song that plays once */
static int sg_seek(uint32_t p16)
{
    uint32_t bar = kn[K_HALF] ? 32u : 16u, i, all = 0, n = sg_len();
    sg_from = 0; sg_off = 0; RN.go_bars = 0;
    if (sg_on()) {
#define SG_16(i) (sg_bars(i) * (sg_half(i) ? 32u : 16u))
        for (i = 0; i < n; i++) if (sg_plays(i)) all += SG_16(i);
        if (p16 >= all) { if (kn[K_SONG] != 1u) return 0; p16 %= all; }
        for (i = 0; i < n; i++) if (sg_plays(i)) { if (p16 < SG_16(i)) break; p16 -= SG_16(i); }
        bar = sg_half(i) ? 32u : 16u; sg_from = (uint8_t)i; sg_off = p16 / bar;
    } else RN.go_bars = p16 / bar;
    RN.go_pulses = p16 % bar * 6u;
    return 1;
}

/* what is ahead, for the TURNS and BUILDS (turn.c), at a bar's top once it has begun: the bars to the next scene, this one
 * too (0: none known), and if that one is fuller, its break's level + 1. Fuller: more break, bass and drums than play now */
static uint32_t sc_full(uint32_t brk, uint32_t bass, uint32_t kit, uint32_t fill, uint32_t mutes, uint32_t half)
{
    return (mutes & 1u ? 0u : brk) + (mutes & 2u ? 0u : bass) + (kit && !(mutes & 32u) ? kit + fill / 4u : 0u) + (half ? 0u : 6u);
}
static uint32_t ev_ahead(Rinse *r, uint32_t *lift)
{
    const uint32_t w = 1u << kn[K_WHEN], gone = r->bars - 1u, ask = w - (gone & (w - 1u));
    uint32_t left, to;
    const uint8_t *s;
    *lift = 0;
    if (sc_q && sc_has(sc_q - 1u)) { left = ask; to = sc_q; }                         /* one asked for by hand */
    else if (rd_on()) { left = rd_len() > gone ? rd_len() - gone : 1u; to = rd_next; if (!to || !sc_has(to - 1u)) return 0; }
    else if (!sg_on()) return 0;
    else if (sg_ask && sg_plays(sg_ask - 1u)) { left = ask; to = sg_row[sg_ask - 1u] & 15u; }
    else if (sg_now == SG_HELD) return 0;
    else {
        const uint32_t len = sg_now < sg_len() ? sg_bars(sg_now) : 1u, i = sg_find(sg_now + 1u, 1, kn[K_SONG] == 1u);
        left = len > gone ? len - gone : 1u;
        if (i == SG_HELD) return left;                  /* (the end) */
        to = sg_row[i] & 15u;
    }
    s = sc_slot(to - 1u);
#define SC_OF(k) ((uint32_t)((k) < s[1] ? s[SC_KN + (k)] : KN[k].def))
    if (sc_full(SC_OF(K_BREAK), SC_OF(K_BASS), SC_OF(K_KIT), SC_OF(K_KX), s[2], SC_OF(K_HALF)) >=
        sc_full(kn[K_BREAK], kn[K_BASS], kn[K_KIT], kn[K_KX], (r->mute_brk ? 1u : 0u) | (r->mute_bass ? 2u : 0u) | (r->mute3 & 8u) << 2, kn[K_HALF]) + 6u) {
        const uint32_t l = s[2] & 1u ? 0u : SC_OF(K_BREAK);
        *lift = (l > 20u ? 20u : l) + 1u;
    }
#undef SC_OF
    return left;
}

/* ---- the sector ---- */
static void sc_dev(uint8_t *b)                          /* the FM-1's own, as kept */
{
    uint32_t i;
    memset(b, 0, SC_DEV_LEN);
    for (i = 0; i < SC_DEVS; i++) {
        uint32_t v = kn[SC_DEV[i]];
        if ((SC_DEV[i] == K_CW_IN1 || SC_DEV[i] == K_CW_IN2) && v > K_SOUNDS) v = 0x80u + v - K_SOUNDS;   /* (a move: its own number, however many knobs come before) */
        b[i] = (uint8_t)(v + 1u);
    }
    b[SC_DEV_LEN - 4u] = (uint8_t)(rn_dark + 1u);       /* (SCREEN OFF: 0 in an image from before it; older builds pass it over) */
    b[SC_DEV_LEN - 3u] = (uint8_t)(rn_day + 1u); b[SC_DEV_LEN - 2u] = (uint8_t)(rn_look + 1u); b[SC_DEV_LEN - 1u] = (uint8_t)(rn_lights + 1u);
}
static uint32_t sc_print(uint32_t n)                    /* a break's fingerprint: its slices' loudness (the kinds kept belong to that break alone) */
{
    const uint8_t *p = rinse_break(n)->ring;
    uint32_t h = 2166136261u, i;
    for (i = 0; i < BRK_SLICES * BRK_BARS_A_SLICE; i++) h = (h ^ p[i]) * 16777619u;
    return (h ^ h >> 16) & 0xFFFFu;
}
static void sc_seal(void)                               /* the header, for a write */
{
    uint32_t i;
    memset(sc_im + 12, 0, 58);
    sc_w32(sc_im, SC_MAGIC); sc_w32(sc_im + 4, sc_r32(sc_im + 4) + 1u);
    sc_im[12] = 1; sc_im[13] = sc_told;
    sc_im[16] = (uint8_t)(kn[K_BPM] + 1u); sc_im[17] = (uint8_t)(kn[K_KEY] + 1u); sc_im[18] = (uint8_t)(kn[K_BITS] + 1u);
    sc_dev(sc_im + 20); sc_im[70] = (uint8_t)(kn[K_SONG] + 1u);
    for (i = 0; i < BREAKS; i++) { const uint32_t h = sc_print(i); sc_im[52u + 2u * i] = (uint8_t)h; sc_im[53u + 2u * i] = (uint8_t)(h >> 8); }
    for (i = 0; i < BRK_ALL; i++) sc_im[58u + i / 4u] |= (uint8_t)((RN.cls[i] & 3u) << 2u * (i & 3u));
    sc_w32(sc_im + 8, sc_crc(sc_im, SC_LEN));
}
static int sc_put(void)                                 /* written and read back; 1: right */
{
    uint8_t b[128];
    uint32_t tries, i, j;
    for (tries = 0; tries < 2u; tries++) {
        fm1_wdt_feed();
        if (sc_erase(SC_AT) || sc_prog(SC_AT, sc_im, SC_LEN)) continue;
        for (i = 0; i < SC_LEN; i += sizeof b) {
            if (st_read(SC_AT + i, b, sizeof b)) break;
            for (j = 0; j < sizeof b && b[j] == sc_im[i + j]; j++) {}
            if (j < sizeof b) break;
        }
        if (i >= SC_LEN) return 1;
    }
    return 0;
}
static uint8_t sc_dev_was[SC_DEV_LEN];                  /* the FM-1's own as written, and as they were a moment ago */
static void sc_boot(void)                               /* after the settings' power-on values: what was kept */
{
    uint32_t i, m;
    sc_there = SC_EMPTY; sc_now = sc_q = sc_dirty = sc_ask = sc_was_at = sc_told = 0; sg_now = SG_HELD; sg_ask = sg_from = sg_und = 0; sg_at = 0;
    { static const uint8_t NONE[1 + 3 * MC_N * MC_SLOTS]; mc_load(NONE); }   /* (power-on's) */
    if (!flash_ok || st_read(SC_AT, sc_im, SC_LEN)) { memset(sc_im, 0, SC_LEN); fd_boot(); sc_dev(sc_dev_was); return; }
    m = sc_r32(sc_im);
    if (m == SC_MAGIC && sc_r32(sc_im + 8) == sc_crc(sc_im, SC_LEN)) {
        sc_there = SC_OURS;
        if (sc_im[16] && sc_im[16] - 1u <= KN[K_BPM].max) kn[K_BPM] = (uint8_t)(sc_im[16] - 1u);
        if (sc_im[17] && sc_im[17] - 1u <= KN[K_KEY].max) kn[K_KEY] = (uint8_t)(sc_im[17] - 1u);
        if (sc_im[18] && sc_im[18] - 1u <= KN[K_BITS].max) kn[K_BITS] = (uint8_t)(sc_im[18] - 1u);
        if (sc_im[70] && sc_im[70] - 1u <= KN[K_SONG].max) kn[K_SONG] = (uint8_t)(sc_im[70] - 1u);
        for (i = 0; i < SG_ROWS; i++) if ((sg_row[i] & 15u) > SC_N || sg_row[i] >> 4 > 6u) sg_row[i] = 0;   /* (every value checked) */
        for (i = 0; i < SC_DEVS; i++) {
            const uint32_t k = SC_DEV[i];
            uint32_t v = sc_im[20u + i];
            if (!v--) continue;
            if ((k == K_CW_IN1 || k == K_CW_IN2) && v >= 0x80u) v = v - 0x80u + K_SOUNDS;
            if (v <= KN[k].max) kn[k] = (uint8_t)v;
        }
        { const uint8_t *l = sc_im + 20u + SC_DEV_LEN - 3u; if (l[0]) rn_day = l[0] > 1u; if (l[1] && l[1] - 1u < (uint32_t)LOOKS) rn_look = (uint8_t)(l[1] - 1u); if (l[2] && l[2] - 1u < (uint32_t)LIGHTS_N) rn_lights = (uint8_t)(l[2] - 1u); look_set(); }
        { const uint8_t v = sc_im[20u + SC_DEV_LEN - 4u]; if (v && v <= DARK_N) rn_dark = (uint8_t)(v - 1u); }
        for (i = 0; i < BRK_ALL; i++) {
            const uint32_t n = i / BRK_SLICES, c = sc_im[58u + i / 4u] >> 2u * (i & 3u) & 3u;
            if (((uint32_t)sc_im[52u + 2u * n] | (uint32_t)sc_im[53u + 2u * n] << 8) == sc_print(n) && c < 3u) RN.cls[i] = (uint8_t)c;
        }
        kn_apply();
        sc_told = sc_im[13];                            /* the scene kept last: it starts there */
        if (sc_told && sc_has(sc_told - 1u)) { sc_apply(sc_slot(sc_told - 1u)); sc_now = sc_told; } else { sc_told = 0; rinse_plan(&RN); }
    } else {
        for (i = 0; i < 64u && sc_im[i] == 0xFFu; i++) {}
        if (i < 64u && m != SC_MAGIC) {                 /* (its own damaged one reads as empty) */
            sc_there = SC_OTHERS;
            sc_whose = m == 0x31504C52u ? "REEL" : m == 0x314D4E49u ? "INSULAR" : m == 0x31524143u ? "CARPINCHO" : m == 0x31484341u ? "ACHUMA" : m == 0x31524546u ? "FERRIC" : m == 0x31525453u ? "STROFA" : m == 0x31414E55u ? "UNARI" : "ANOTHER";
        }
        memset(sc_im, 0, SC_LEN);
    }
    fd_boot();
    sc_dev(sc_dev_was);
}

/* ---- the panel's ---- */
static void sc_tell(const char *a, uint32_t i, const char *b) { str_cpy(sc_say, a, sizeof sc_say); if (i < SC_N) { const uint32_t n = str_len(sc_say); sc_say[n] = (char)('1' + i); sc_say[n + 1u] = 0; } str_cpy(sc_say + str_len(sc_say), b, sizeof sc_say - str_len(sc_say)); say(sc_say); }
static void sc_go(uint32_t i)                           /* a scene: on the bar, or stopped, now */
{
    uint32_t f;
    if (!sc_has(i)) { sc_tell("", i, " EMPTY"); return; }
    rd_off();                                           /* (by hand: yours again) */
    if (RN.play) { sc_q = (uint8_t)(i + 1u); sc_tell("NEXT: ", i, ""); return; }
    f = irq_save(); sc_apply(sc_slot(i)); sc_q = 0; sc_now = (uint8_t)(i + 1u); sc_came = 1; irq_restore(f);
    sc_tell("SCENE ", i, "");
}
static int sc_mine(uint32_t i)                          /* may the sector be written? Another firmware's: the same press again within 4 s says yes */
{
    if (sc_there != SC_OTHERS) return 1;
    if (sc_ask == i + 1u && fm1_ms - sc_ask_ms < 4000u) { sc_there = SC_EMPTY; sc_ask = 0; return 1; }
    sc_ask = (uint8_t)(i + 1u); sc_ask_ms = fm1_ms;
    return 0;
}
static int sc_asking(void) { return sc_ask && fm1_ms - sc_ask_ms < 4000u; }
static void sc_mark(uint32_t what) { sc_dirty |= (uint8_t)what; sc_ms = fm1_ms; }
static void sc_keep(uint32_t i)                         /* SAVE + a key: what plays, kept there */
{
    if (!sc_mine(i)) return;
    memcpy(sc_was, sc_slot(i), SC_ONE); sc_was_at = (uint8_t)(i + 1u);
    { uint32_t f = irq_save(); sc_pack(sc_slot(i)); sc_now = sc_told = (uint8_t)(i + 1u); irq_restore(f); }
    sc_mark(1);
    sc_tell("", i, !flash_ok ? " NO FLASH" : RN.play ? " ON STOP" : " KEPT");
}
static void sc_undo(void)                               /* SAVE + OCT- on SCENES: the scene kept over, or cleared, back; again, forward */
{
    uint32_t i, at = sc_was_at, f;
    uint8_t *s;
    if (!at) { say("NONE"); return; }
    s = sc_slot(at - 1u);
    f = irq_save();
    for (i = 0; i < SC_ONE; i++) { const uint8_t v = s[i]; s[i] = sc_was[i]; sc_was[i] = v; }
    irq_restore(f);
    sc_mark(1); sc_tell("", at - 1u, " BACK");
}
static void sc_clear_turn(int32_t t)                    /* CLR: right asks, right again within 2 s empties the scene playing */
{
    static uint32_t ask, at;
    const uint32_t n = sc_now;
    if (t < 0 || !n || !sc_has(n - 1u)) { ask = 0; if (t > 0) say("NONE"); return; }
    if (fm1_ms - at < 250u && ask) { at = fm1_ms; return; }   /* (one turn is one answer) */
    if (!ask || ask != n || fm1_ms - at > 2000u) { ask = n; at = fm1_ms; sc_tell("CLEAR ", n - 1u, "?"); return; }
    ask = 0;
    if (!sc_mine(n - 1u)) return;
    memcpy(sc_was, sc_slot(n - 1u), SC_ONE); sc_was_at = (uint8_t)n;
    { uint32_t f = irq_save(); memset(sc_slot(n - 1u), 0, SC_ONE); sc_now = 0; if (sc_q == n) sc_q = 0; irq_restore(f); }
    if (sc_told == n) sc_told = 0;
    sc_mark(1); sc_tell("", n - 1u, " CLEARED");
}
/* ---- the SONG page ---- */
static void sg_keep(void) { memcpy(sg_was, sg_row, SG_ROWS); sg_und = 1; }
static void sg_mark(void) { if (sc_there != SC_OTHERS) { sc_dirty |= 4u; } sc_ms = fm1_ms; }
static void sg_undo(void)                               /* SAVE + OCT- on SONG: before the last edit; again, forward */
{
    uint32_t i;
    if (!sg_und) { say("NONE"); return; }
    for (i = 0; i < SG_ROWS; i++) { const uint8_t v = sg_row[i]; sg_row[i] = sg_was[i]; sg_was[i] = v; }
    if (sg_at > sg_len()) sg_at = sg_len();
    if (sg_at >= SG_ROWS) sg_at = SG_ROWS - 1u;
    say(sg_und == 1u ? "UNDO" : "REDO"); sg_und ^= 3u; sg_mark();
}
static void sg_put(uint32_t scene)                      /* ROW's scene (+ 1; 0: the song ends here). A new row is as long as the one before */
{
    const uint32_t v = sg_row[sg_at];
    sg_row[sg_at] = (uint8_t)(!scene ? 0u : scene | (v & 15u ? v & 0xF0u : sg_at ? sg_row[sg_at - 1u] & 0xF0u : 4u << 4));
    if (!scene) { uint32_t i; for (i = sg_at + 1u; i < SG_ROWS; i++) sg_row[i] = 0; }
}
static void sg_turn(uint32_t k, int32_t t)
{
    static uint32_t of, ms;                             /* (one turn of a knob at a row: one UNDO) */
    const uint32_t n = sg_len(), top = n < SG_ROWS ? n : SG_ROWS - 1u, v = sg_row[sg_at];
    int32_t x;
    if (k == K_SGROW) { x = (int32_t)sg_at + t; sg_at = x < 0 ? 0u : (uint32_t)x > top ? top : (uint32_t)x; of = 0; return; }
    if (of != sg_at * 4u + k || fm1_ms - ms > 1500u) sg_keep();
    of = sg_at * 4u + k; ms = fm1_ms;
    if (k == K_SGSCN) { x = (int32_t)(v & 15u) + t; if (x < 1 && sg_at + 1u < n) x = 1; sg_put(x < 0 ? 0u : x > (int32_t)SC_N ? SC_N : (uint32_t)x); }   /* (END only on the last row: SAVE + REC takes one out) */
    else if (v & 15u) { x = (int32_t)(v >> 4) + t; sg_row[sg_at] = (uint8_t)((v & 15u) | (uint32_t)(x < 0 ? 0 : x > 6 ? 6 : x) << 4); }
    sg_mark();
}
static void sg_key(uint32_t i)                          /* a white key: its scene on this row, then the next row */
{
    sg_keep(); sg_put(i + 1u); sg_mark();
    if (sg_at + 1u < SG_ROWS) sg_at++;
    if (!sc_has(i)) sc_tell("", i, " EMPTY");
}
static void sg_row_more(uint32_t out)                   /* REC: a row more here, the same again; SAVE + REC: this row out */
{
    const uint32_t n = sg_len();
    uint32_t i;
    if (sg_at >= n) return;
    if (!out && n >= SG_ROWS) { say("FULL"); return; }
    sg_keep();
    if (out) { for (i = sg_at; i + 1u < SG_ROWS; i++) sg_row[i] = sg_row[i + 1u]; sg_row[SG_ROWS - 1u] = 0; if (RN.play && sg_now != SG_HELD && sg_now > sg_at) sg_now--; }
    else { for (i = SG_ROWS - 1u; i > sg_at; i--) sg_row[i] = sg_row[i - 1u]; if (RN.play && sg_now != SG_HELD && sg_now > sg_at) sg_now++; sg_at++; }
    say(out ? "ROW OUT" : "ROW IN"); sg_mark();
}
static void sg_text(uint32_t k, char *b)
{
    static const char *const M[3] = {"OFF", "LOOP", "ONCE"};
    const uint32_t v = sg_row[sg_at];
    if (k == K_SGROW) num(b, (int32_t)sg_at + 1);
    else if (k == K_SONG) str_cpy(b, M[kn[K_SONG]], 8);
    else if (!(v & 15u)) str_cpy(b, k == K_SGSCN ? "END" : "-", 8);
    else num(b, (int32_t)(k == K_SGSCN ? v & 15u : sg_bars(sg_at)));
}
static void sg_step(int32_t t)                          /* PRESETS while the song plays: its next row, or the one before, on the bar */
{
    uint32_t i = sg_ask ? sg_ask - 1u : sg_now;
    if (i == SG_HELD) i = t > 0 ? SG_HELD : 0u;
    i = sg_find(i == SG_HELD ? 0u : t > 0 ? i + 1u : i ? i - 1u : sg_len() - 1u, t > 0 ? 1 : -1, 1);
    if (i == SG_HELD) return;
    sg_ask = (uint8_t)(i + 1u);
    { char c[8]; str_cpy(c, "ROW ", 8); num(c + 4, (int32_t)i + 1); str_cpy(sc_say, c, sizeof sc_say); say(sc_say); }
}
static void sc_step(int32_t t)                          /* PRESETS: the next scene kept, or the one before */
{
    int32_t i = (int32_t)(sc_q ? sc_q : sc_now) - 1, n;
    if (i < 0) i = t > 0 ? -1 : (int32_t)SC_N;
    for (n = 0; n < (int32_t)SC_N; n++) { i += t > 0 ? 1 : -1; if (i < 0) i = SC_N - 1; if (i >= (int32_t)SC_N) i = 0; if (sc_has((uint32_t)i)) { sc_go((uint32_t)i); return; } }
    say("NO SCENES");
}
static void sc_frame(void)                              /* every frame: what the audio did, and the writing, while stopped */
{
    static uint8_t near_[SC_DEV_LEN];
    static uint32_t moved;
    uint8_t d[SC_DEV_LEN];
    uint32_t i;
    if (sc_came) { sc_came = 0; bt_undo_n = 0; pg_und = 0; pg_rest(); if (bt_pos >= bt_n()) bt_pos = 0; }
    if (sc_pc) { i = sc_pc - 1u; sc_pc = 0; if (sc_has(i)) sc_go(i); }
    if (RN.play) { sc_stop_ms = fm1_ms; }
    if (!RN.play && sc_q) { i = sc_q - 1u; sc_q = 0; sc_go(i); }    /* (stopped before its bar) */
    if (!flash_ok) return;
    sc_dev(d);                                          /* the FM-1's own (MIDI, CROW, the look): kept by themselves once Rinse has the sector, when they rest */
    for (i = 0; i < SC_DEV_LEN && d[i] == near_[i]; i++) {}
    if (i < SC_DEV_LEN) { memcpy(near_, d, SC_DEV_LEN); moved = fm1_ms; }
    for (i = 0; i < SC_DEV_LEN && d[i] == sc_dev_was[i]; i++) {}
    if (i < SC_DEV_LEN && sc_there == SC_OURS && fm1_ms - moved > 3000u) sc_dirty |= 2u;
    { static uint8_t mode = 0xFF; if (mode != kn[K_SONG]) { if (mode != 0xFFu && sc_there == SC_OURS) sg_mark(); mode = kn[K_SONG]; } }
    if (sg_at > sg_len()) sg_at = sg_len();
    if (!sc_dirty || RN.play || fm1_ms - sc_stop_ms < 1200u || fm1_ms - sc_ms < (sc_dirty & 1u ? 300u : 3000u) ||   /* (the song: once its knobs rest) */
         RN.keys || RN.bkeys || RN.pkeys) return;   /* (the tails out first) */
    i = sc_dirty; sc_dirty = 0;
    sc_seal();
    if (sc_put()) { sc_there = SC_OURS; memcpy(sc_dev_was, sc_im + 20, SC_DEV_LEN); if (i & 1u && fm1_ms - sc_ms > 1500u) say("SAVED"); }
    else { say("NOT SAVED"); sc_there = SC_EMPTY; memcpy(sc_dev_was, d, SC_DEV_LEN); }
}
