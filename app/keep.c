/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis */
/* KEEP: a break sent over USB (send.c), written to the flash, there again at power-on, and after an update of Rinse. Only when the
 * editor asks, and over anything else's data only after a yes there.
 * The flash above the app is Tessera's: a kept break takes the place of one of its projects, both of that project's copies
 * (tessera/firmware/src/storage.c ST_PROJ_RUN): A has project D's 20 sectors, B project C's, C project B's. Project A is never touched.
 * In each sector the first 80 of the last 256 bytes stay erased: the update loader reads them as an update record (loader/ldr_core.c), and
 * erased they are none. That leaves 4,016 bytes a sector, 80,320 a place. In them, end to end:
 *   0  "RNB1"   4 the CRC-32 of all from 32 on   8 how long that is   12 the print of the break this build has in the place   16 free (0)
 *   32 the break's head (RinseBreak's first 144 bytes)   176 its 8-bit sound
 * The first sector is erased first and written last, its first 32 bytes at the very end: one cut off is none, and the installed one plays.
 * A kept one gives way to a break of yours installed after it (one that isn't built in, and not the one it was kept over). */
#define KP_SECS 20u
#define KP_FREE 80u
#define KP_MAGIC 0x31424E52u                            /* "RNB1" */
enum { KP_CAP = 4096 - 80, KP_HDR = 32, KP_LEN = BRK_HEAD + BRK_N, KP_ALL = KP_HDR + KP_LEN };
_Static_assert(KP_ALL <= KP_SECS * KP_CAP, "a break fits its place");
static const struct { uint32_t at; uint8_t n; } KP_RUN[BREAKS][3] = {
    {{0x93000u, 10}, {0xD2000u, 6}, {0xF4000u, 4}}, {{0xC8000u, 10}, {0xEA000u, 10}, {0, 0}}, {{0xB4000u, 20}, {0, 0}, {0, 0}}};
static const uint32_t KP_PROJ[BREAKS][2] = {{0x93000u, 0xD2000u}, {0xC8000u, 0xEA000u}, {0xB4000u, 0xBE000u}};   /* where Tessera's two copies begin */
static uint8_t kp_has[BREAKS];                          /* a sound one is in the flash */
static uint8_t kp_begun[BREAKS];                        /* what is in its place is a write of ours that was cut off */
static uint32_t kp_hdr[KP_HDR / 4u];
static uint32_t kp_at(uint32_t n, uint32_t i) { uint32_t r = 0; while (i >= KP_RUN[n][r].n) i -= KP_RUN[n][r++].n; return KP_RUN[n][r].at + i * 4096u; }
static int kp_in(uint32_t off, uint32_t len)            /* wholly in one of the three places */
{
    uint32_t n, r;
    for (n = 0; n < BREAKS; n++) for (r = 0; r < 3u; r++) if (KP_RUN[n][r].n && FL_IN(off, len, KP_RUN[n][r].at, KP_RUN[n][r].at + KP_RUN[n][r].n * 4096u)) return 1;
    return 0;
}
static uint32_t kp_flash(uint32_t n, uint32_t pos, uint32_t *run)   /* where byte pos of a kept break is, and how many follow it there */
{
    const uint32_t o = pos % KP_CAP;
    *run = o < 3840u ? 3840u - o : KP_CAP - o;
    return kp_at(n, pos / KP_CAP) + (o < 3840u ? o : o + KP_FREE);
}
static int kp_read(uint32_t n, uint32_t pos, uint8_t *to, uint32_t len)
{
    while (len) {
        uint32_t run, at = kp_flash(n, pos, &run);
        if (run > len) run = len;
        if (st_read(at, to, run)) return 1;
        pos += run; to += run; len -= run;
    }
    return 0;
}
static uint32_t kp_crc(uint32_t c, const uint8_t *p, uint32_t n)    /* zlib's, 4 bits a step; from 0xFFFFFFFF, and ~ at the end */
{
    static const uint32_t T[16] = {0x00000000u, 0x1DB71064u, 0x3B6E20C8u, 0x26D930ACu, 0x76DC4190u, 0x6B6B51F4u, 0x4DB26158u, 0x5005713Cu,
        0xEDB88320u, 0xF00F9344u, 0xD6D6A3E8u, 0xCB61B38Cu, 0x9B64C2B0u, 0x86D3D2D4u, 0xA00AE278u, 0xBDBDF21Cu};
    while (n--) { c ^= *p++; c = c >> 4 ^ T[c & 15u]; c = c >> 4 ^ T[c & 15u]; }
    return c;
}
static const RinseBreak *const volatile KP_IMAGE[BREAKS] = {&RINSE_BREAK, &RINSE_BREAK_B, &RINSE_BREAK_C};   /* (volatile: read from the image, never folded, as another break can be baked in) */
static uint32_t kp_print(uint32_t n)                    /* the break this build has for n: its ring */
{
    const RinseBreak *b = KP_IMAGE[n];
    return ~kp_crc(0xFFFFFFFFu, b->ring, sizeof b->ring);
}
static int kp_built(uint32_t n)                         /* and is it one of Rinse's own? */
{
    const RinseBreak *b = KP_IMAGE[n];
    return !memcmp(b->name, "BUILT IN", 8);
}
static int kp_sound(uint32_t n, uint8_t *head, uint8_t *mu)  /* a whole one in the flash? head, mu: where it goes too (0: only looked at) */
{
    uint8_t b[256];
    uint32_t pos = 0, c = 0xFFFFFFFFu;
    if (!flash_ok || kp_read(n, 0, (uint8_t *)kp_hdr, KP_HDR) || kp_hdr[0] != KP_MAGIC || kp_hdr[2] != KP_LEN) return 0;
    while (pos < KP_LEN) {
        const uint32_t k = pos < BRK_HEAD ? BRK_HEAD : KP_LEN - pos < sizeof b ? KP_LEN - pos : sizeof b;
        uint8_t *to = pos < BRK_HEAD ? head ? head : b : mu ? mu + (pos - BRK_HEAD) : b;
        if (kp_read(n, KP_HDR + pos, to, k)) return 0;
        c = kp_crc(c, to, k); pos += k;
        if (!(pos & 0x1F00u)) fm1_wdt_feed();
    }
    return ~c == kp_hdr[1];
}
static int kp_load(uint32_t n)                          /* at power-on: the kept one into place n. 0: none, or it gives way (the caller puts the installed one there) */
{
    uint32_t way;
    kp_has[n] = kp_begun[n] = 0;
    if (!flash_ok || kp_read(n, 0, (uint8_t *)kp_hdr, KP_HDR)) return 0;
    way = kp_hdr[3] != kp_print(n) && !kp_built(n);
    kp_has[n] = (uint8_t)kp_sound(n, rn_head[n], way ? 0 : rn_ram + n * BRK_N);
    if (way || !kp_has[n]) return 0;
    rinse_use_break(&RN, n, (const RinseBreak *)rn_head[n]);
    return 1;
}
static void kp_get(uint32_t n, uint32_t at, uint8_t *to, uint32_t len) { (void)kp_read(n, KP_HDR + BRK_HEAD + at, to, len); }   /* its 8-bit again (BITS) */
static int kp_who(uint32_t n)                           /* whose data is in the place: 0 nobody's or ours, 1 Tessera's (or Melodee's), 2 another's */
{
    uint32_t b[64], i, k, s;
    if (kp_has[n] || kp_begun[n]) return 0;
    for (i = 0; i < 2u; i++) if (!st_read(KP_PROJ[n][i], b, 4) && b[0] == 0x554C4546u) return 1;    /* "FELU", storage.c ST_MAGIC */
    for (s = 0; s < KP_SECS; s++) {
        fm1_wdt_feed();
        for (i = 0; i < 4096u; i += sizeof b) { if (st_read(kp_at(n, s) + i, b, sizeof b)) return 2; for (k = 0; k < 64u; k++) if (b[k] != 0xFFFFFFFFu) return 2; }
    }
    return 0;
}
static int kp_erase(uint32_t off)                       /* as sc_erase: the sound stops for it (Rinse is stopped) */
{
    uint32_t took, f;
    int rc;
    if (!kp_in(off, 4096u)) return -8;
    fm1_wdt_feed();
    f = irq_save();
    audio_silence();
    fm1__led_lines(0);
    rc = FL_FAR(fl_erase4k_ram)(off, &took);
    irq_restore(f);
    return rc;
}
static const uint8_t *kp_ram(uint32_t n, uint32_t pos, uint32_t *run)   /* byte pos as it is in the RAM */
{
    if (pos < KP_HDR) { *run = KP_HDR - pos; return (const uint8_t *)kp_hdr + pos; }
    pos -= KP_HDR;
    if (pos < BRK_HEAD) { *run = BRK_HEAD - pos; return rn_head[n] + pos; }
    pos -= BRK_HEAD;
    *run = BRK_N - pos; return rn_ram + n * BRK_N + pos;
}
static int kp_write(uint32_t n, uint32_t pos, uint32_t end)   /* bytes pos .. end, and read back. 1: right */
{
    while (pos < end) {
        uint8_t b[128];
        uint32_t a, r, k = end - pos, i;
        const uint8_t *p = kp_ram(n, pos, &r);
        const uint32_t at = kp_flash(n, pos, &a);
        if (k > a) k = a;
        if (k > r) k = r;
        if (k > sizeof b) k = sizeof b;
        if (!kp_in(at, k) || fl_write(at, p, k) || st_read(at, b, k)) return 0;
        for (i = 0; i < k; i++) if (b[i] != p[i]) return 0;
        pos += k;
    }
    return 1;
}
/* a sector each turn of the main loop, so that the screen and the page see it go on */
static uint8_t kp_on, kp_gone, kp_i;                    /* the place (+ 1); 1: being taken off; how far */
static void kp_start(uint32_t n, uint32_t gone)
{
    kp_on = (uint8_t)(n + 1u); kp_gone = (uint8_t)gone; kp_i = 0; kp_has[n] = 0; kp_begun[n] = 1;
    if (gone) {                                         /* (what plays is no longer in the flash: BITS can't read it there) */
        if (rn_kept[n]) { rn_kept[n] = 0; rn_sent4[n] = kn[K_BITS] ? (uint8_t)RN_BLKS : 0u; }
        return;
    }
    rn_busy = kp_on;                                    /* (BITS leaves it alone) */
    memset(kp_hdr, 0, sizeof kp_hdr);
    kp_hdr[0] = KP_MAGIC; kp_hdr[2] = KP_LEN; kp_hdr[3] = kp_print(n);
    kp_hdr[1] = ~kp_crc(kp_crc(0xFFFFFFFFu, rn_head[n], BRK_HEAD), rn_ram + n * BRK_N, BRK_N);
}
static int kp_step(void)                                /* -1 more to do; else how it ended: 0 done, 2 the flash refused, 5 PLAY was pressed */
{
    const uint32_t n = kp_on - 1u, i = kp_i, end = (i + 1u) * KP_CAP < KP_ALL ? (i + 1u) * KP_CAP : KP_ALL;
    uint32_t t;
    int r = -1;
    if (RN.play) r = 5;
    else if (i < KP_SECS) {
        for (t = 0; t < 2u; t++) if (!kp_erase(kp_at(n, i)) && (!i || kp_gone || kp_write(n, i * KP_CAP, end))) break;
        if (t == 2u) r = 2; else kp_i++;
    } else if (!kp_gone && !(kp_write(n, KP_HDR, KP_CAP) && kp_write(n, 0, KP_HDR))) r = 2;
    else { r = 0; kp_begun[n] = 0; kp_has[n] = !kp_gone; if (!kp_gone) rn_kept[n] = 1; }
    if (r >= 0) { if (!kp_gone) { rn_busy = 0; rn_bits = 0; } kp_on = 0; }
    return r;
}
