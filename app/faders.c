/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis */
/* FADERS (GLO): sixteen links, a CC on any channel to a setting, a macro or a move held; at power-on CC 32 .. 47, as a 16n
 * or a 16nx sends them. The FM-1's own, not a scene's: kept in the scenes' sector (scenes.c), byte 87: 1, then the
 * sixteen, a CC and what it moves each: 0 nothing, a sound's knob + 1, or 128 + a move (its own number, however many
 * knobs come before). A link comes before a CC's fixed place. SAVE held on the page and a fader moved: its CC on the link shown. */
enum { FD_N = 16 };
static uint8_t *const fd = sc_im + FD_AT + 1;
static volatile uint8_t fd_in = 255, fd_new;            /* the last CC that came in; since the main loop looked */
static uint8_t fd_at;
static const uint8_t FD_0[FD_N] = {K_BREAK + 1, K_BASS + 1, K_PAD + 1, K_KIT + 1, K_MAC1 + 1, K_MAC2 + 1, K_MAC3 + 1, K_MAC4 + 1, K_CHOP + 1, K_ROLLS + 1, K_FILT + 1, K_ECHO + 1, K_MIXA + 1, K_MIXB + 1, K_MIXC + 1, K_PTONE + 1};
static void fd_boot(void)                               /* after the sector's read: what was kept, checked, or power-on's */
{
    uint32_t i;
    const int own = sc_im[FD_AT] == 1u;
    sc_im[FD_AT] = 1;
    for (i = 0; i < FD_N; i++) {
        uint8_t *p = fd + 2u * i;
        if (!own) { p[0] = (uint8_t)(32u + i); p[1] = FD_0[i]; }
        else if (p[0] > 127u || (p[1] < 128u ? p[1] > K_SOUNDS : p[1] > 136u)) { p[0] = (uint8_t)(32u + i); p[1] = 0; }
    }
}
static int fd_cc(uint32_t cc, uint32_t v)               /* a CC, in the audio's time: 1, a link had it (one on OFF keeps it still) */
{
    uint32_t i, had = 0;
    fd_in = (uint8_t)cc; fd_new = 1;
    for (i = 0; i < FD_N; i++) if (fd[2u * i] == cc) { const uint32_t to = fd[2u * i + 1u]; had = 1; if (to) ctl_set(to < 128u ? to : K_SOUNDS + 1u + to - 128u, v); }
    return (int)had;
}
static void fd_turn(uint32_t k, int32_t t)
{
    uint8_t *p = fd + 2u * fd_at;
    int32_t v;
    if (k == K_FDAT) { v = (int32_t)fd_at + t; fd_at = (uint8_t)(v < 0 ? 0 : v >= FD_N ? FD_N - 1 : v); return; }
    if (k == K_FDCC) { v = (int32_t)p[0] + t; p[0] = (uint8_t)(v < 0 ? 0 : v > 127 ? 127 : v); }
    else if (k == K_FDSET) { v = (p[1] < 128u ? (int32_t)p[1] : (int32_t)(p[1] - 127u + K_SOUNDS)) + t; v = v < 0 ? 0 : v > (int32_t)CTL_N ? (int32_t)CTL_N : v; p[1] = (uint8_t)(v <= (int32_t)K_SOUNDS ? v : v - (int32_t)K_SOUNDS + 127); }
    else return;
    sg_mark();
}
static void fd_learn(uint32_t save)                     /* the link that had that CC takes this one's */
{
    const uint32_t cc = fd_in;
    uint32_t i;
    if (!fd_new) return;
    fd_new = 0;
    if (rn_page != PG_FADERS) return;
    if (!save) { for (i = 0; i < FD_N; i++) if (fd[2u * i] == cc) { fd_at = (uint8_t)i; break; } return; }   /* (a fader moved: its link) */
    if (fd[2u * fd_at] == cc) return;
    for (i = 0; i < FD_N; i++) if (fd[2u * i] == cc) fd[2u * i] = fd[2u * fd_at];
    fd[2u * fd_at] = (uint8_t)cc; say("LEARNT"); sg_mark();
}
static const char *fd_name(uint32_t to) { return !to ? "OFF" : to < 128u ? KN[to - 1u].name : MV_NAME[to - 128u]; }
static uint32_t fd_level(uint32_t to)                   /* what it moves, now: 0 .. 1000 */
{
    if (!to) return 0;
    if (to < 128u) return kn[to - 1u] * 1000u / (KN[to - 1u].max ? KN[to - 1u].max : 1u);
    return ctl_moves >> (to - 128u) & 1u ? 1000u : 0u;
}
static void pf_text(uint32_t k, char *b)                /* the values of BLND, MAP's and FADERS' knobs */
{
    const McSlot *s = &mc[0][0] + mc_at;
    if (k == K_BLND) {
        const uint32_t a = kn[K_MIXA], y = kn[K_MIXB], c = kn[K_MIXC];
        uint32_t n = 0;
        if (a) b[n++] = 'A';
        if (y) b[n++] = 'B';
        if (c) b[n++] = 'C';
        if (!n) b[n++] = 'A';
        b[n] = 0;
    }
    else if (k == K_MMAT) { b[0] = (char)('1' + mc_at / MC_SLOTS); b[1] = (char)('A' + mc_at % MC_SLOTS); b[2] = 0; }
    else if (k == K_MMSET) str_cpy(b, s->to ? KN[s->to - 1u].name : "OFF", 8);
    else if (k == K_MMFROM || k == K_MMTO) { if (s->to) kn_say(s->to - 1u, k == K_MMFROM ? s->a : s->b, b); else str_cpy(b, "-", 2); }
    else if (k == K_FDAT) num(b, (int32_t)fd_at + 1);
    else if (k == K_FDCC) num(b, fd[2u * fd_at]);
    else if (k == K_FDSET) str_cpy(b, fd_name(fd[2u * fd_at + 1u]), 8);
    else if (fd_in > 127u) str_cpy(b, "-", 2);
    else num(b, fd_in);
}
