/* SPDX-License-Identifier: GPL-3.0-only
 * The backup: what is kept in the flash sector, to a file on the computer and back (the install page; any SysEx tool). F0 7D BK_1 BK_2 cmd .. F7, as Achuma's,
 * after Reel's. The page asks, the FM-1 answers, one message at a time; a chunk's number and a count are two bytes, the high seven bits first:
 *   01             what is kept, please  -> 10 nh nl (n chunks follow; 0: nothing saved yet), then 11 ih il data each
 *   02 ih il data  chunk i of one to restore  -> 12 ih il
 *   03 [1]         written, if it is whole and sound -> 13 r (0 written, and in place from now on; 1 not whole or not sound, nothing written; 2 the flash refused
 *                  it; 3 no flash; 4 another firmware's data is there: 03 01 writes over it; 5 playing: stop first, nothing written)
 * A chunk: 56 bytes, packed 7 bits a byte, the lowest first: 64 bytes. A backup file is the restore's own messages.
 * The same file in Rinse, Carpincho and Ferric. The app has, before it: BK_1, BK_2; BK_AT, BK_LEN, BK_MAGIC, BK_CRC (where the image's CRC-32 is, itself counted as 0);
 * if that CRC covers less than BK_LEN, BK_BODY, how much, and BK_MORE(im), is the rest of it sound too: a file that ends with BK_BODY is taken as well, the rest left empty;
 * BK_BUSY(), BK_ALIEN(), BK_PUT(im) (1: written and read back), BK_LOAD() (what was written, taken into use). It calls bk_loop() each turn of the main loop. */
#define BK_C 56u
#ifndef BK_BODY
#define BK_BODY BK_LEN
#define BK_MORE(im) 1
#endif
#define BK_N ((BK_LEN + BK_C - 1u) / BK_C)
static uint8_t bk_sx[80], bk_sx_at, bk_sx_on;
static volatile uint8_t bk_sx_n;                        /* a whole message waits: its length (0: none) */
static uint8_t bk_im[BK_C * BK_N] __attribute__((section(".pool"))), bk_got[(BK_N + 7u) / 8u];
static uint32_t bk_out = BK_N;                          /* the next chunk to send (BK_N: none) */
static void bk_byte(uint8_t b)                          /* the USB interrupt's */
{
    if (b >= 0xF8u) return;                             /* (realtime, anywhere) */
    if (b == 0xF0u) { bk_sx_on = !bk_sx_n; bk_sx_at = 0; return; }
    if (!bk_sx_on) return;
    if (b == 0xF7u) {
        bk_sx_on = 0;
        if (bk_sx_at > 3u && bk_sx[0] == 0x7Du && bk_sx[1] == BK_1 && bk_sx[2] == BK_2) { RING_PUBLISH(); bk_sx_n = bk_sx_at; }
    } else if (b & 0x80u || bk_sx_at >= sizeof bk_sx) bk_sx_on = 0;
    else bk_sx[bk_sx_at++] = b;
}
static void bk_send(uint32_t cmd, const uint8_t *d, uint32_t n)
{
    uint8_t m[80];
    uint32_t i, k = 5;
    m[0] = 0xF0; m[1] = 0x7D; m[2] = BK_1; m[3] = BK_2; m[4] = (uint8_t)cmd;
    for (i = 0; i < n && k < sizeof m - 1u; i++) m[k++] = d[i] & 0x7Fu;
    m[k++] = 0xF7;
    (void)ota_wire_send(m, k);
}
static uint32_t bk_r32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static int bk_sound(void)                               /* is what is in bk_im one of ours, whole? */
{
    uint32_t c = 0xFFFFFFFFu, i, k;
    if (bk_r32(bk_im) != BK_MAGIC) return 0;
    for (i = 0; i < BK_BODY; i++) { c ^= i >= BK_CRC && i < BK_CRC + 4u ? 0u : bk_im[i]; for (k = 0; k < 8u; k++) c = c >> 1 ^ (c & 1u ? 0xEDB88320u : 0u); }
    return bk_r32(bk_im + BK_CRC) == ~c && BK_MORE(bk_im);
}
static uint32_t bk_restore(int over)
{
    uint32_t i, f, n = 0;
    if (!flash_ok) return 3;
    while (n < BK_N && bk_got[n >> 3] >> (n & 7u) & 1u) n++;
    if (n < BK_N) {
        for (i = n; i < BK_N; i++) if (bk_got[i >> 3] >> (i & 7u) & 1u) return 1;
        if (n != (BK_BODY + BK_C - 1u) / BK_C) return 1;
        memset(bk_im + BK_BODY, 0xFF, sizeof bk_im - BK_BODY);
    }
    if (!bk_sound()) return 1;
    if (BK_BUSY()) return 5;
    if (BK_ALIEN() && !over) return 4;
    if (!BK_PUT(bk_im)) return 2;
    f = irq_save();                                     /* (the sound reads what is put in place) */
    BK_LOAD();
    irq_restore(f);
    return 0;
}
static void bk_loop(void)
{
    uint32_t n = bk_sx_n, i, acc = 0, nb = 0, k = 0;
    if (n) {
        const uint8_t *m = bk_sx + 3;                   /* (after 7D and the mark) */
        if (m[0] == 0x01u) {
            uint8_t r[2] = {0, 0};
            memset(bk_im, 0, sizeof bk_im);
            bk_out = BK_N;
            if (flash_ok && !st_read(BK_AT, bk_im, BK_LEN) && bk_sound()) { r[1] = (uint8_t)BK_N; bk_out = 0; }
            memset(bk_got, 0, sizeof bk_got);           /* (a restore half sent is gone) */
            bk_send(0x10u, r, 2);
        } else if (m[0] == 0x02u && n == 3u + 3u + 64u && !m[1] && m[2] < BK_N) {
            uint8_t a[2];
            const uint32_t c = m[2];
            if (!c) memset(bk_got, 0, sizeof bk_got);
            bk_out = BK_N;                              /* (a backup going out stops) */
            for (i = 0; i < 64u && k < BK_C; i++) {
                acc |= (uint32_t)(m[3 + i] & 0x7Fu) << nb; nb += 7u;
                if (nb >= 8u) { bk_im[c * BK_C + k++] = (uint8_t)acc; acc >>= 8; nb -= 8u; }
            }
            bk_got[c >> 3] |= (uint8_t)(1u << (c & 7u));
            a[0] = 0; a[1] = (uint8_t)c;
            bk_send(0x12u, a, 2);
        } else if (m[0] == 0x03u) {
            uint8_t r = (uint8_t)bk_restore(n > 4u && m[1] == 1u);
            if (r != 4u && r != 5u) memset(bk_got, 0, sizeof bk_got);
            bk_send(0x13u, &r, 1);
        }
        RING_PUBLISH();
        bk_sx_n = 0;
    }
    while (bk_out < BK_N && so_w - so_r + 24u <= SXQ) { /* 24 packets a chunk: as there is room, never waiting */
        uint8_t d[2u + 64u];
        acc = nb = 0; k = 2;
        d[0] = 0; d[1] = (uint8_t)bk_out;
        for (i = 0; i < BK_C; i++) {
            acc |= (uint32_t)bk_im[bk_out * BK_C + i] << nb; nb += 8u;
            while (nb >= 7u) { d[k++] = (uint8_t)(acc & 0x7Fu); acc >>= 7; nb -= 7u; }
        }
        bk_send(0x11u, d, k); bk_out++;
    }
}
_Static_assert(BK_N < 128u && BK_AT % 4096u == 0u && BK_LEN <= 3840u, "the backup's chunks");
