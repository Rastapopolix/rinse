/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis */
/* MONITOR: the last MIDI message each way, but a clock's pulse, and the last line to crow and from it, kept by whoever sends or hears them, for a page that shows them.
 * The same file in Rinse, Reel, Soft Wax and Strofa */
static volatile unsigned mon_min, mon_mout;             /* status, then its two bytes, from the lowest; 0: none yet */
static char mon_out[20], mon_in[20];                    /* to crow, from crow */
static void mon_midi(volatile unsigned *to, unsigned st, unsigned a, unsigned b) { if (st >= 0x80u && st != 0xF8u && st != 0xFEu) *to = st | (a & 127u) << 8 | (b & 127u) << 16; }
static void mon_line(char *to, const char *b, unsigned n)   /* its first nineteen letters, without crow's ^^ */
{
    unsigned i = 0;
    while (n && *b == '^') { b++; n--; }
    for (; i < 19u && i < n && b[i]; i++) to[i] = b[i] < 32 || b[i] > 124 ? '?' : b[i];
    to[i] = 0;
}
static char *mon_s(char *d, const char *s) { while (*s) *d++ = *s++; return d; }
static char *mon_n(char *d, unsigned v) { if (v > 99u) *d++ = (char)('0' + v / 100u); if (v > 9u) *d++ = (char)('0' + v / 10u % 10u); *d++ = (char)('0' + v % 10u); return d; }
static const char *mon_says(char *d, unsigned m)        /* "C4 ON 100 CH1", sixteen letters at most, into d (17) */
{
    static const char *const N[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    const unsigned st = m & 255u, k = st >> 4, a = m >> 8 & 127u, b = m >> 16 & 127u;
    char *const s = d;
    if (!m) d = mon_s(d, "-");
    else if (k == 15u) d = mon_s(d, st == 0xFAu ? "START" : st == 0xFBu ? "CONTINUE" : st == 0xFCu ? "STOP" : st == 0xF2u ? "SONG POSITION" : "SYSTEM");
    else {
        if (k < 10u) {
            d = mon_s(d, N[a % 12u]);
            if (a < 12u) d = mon_s(d, "-1"); else d = mon_n(d, a / 12u - 1u);
            if (k == 9u && b) d = mon_n(mon_s(d, " ON "), b); else d = mon_s(d, " OFF");
        } else if (k == 11u) d = mon_n(mon_s(mon_n(mon_s(d, "CC "), a), " "), b);
        else if (k == 12u) d = mon_n(mon_s(d, "PROGRAM "), a + 1u);
        else d = mon_s(d, k == 14u ? "BEND" : "PRESSURE");
        d = mon_n(mon_s(d, " CH"), (st & 15u) + 1u);
    }
    *d = 0;
    return s;
}
