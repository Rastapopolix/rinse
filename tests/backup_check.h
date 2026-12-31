/* The backup (app/backup.c) as a page or a SysEx tool uses it: out to a file, back into an empty FM-1; a damaged file, another firmware's data, and while it plays.
 * The same file in Rinse, Carpincho and Ferric. The test gives BK_OK(words, true), BK_SECTOR (the chip's bytes there), BK_TURN() (one turn of the main loop),
 * BK_PLAY() and BK_STOP(), BK_SAME() (what is live is what was saved) and BK_CHANGE() (make it something else) */
#ifndef SXQ
#define SXQ 64u
#endif
static unsigned char bk_file[8000], bk_got_[8000]; static unsigned bk_file_n;
static unsigned bk_take(void)                            /* what came out since */
{
    unsigned n = 0;
    while (so_r != so_w) { unsigned p = sx_out_q[so_r % SXQ], k = p & 15u, c = k == 5u ? 1u : k == 6u ? 2u : 3u, i; so_r++; for (i = 0; i < c; i++) if (n < sizeof bk_got_) bk_got_[n++] = (unsigned char)(p >> (8u + 8u * i)); }
    return n;
}
static void bk_in(const unsigned char *m, unsigned n) { unsigned i; for (i = 0; i < n; i++) app_sysex_byte(m[i]); BK_TURN(); }
static int bk_answer(int over)                           /* the file sent; the FM-1's last word */
{
    unsigned i, a = 0, n = 0; unsigned char end[7] = {0xF0, 0x7D, BK_1, BK_2, 3, 1, 0xF7};
    (void)bk_take();
    for (i = 0; i < bk_file_n; i++) if (bk_file[i] == 0xF7u) { if (bk_file[a + 4] == 3u && over) bk_in(end, 7); else bk_in(bk_file + a, i + 1u - a); a = i + 1u; n = bk_take(); }      /* (each answer read before the next is sent, as a page does) */
    return n > 6u && bk_got_[n - 3u] == 0x13u ? bk_got_[n - 2u] : -1;
}
static void bk_checks(void)
{
    static unsigned char was[4096]; static const unsigned char ask[6] = {0xF0, 0x7D, BK_1, BK_2, 1, 0xF7}; unsigned i, n = 0, a = 0, k;
    memcpy(was, BK_SECTOR, 4096); (void)bk_take(); bk_in(ask, 6);
    for (i = 0; i < 400u; i++) { unsigned c = bk_take(); for (k = 0; k < c; k++) { if (bk_got_[k] == 0xF0u) a = n; bk_file[n++] = bk_got_[k]; if (bk_got_[k] == 0xF7u) { if (bk_file[a + 4] == 0x11u) bk_file[a + 4] = 2; else n = a; } } BK_TURN(); }
    BK_OK("the backup: every chunk of it", n == (BK_LEN + 55u) / 56u * 72u); { const unsigned char e[6] = {0xF0, 0x7D, BK_1, BK_2, 3, 0xF7}; memcpy(bk_file + n, e, 6); bk_file_n = n + 6u; }
    BK_CHANGE(); memset(BK_SECTOR, 0xFF, 4096); k = (unsigned)bk_answer(0); BK_OK("  restored to an empty FM-1: byte for byte, and in use at once", !k && !memcmp(was, BK_SECTOR, BK_LEN) && BK_SAME());
    bk_file[40] ^= 1u; BK_CHANGE(); k = (unsigned)bk_answer(0); BK_OK("  a damaged file: refused, nothing written", k == 1u && !memcmp(was, BK_SECTOR, BK_LEN) && !BK_SAME()); bk_file[40] ^= 1u;
    BK_PLAY(); k = (unsigned)bk_answer(0); BK_OK("  while it plays: refused", k == 5u && !BK_SAME()); BK_STOP();
    k = (unsigned)bk_answer(0); BK_OK("  stopped: restored", !k && BK_SAME());
    memset(BK_SECTOR, 0x77, 4096); memcpy(BK_SECTOR, "ZZZ1", 4); BK_AGAIN(); BK_CHANGE(); k = (unsigned)bk_answer(0); BK_OK("  another firmware's data there: asks", k == 4u && !memcmp(BK_SECTOR, "ZZZ1", 4));
    k = (unsigned)bk_answer(1); BK_OK("  and with a yes, restored over it", !k && !memcmp(was, BK_SECTOR, BK_LEN) && BK_SAME());
}
