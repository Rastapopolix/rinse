/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis */
/* A break of your own, sent from the break editor (docs/sendbreak.js) over USB into A, B or C, and played at once: no install,
 * nothing written to the flash. It is in the RAM alone, unless the page asks to keep it (keep.c): power-off brings back the one installed. Rinse goes on playing while it
 * comes: the slices change as they arrive, their kinds and the ring at the end. One that is cut off, or not sound, is dropped and
 * the installed one comes back (there is no room to hold both).
 * F0 7D 'R' 'N' cmd .. F7, beside the backup's (backup.c: 01 to 03, 10 to 13). n: the place, 0 A, 1 B, 2 C. The FM-1's answers are cmd + 10 (hex):
 *   20 n              one is coming for n      -> 30 r      0 go on; 1 no such place in this build
 *   21 ih il d.. c    part i: SB_C bytes, packed 7 bits a byte, the lowest first (512 bytes), then their CRC-16 in three (7, 7 and 2 bits)
 *                                              -> 31 ih il  taken. Nothing: send it again. Up to SB_Q parts may be on their way at once.
 *                     parts 0 .. SB_N - 1 are the 8-bit sound; part SB_N is its head (RinseBreak's first 144 bytes), then the sound's CRC-32
 *   22                that was all             -> 32 r      0 it plays; 1 not whole (the missing may still be sent, then 22 again); 2 not sound: dropped
 *   23 n              the installed one again  -> 33 r      as 20's
 *   24                what plays?              -> 34, then for each place: 1 a sent one, 0 the installed (+ 2: one is kept for it in the flash; + 4: it is the one that plays);
 *                                                 its name, 12 bytes, 0 after it
 *   25 n [1]          keep n's                -> 35 r [w]  0 kept; 1 no sent one there; 2 the flash refused; 3 no flash; 4 something else is there (w: 1 Tessera's or
 *                                                 Melodee's, 2 another's): 25 n 1 writes over it; 5 playing: stop first; 6 BITS has made it 4-bit: send it again
 *   26 n              take the kept one off    -> 36 r      0 off, and the installed one plays; 1 none is kept; 2, 3, 5 as above. Both answer when all is done */
#define SB_C 448u
enum { SB_P = SB_C / 7u * 8u, SB_N = (BRK_N + SB_C - 1u) / SB_C };   /* a part as 7-bit bytes; the sound's parts */
#define SB_Q 4u
#define SB_WAIT 4000u                                   /* ms without a part: given up */
typedef struct { uint8_t d[SB_C], c[3]; uint16_t i; } SbPart;
/* (all of this in .bss, never .pool: what .pool takes is taken from the breaks' arena, which has under 2 KB to spare) */
static SbPart sb_q[SB_Q];
static volatile uint32_t sb_w, sb_r;                    /* parts in (the USB interrupt), parts done (the main loop) */
static uint8_t sb_new[BRK_HEAD + 4u] __attribute__((aligned(4)));
static uint8_t sb_got[(SB_N + 8u) / 8u];
static uint8_t sb_hdr[6], sb_cmd;                       /* a message's first bytes, as they come */
static uint16_t sb_at, sb_acc; static uint8_t sb_nb, sb_on;
static volatile uint8_t sb_do, sb_arg, sb_yes;                  /* a short message waits: its cmd (0: none) */
static uint32_t sb_ms; static uint8_t sb_pct;
static char sb_say[16];
static void sb_byte(uint8_t b)                          /* the USB interrupt's: a part goes into its buffer as it comes */
{
    SbPart *p = &sb_q[sb_w % SB_Q];
    if (b >= 0xF8u) return;                             /* (realtime, anywhere) */
    if (b == 0xF0u) { sb_on = 1; sb_at = 0; return; }
    if (!sb_on) return;
    if (b == 0xF7u) {
        sb_on = 0;
        if (sb_at < 4u) return;
        if (sb_cmd == 0x21u) { if (sb_at == 6u + SB_P + 3u) { RING_PUBLISH(); sb_w++; } }
        else if (!sb_do) { sb_arg = sb_at > 4u ? sb_hdr[4] : 0x7Fu; sb_yes = sb_at > 5u && sb_hdr[5] == 1u; RING_PUBLISH(); sb_do = sb_cmd; }
        return;
    }
    if (b & 0x80u) { sb_on = 0; return; }
    if (sb_at < 4u) {
        static const uint8_t H[3] = {0x7D, BK_1, BK_2};
        if (sb_at < 3u ? b != H[sb_at] : b < 0x20u || b > 0x26u) { sb_on = 0; return; }
        sb_cmd = b; sb_nb = 0; sb_acc = 0;
        if (sb_at == 3u && b == 0x21u && sb_w - sb_r >= SB_Q) { sb_on = 0; return; }   /* (no room: not answered, so sent again) */
    } else if (sb_cmd != 0x21u) { if (sb_at > 5u) { sb_on = 0; return; } sb_hdr[sb_at] = b; }
    else if (sb_at == 4u) p->i = (uint16_t)(b << 7);
    else if (sb_at == 5u) p->i |= b;
    else if (sb_at < 6u + SB_P) {
        const uint32_t k = sb_at - 6u;
        sb_acc |= (uint16_t)((uint32_t)b << sb_nb); sb_nb += 7u;
        if (sb_nb >= 8u) { p->d[k * 7u / 8u] = (uint8_t)sb_acc; sb_acc >>= 8; sb_nb -= 8u; }
    } else if (sb_at < 6u + SB_P + 3u) p->c[sb_at - 6u - SB_P] = b;
    else { sb_on = 0; return; }
    sb_at++;
}
static void sb_installed(uint32_t n)                    /* the break this build has for n, in its place */
{
    rn_busy = 0;
    app_break_set(n, 0);
}
static int sb_has(uint32_t i) { return sb_got[i >> 3] >> (i & 7u) & 1u; }
static uint32_t sb_crc(const uint8_t *p, uint32_t n)    /* zlib's, 4 bits a step */
{
    uint32_t c = 0xFFFFFFFFu, k;
    while (n--) { c ^= *p++; for (k = 0; k < 2u; k++) { uint32_t t = c & 15u, j; for (j = 0; j < 4u; j++) t = t & 1u ? t >> 1 ^ 0xEDB88320u : t >> 1; c = c >> 4 ^ t; } }
    return ~c;
}
static uint32_t sb_end(void)
{
    const uint32_t n = rn_busy - 1u;
    uint8_t *h = rn_head[n];
    uint32_t i, f;
    for (i = 0; i <= SB_N; i++) if (!sb_has(i)) return 1;
    fm1_wdt_feed();
    if (memcmp(sb_new, "RINSE BREAK v1", 15) || bk_r32(sb_new + BRK_HEAD) != sb_crc(rn_ram + n * BRK_N, BRK_N)) { sb_installed(n); return 2; }
    for (i = 16; i < 27u && sb_new[i] >= 32u && sb_new[i] < 91u; i++) {}   /* (the name: what the font has) */
    while (i < 28u) sb_new[i++] = 0;
    f = irq_save();
    memcpy(h, sb_new, BRK_HEAD);
    rinse_use_break(&RN, n, (const RinseBreak *)h);     /* (its head alone is there: brk_bits and the rest read no more of a sent one) */
    rinse_plan(&RN);
    irq_restore(f);
    rn_sent[n] = 1; rn_kept[n] = 0; rn_sent4[n] = 0; rn_sent_x[n] = 0; rn_busy = 0;
    rn_bits = 0;                                        /* (made 4-bit now if BITS is 4) */
    return 0;
}
static void sb_told(const char *a, uint32_t n) { const uint32_t l = str_len(a); str_cpy(sb_say, a, sizeof sb_say); sb_say[l] = (char)('A' + n); sb_say[l + 1u] = 0; say(sb_say); }
static void sb_pc(uint32_t pc)                          /* "A 40%", at each ten */
{
    if (pc == sb_pct || pc >= 100u) return;
    sb_pct = (uint8_t)pc; sb_say[0] = (char)('A' + rn_busy - 1u); sb_say[1] = ' '; sb_say[2] = (char)('0' + pc / 10u); sb_say[3] = '0'; sb_say[4] = '%'; sb_say[5] = 0; say(sb_say);
}
static void sb_keep(uint32_t c, uint32_t n, uint32_t yes)    /* 25, 26: refused at once, or begun */
{
    uint8_t a[2] = {0, 0};
    if (rn_busy) sb_installed(rn_busy - 1u);            /* (one half sent is dropped) */
    if (n >= rn_have || (c == 0x25u ? !rn_sent[n] : !kp_has[n])) a[0] = 1;
    else if (!flash_ok) a[0] = 3;
    else if (RN.play) a[0] = 5;
    else if (c == 0x25u && rn_kept[n]) a[0] = 0;
    else if (c == 0x25u && (rn_sent4[n] || kn[K_BITS])) a[0] = 6;
    else if (c == 0x25u && !yes && (a[1] = (uint8_t)kp_who(n)) != 0) a[0] = 4;
    else { kp_start(n, c == 0x26u); sb_pct = 0xFF; return; }
    bk_send(c + 0x10u, a, 2);
}
static void sb_loop(void)
{
    if (kp_on) {                                        /* a break on its way to the flash: nothing else till it is there */
        const uint32_t n = kp_on - 1u, gone = kp_gone;
        uint8_t a[2] = {0, 0};
        int r;
        if (!gone) sb_pc(kp_i * 10u / (KP_SECS + 1u) * 10u);
        r = kp_step();
        if (r < 0) return;
        a[0] = (uint8_t)r;
        if (!r && gone) sb_installed(n);
        sb_told(r ? "NOT KEPT " : gone ? "OLD " : "KEPT ", n);
        bk_send(gone ? 0x36u : 0x35u, a, 2);
    }
    while (sb_r != sb_w) {
        const SbPart *p = &sb_q[sb_r % SB_Q];
        const uint32_t i = p->i;
        if (rn_busy && i <= SB_N && ota_crc16(p->d, SB_C, 0) == ((uint32_t)p->c[0] | (uint32_t)p->c[1] << 7 | (uint32_t)p->c[2] << 14)) {
            uint8_t a[2];
            if (i == SB_N) memcpy(sb_new, p->d, sizeof sb_new);
            else memcpy(rn_ram + (rn_busy - 1u) * BRK_N + i * SB_C, p->d, i == SB_N - 1u ? BRK_N - i * SB_C : SB_C);
            sb_got[i >> 3] |= (uint8_t)(1u << (i & 7u));
            a[0] = (uint8_t)(i >> 7); a[1] = (uint8_t)(i & 127u);
            sb_ms = fm1_ms;
            bk_send(0x31u, a, 2);
            sb_pc(i * 10u / SB_N * 10u);
        }
        RING_PUBLISH();
        sb_r++;
    }
    if (sb_do) {
        uint8_t r = 0;
        const uint32_t c = sb_do, n = sb_arg;
        if (c == 0x20u || c == 0x23u) {
            if (n >= rn_have) r = 1;
            else {
                if (rn_busy && rn_busy != n + 1u) sb_installed(rn_busy - 1u);   /* (one half sent elsewhere is dropped) */
                if (c == 0x20u) { memset(sb_got, 0, sizeof sb_got); sb_pct = 0xFF; rn_busy = (uint8_t)(n + 1u); sb_ms = fm1_ms; }
                else { sb_installed(n); sb_told("OLD ", n); }
            }
            bk_send(c + 0x10u, &r, 1);
        } else if (c == 0x22u) {
            const uint32_t at = rn_busy;
            r = at ? (uint8_t)sb_end() : 1u;
            if (!r) sb_told("NEW ", at - 1u); else if (r == 2u) sb_told("BAD ", at - 1u);
            sb_ms = fm1_ms;
            bk_send(0x32u, &r, 1);
        } else if (c >= 0x25u) sb_keep(c, n, sb_yes);
        else {
            uint8_t a[BREAKS * 13u];
            uint32_t i;
            memset(a, 0, sizeof a);
            for (i = 0; i < rn_have; i++) { a[i * 13u] = (uint8_t)(rn_sent[i] | kp_has[i] << 1 | rn_kept[i] << 2); memcpy(a + i * 13u + 1u, rinse_break(i)->name, 11); }
            bk_send(0x34u, a, sizeof a);
        }
        RING_PUBLISH();
        sb_do = 0;
    }
    if (rn_busy && fm1_ms - sb_ms > SB_WAIT) { const uint32_t n = rn_busy - 1u; sb_installed(n); sb_told("LOST ", n); }
}
_Static_assert(SB_C % 7u == 0u && 7u + SB_P + 3u < OTA_FRAME_MAX && BRK_HEAD + 4u <= SB_C, "a part");
