/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis */
/* The screen, in Tessera's 1-bit look: its 120 x 120 grid of 2 x 2 px cells, one 5x7 face, flat inks on black (or paper), fills
 * (solid, striped, dotted) in place of shades. The inks are Tessera's, MOSAIC at power-on, a part each: the break yellow, the bass
 * hot pink, the pad blue, MIDI and crow green; the value being turned in ACCENT.
 *
 * CHOP and BSTEP are rings, their four knobs in the corners. CHOP: the break's 16 slices as they were recorded, each its
 * loudness (a kick solid, a snare striped, a hat dotted); the head jumps as the chop plays them; the chop inside, the
 * bass outside. BSTEP: a bar of the bass a turn, the place being edited under the head at the top, as Soft Wax's record (it turns clockwise, with STEP and playing, so what comes next is to the left);
 * the break's kicks and snares round the outside, to place notes by. Every other page is Tessera's: four dials over a
 * picture, here the two bars as they play: the chop, the bass, the pad. */
#define C_N 120
/* the looks, Tessera's (tools/gen_ui_palettes.py): four sets of inks, a part each, and six of one ink; each on black (NIGHT)
 * or in its paper inks (DAY). In the order break, bass, pad, MIDI and crow; then ACCENT, in one ink that ink. A dim is worked
 * out, two thirds of the way from the ground. SAVE + GLO: NIGHT or DAY, SAVE + OCT+: the inks, as on Reel. */
static const char *const LOOK_NAME[2][LOOKS] = {{"MOSAIC", "SUNSET", "OCEAN", "NEON", "YELLOW", "WHITE", "GREEN", "BLUE", "PINK", "LILAC"},
    {"MOSAIC", "SUNSET", "OCEAN", "NEON", "YELLOW", "BLACK", "GREEN", "BLUE", "PINK", "LILAC"}};   /* (WHITE on paper is BLACK, as Tessera's) */
static const uint32_t LOOK[2][LOOKS][5] = {
    {{0xFFD020u, 0xFF58B0u, 0x88C0FFu, 0x60FF80u, 0xF0F0F0u}, {0xFF9028u, 0xFF58B0u, 0xC096FFu, 0xFFD020u, 0xF0F0F0u},
     {0x88C0FFu, 0xC096FFu, 0x40E0D0u, 0x60FF80u, 0xF0F0F0u}, {0x00E6FFu, 0xFF5AE6u, 0xB4FF00u, 0xFF8C00u, 0xF0F0F0u},
     {0xFFD020u}, {0xF0F0F0u}, {0x60FF80u}, {0x88C0FFu}, {0xFF58B0u}, {0xC096FFu}},
    {{0x643C08u, 0x8C102Eu, 0x1E328Cu, 0x105422u, 0x222222u}, {0x643C08u, 0x8C102Eu, 0x642882u, 0x222222u, 0x222222u},
     {0x1E328Cu, 0x642882u, 0x005054u, 0x105422u, 0x222222u}, {0x005054u, 0x642882u, 0x105422u, 0x643C08u, 0x222222u},
     {0x643C08u}, {0x000000u}, {0x105422u}, {0x1E328Cu}, {0x8C102Eu}, {0x642882u}}};
static uint16_t c_inks[10], c_ground;                   /* each part's ink and its dim, ACCENT's; the ground: in the canvas's byte order */
static uint16_t look_565(uint32_t c) { return (uint16_t)RGB(c >> 16 & 255u, c >> 8 & 255u, c & 255u); }
static uint32_t look_dim(uint32_t c, uint32_t g)
{
    uint32_t i, o = 0;
    for (i = 0; i < 24u; i += 8u) o |= ((c >> i & 255u) * 2u + (g >> i & 255u)) / 3u << i;
    return o;
}
static void look_set(void)
{
    const uint32_t g = rn_day ? 0xECE8DCu : 0u, *k = LOOK[rn_day][rn_look];
    uint32_t i;
    for (i = 0; i < 5u; i++) {
        const uint32_t c = rn_look < 4u ? k[i] : k[0];
        const uint16_t a = look_565(c), d = look_565(look_dim(c, g));
        c_inks[2u * i] = (uint16_t)(a >> 8 | a << 8); c_inks[2u * i + 1u] = (uint16_t)(d >> 8 | d << 8);
        if (!i) ux.theme = ux.text = ux.ink = a;
    }
    ux.bg = look_565(g); c_ground = (uint16_t)(ux.bg >> 8 | ux.bg << 8);
}
#define INK_BRK c_inks[0]
#define DIM_BRK c_inks[1]
#define INK_BASS c_inks[2]
#define DIM_BASS c_inks[3]
#define INK_PAD c_inks[4]
#define DIM_PAD c_inks[5]
#define INK_OUT c_inks[6]
#define DIM_OUT c_inks[7]
#define C_HOT c_inks[8]
static int32_t c_oy;                                    /* the half drawn: 0 or 60, cells */
static uint16_t c_ink, c_dim;
static struct { uint32_t step, head, ph, play, hx; } c_at;   /* where it plays, taken as the top half is drawn: both halves the same moment */
static uint8_t c_mark; static uint32_t c_mark_ms;       /* the knob turned + 1, and when */

static void c_px(int32_t x, int32_t y, uint16_t c)
{
    uint16_t *p;
    y -= c_oy;
    if ((uint32_t)x >= C_N || (uint32_t)y >= 60u) return;
    p = cv_px + (y * 2) * cv_w + x * 2;
    p[0] = p[1] = p[cv_w] = p[cv_w + 1] = c;
}
static void c_box(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c) { int32_t i, j; for (j = y; j < y + h; j++) for (i = x; i < x + w; i++) c_px(i, j, c); }
static void c_frame(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c) { c_box(x, y, w, 1, c); c_box(x, y + h - 1, w, 1, c); c_box(x, y, 1, h, c); c_box(x + w - 1, y, 1, h, c); }
static int32_t c_tw(const char *s) { int32_t n = (int32_t)str_len(s); return n ? 6 * n - 1 : 0; }
static void c_text(int32_t x, int32_t y, const char *s, int32_t k, uint16_t c)   /* k: cells a font pixel */
{
    int32_t r, b;
    for (; *s; s++, x += 6 * k) {
        uint32_t ch = (uint8_t)*s;
        if (ch < 32u || ch > 122u) ch = '?';
        for (r = 0; r < 7; r++) for (b = 0; b < 5; b++) if (MO_FONT[ch - 32u][r] & (16u >> b)) c_box(x + b * k, y + r * k, k, k, c);
    }
}
static int c_vowel(char c) { return c == 'A' || c == 'E' || c == 'I' || c == 'O' || c == 'U'; }
static void c_fit(char *d, uint32_t m)                  /* past m letters: its vowels out from the end, then cut (as Tessera's mo_fit: nothing squeezed) */
{
    uint32_t n = str_len(d), i, j;
    for (i = n; n > m && i-- > 1u;) if (c_vowel(d[i])) { for (j = i; j < n; j++) d[j] = d[j + 1u]; n--; }
    if (n > m) d[m] = 0;
}
static void c_mid(int32_t cx, int32_t y, const char *s, uint16_t c) { char b[16]; str_cpy(b, s, sizeof b); c_fit(b, 5); c_text(cx - c_tw(b) / 2, y, b, 1, c); }
static void c_tag(int32_t x, int32_t y, const char *s, uint16_t c) { c_box(x - 1, y - 1, c_tw(s) + 2, 9, c); c_text(x, y, s, 1, c_ground); }
static int c_fill(uint32_t cls, int32_t x, int32_t y) { return cls == 0u || (cls == 1u ? (y & 1) : ((x + y) & 1) == 0 && (y & 1)); }   /* a kick solid, a snare striped, a hat dotted */

/* ---- the polar table: each cell of an eighth of a disc, its angle off the axis (0 .. 128: 45 degrees) and its distance in
 * quarter cells, worked out once ---- */
static uint16_t c_pol[1653];
static void c_init(void)
{
    int32_t lo, hi;
    for (hi = 0; hi <= 56; hi++) for (lo = 0; lo <= hi; lo++) {
        float d = fm_sqrtf((float)(hi * hi + lo * lo)), t = hi ? (float)lo / (float)hi : 0.0f;
        float a = t * (0.9998660f + t * t * (-0.3302995f + t * t * (0.1801410f - t * t * (0.0851590f - t * t * 0.0208351f))));   /* atan, 0 .. 1 */
        uint32_t ai = (uint32_t)(a * (256.0f / 1.5707963f) + 0.5f), di = (uint32_t)(4.0f * d + 0.5f);
        c_pol[hi * (hi + 1) / 2 + lo] = (uint16_t)((ai > 128u ? 128u : ai) | (di > 255u ? 255u : di) << 8);
    }
}
#define R_X 60
#define R_Y 60
static int32_t c_polar(int32_t dx, int32_t dy, int32_t *d4)   /* a cell's angle, clockwise from the top, 1024 a turn */
{
    const int32_t ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy, hi = ax > ay ? ax : ay, lo = ax > ay ? ay : ax;
    const uint32_t w = c_pol[hi * (hi + 1) / 2 + lo];
    int32_t a = (int32_t)(w & 255u);
    *d4 = (int32_t)(w >> 8);
    if (ax > ay) a = 256 - a;
    if (dy > 0) a = 512 - a;
    return dx < 0 ? (1024 - a) & 1023 : a;
}

/* ---- a knob, as Tessera draws it: an amount is a dial, its value under it; a choice its word in a box, no dial. The one
 * turning in ACCENT: the value inverted (a box filled), never the name ---- */
static int kn_list(uint32_t k)                          /* a choice, not an amount */
{
    return k == K_SWBRK || k == K_EDIT || k == K_BITS || k == K_RATE || k == K_HALF || k == K_KEY || k == K_MOVE || k == K_LINE || k == K_PHRS || k == K_CHORD || k == K_KY || k == K_KFOL || (k >= K_HOLD && k <= K_KEYB) || (k >= K_BUILD && k <= K_BGAP) || (k >= K_MMAT && k <= K_FDIN) || k == K_PSOUND || k == K_BSND || (k >= K_PROG && k <= K_RRATE) || k == K_PGAT || k == K_PNOTES || k == K_POCT || k == K_PPLAY || k == K_PRATE || k == K_PSBARS || k == K_PEBAR || k == K_PFBAR || (k >= K_MP_KIT && k <= K_LN_HCH) || (k >= K_WHEN && k <= K_SONG) ||
           (k >= K_MO_CLOCK && k <= K_CW_WS) || k == K_BT + 3u;
}
static uint32_t kn_ratio(uint32_t k)                    /* how far round its dial is, 0 .. 1000 */
{
    uint32_t v = kn[k], m = KN[k].max;
    if (k == K_BLND) v = (uint32_t)pf_place(), m = 20u;
    else if (k == K_BT) v = bt_pos, m = bt_n() - 1u;
    else if (k == K_BT + 1u) v = RN.bt_note[bt_pos], m = BT_TOP;
    else if (k == K_BT + 2u) v = (RN.bt_note[bt_pos] ? RN.bt_len[bt_pos] : bt_l) - 1u, m = 15u;
    return m ? (v > m ? m : v) * 1000u / m : 0u;
}
static void c_dial(int32_t cx, int32_t cy, uint32_t v, uint16_t c)   /* v 0 .. 1000: 270 degrees from the lower left; the pointer meets the ring */
{
    const float t = ((float)v * 0.001f - 0.5f) * 4.712389f, s = fm_sinf(t), k = fm_cosf(t);
    int32_t x, y;
    for (y = -7; y <= 7; y++) for (x = -7; x <= 7; x++) { const int32_t q = 4 * (x * x + y * y); if (q > 169 && q < 225) c_px(cx + x, cy + y, c); }
    for (y = 0; y <= 7; y++) { const float r = y == 7 ? 6.6f : (float)y; c_px((int32_t)((float)cx + 0.5f + r * s), (int32_t)((float)cy + 0.5f - r * k), c); }
}

/* ---- the corners: a ring page's four knobs, a dial (or a box) and its name, as Reel's deck; an amount's value beside its
 * dial while it turns ---- */
static void ring_corners(void)
{
    char b[16];
    uint32_t i;
    for (i = 0; i < 4u; i++) {
        const uint32_t k = page_knob(i);
        const char *nm = kn_name(k);
        const int on = c_mark == i + 1u, right = (int)(i & 1u), low = i > 1u;
        const uint16_t c = on ? C_HOT : c_ink;
        const int32_t cx = right ? 112 : 7, cy = low ? 104 : 16;
        int32_t w;
        kn_text(k, b); c_fit(b, 5);
        w = c_tw(b);
        c_text(right ? C_N - c_tw(nm) : 0, low ? 113 : 0, nm, 1, c);
        if (kn_list(k)) {
            const int32_t bw = w + 4 < 27 ? 27 : w + 4, x = right ? C_N - bw : 0, y = low ? 101 : 9;
            c_box(x - 1, y - 1, bw + 2, 13, c_ground);
            if (on) c_box(x, y, bw, 11, C_HOT); else c_frame(x, y, bw, 11, c);
            c_text(x + (bw - w) / 2, y + 2, b, 1, on ? c_ground : c);
            continue;
        }
        c_dial(cx, cy, kn_ratio(k), c);
        if (on) { const int32_t x = right ? cx - 9 - w : cx + 10; c_box(x - 2, cy - 5, w + 4, 11, c_ground); c_tag(x, cy - 3, b, C_HOT); }
    }
}
static void page_place(char *b)                         /* 2/4: this page of its button's; one alone says nothing */
{
    const uint32_t g = page_group();
    *b = 0;
    if (PGB[g].n < 2u) return;
    num(b, rn_page - PGB[g].first + 1); b += str_len(b); *b++ = '/'; num(b, PGB[g].n);
}
static void c_arrow(int32_t x, int32_t y, int right, uint16_t c) { int32_t i; for (i = 0; i < 3; i++) c_box(x + (right ? i : 2 - i), y + i, 1, 5 - 2 * i, c); }   /* 3 x 5: more pages that way */
static void ring_place(void)                            /* a ring page has no header or foot: its place at the bottom, between the corners */
{
    char b[8];
    const uint32_t g = page_group();
    int32_t w;
    page_place(b); w = c_tw(b);
    c_text(R_X - w / 2, 113, b, 1, c_dim);
    if (rn_page > PGB[g].first) c_arrow(R_X - w / 2 - 6, 114, 0, c_ink);
    if (rn_page + 1u < (uint32_t)PGB[g].first + PGB[g].n) c_arrow(R_X - w / 2 + w + 3, 114, 1, c_ink);
}
static void c_foot(void)                                /* this button's pages, the one shown inverted; those that don't fit, an arrow that way */
{
    const uint32_t g = page_group(), n = PGB[g].n, at = rn_page - PGB[g].first;
    const char *const *t = TAB_NAME + PGB[g].first;
    uint32_t i, a = 0, z;
    int32_t x, w = -5;
    c_box(0, 109, C_N, 1, c_ink);
    for (i = 0; i < n; i++) w += c_tw(t[i]) + 5;
    z = n;
    if (w > 116) for (;; a++) {                         /* the first run of tabs that holds this page, 5 cells kept each side for the arrows */
        for (z = a, w = -5; z < n && w + 5 + c_tw(t[z]) <= 106; z++) w += c_tw(t[z]) + 5;
        if (at < z || a + 1u >= n) break;
    }
    x = z - a < n ? 7 : 2;
    if (a) c_arrow(1, 113, 0, c_ink);
    if (z < n) c_arrow(116, 113, 1, c_ink);
    for (i = a; i < z; i++) { if (i == at) c_tag(x, 112, t[i], c_ink); else c_text(x, 112, t[i], 1, c_dim); x += c_tw(t[i]) + 5; }
}
static void ring_middle(const char *top, const char *big, const char *foot, uint16_t c, uint16_t d)
{
    const char *w = rn_said && fm1_ms - rn_said_ms < 1100u ? rn_said : 0;
    int32_t n = (int32_t)str_len(big);
    c_mid(R_X, 44, top, d);
    if (w) { char v[16]; str_cpy(v, w, sizeof v); c_fit(v, 6); c_text(R_X - c_tw(v) / 2, 57, v, 1, C_HOT); } else c_text(R_X + 1 - 6 * n, 53, big, 2, c);
    c_mid(R_X, 70, foot, d);
}

/* ---- CHOP ---- */
static void draw_chop(void)
{
    const uint32_t head = c_at.head, play = c_at.play, hp = c_at.ph;
    char b[8], f[8];
    int32_t x, y;
    for (y = c_oy; y < c_oy + 60; y++) {
        const int32_t dy = y - R_Y;
        if (dy < -54 || dy > 54) continue;
        for (x = R_X - 54; x <= R_X + 54; x++) {
            int32_t d, a = c_polar(x - R_X, dy, &d);
            const uint32_t sl = (uint32_t)a >> 6, in = (uint32_t)a & 63u;
            if (d < 21 * 4 || d > 52 * 4) continue;
            const int here = head < BRK_ALL && head % BRK_SLICES == sl;
            const uint32_t bk = here ? head / BRK_SLICES : RN.plan[sl].slice / BRK_SLICES, at = bk * BRK_SLICES + sl;   /* (each place as the break that plays there has it) */
            if (d >= 28 * 4 && d < 49 * 4) {             /* the slices */
                const uint32_t bar = in * BRK_BARS_A_SLICE >> 6;
                const int32_t top = 32 * 4 + 16 * 4 * rinse_ring(at)[bar] / 255;
                if (in < 4u || in >= 60u) continue;      /* (a gap between slices) */
                if (here) { const int now = play && (hp >> 2) + 4u >= in && (hp >> 2) < in + 4u; if (d < top || now) c_px(x, y, now ? C_HOT : INK_BRK); }
                else if (d < top && (d < 29 * 4 + 2 || d >= top - 4 || c_fill(RN.cls[at], x, y))) c_px(x, y, RN.keys >> sl & 1u ? INK_BRK : DIM_BRK);
            } else if (d < 26 * 4 && d >= 22 * 4) {     /* the chop: a step as it was (thin), another slice (thick), a roll (cut up), left out (nothing) */
                const RnStep *s = rinse_step(&RN, sl);
                const int now = play && sl == c_at.step;
                if (s->gap || in < 6u || in >= 58u) continue;
                if (s->rolls > 1u && ((in - 6u) * s->rolls * 2u / 52u & 1u)) continue;
                if (now || s->slice % BRK_SLICES != sl ? 1 : d < 23 * 4 + 2) c_px(x, y, now ? C_HOT : INK_BRK);
            } else if (d >= 26 * 4 && d < 28 * 4) {     /* which break: A nothing, B a dot, C two */
                if (bk == 1u ? in >= 27u && in < 37u : bk == 2u && ((in >= 16u && in < 26u) || (in >= 38u && in < 48u))) c_px(x, y, INK_BRK);
            } else if (d >= 50 * 4 && d < 52 * 4 && RN.line != LINE_STEPS && kn[K_BASS]) {   /* the bass: its notes, each to the next or fading */
                uint32_t i = sl, n = 0;
                while (RN.bline[i].deg == RN_REST && n < 15u) i = (i + 15u) % 16u, n++;
                if (RN.bline[i].deg != RN_REST && n < 6u && !(n == 0u && in < 6u) && (n < 2u || ((x + y) & 1))) c_px(x, y, INK_BASS);
            }
        }
    }
    if (head < BRK_ALL) { b[0] = (char)('A' + head / BRK_SLICES); num(b + (head >= BRK_SLICES), (int32_t)(head % BRK_SLICES) + 1); } else str_cpy(b, "-", 2);
    num(f, (int32_t)(rn_cpu_q8 * 100u >> 8)); str_cpy(f + str_len(f), "%", 2);
    ring_middle("CHOP", b, f, INK_BRK, DIM_BRK);
    ring_corners();
    if (c_oy) ring_place();
}

#if RN_STRIPS
/* ---- the strips: CHOP and BSTEP for a screen too low for a ring (Andamento's two 128 x 64, Theo 2026-12-29: design A).
 * Each is an ordinary page: the header and the four knobs as dials over the encoders, the picture in rows 52 .. 107,
 * left to right where the ring went round ---- */
static char c_strip_top[8];                             /* BSTEP's place, for the header */
static void strip_head(void)                            /* the header's middle: CHOP the slice playing and the load, BSTEP the place */
{
    char b[8], f[8];
    const uint32_t head = c_at.head;
    if (rn_page == PG_BSTEP) { c_text(60, 1, c_strip_top, 1, c_ink); return; }
    if (rn_page != PG_CHOP) return;
    if (head < BRK_ALL) { b[0] = (char)('A' + head / BRK_SLICES); num(b + 1, (int32_t)(head % BRK_SLICES) + 1); } else str_cpy(b, "-", 2);
    num(f, (int32_t)(rn_cpu_q8 * 100u >> 8)); str_cpy(f + str_len(f), "%", 2);
    c_text(52, 1, b, 1, c_ink); c_text(73, 1, f, 1, c_dim);
}
/* CHOP: the break's 16 slices as they were recorded, 7 cells each, its six bars of loudness a column each (a kick solid, a
 * snare striped, a hat dotted); the slice playing bright, where in it in ACCENT. Over them the bass, under them which
 * break (B a dot, C two), the chop (a step as it was thin, another slice thick, a roll cut up, left out nothing) */
static void strip_chop(void)
{
    const uint32_t head = c_at.head, play = c_at.play, hp = c_at.ph;
    uint32_t sl, b;
    int32_t x, y;
    for (sl = 0; sl < BRK_SLICES; sl++) {
        const int32_t x0 = 4 + 7 * (int32_t)sl;
        const int here = head < BRK_ALL && head % BRK_SLICES == sl;
        const uint32_t bk = here ? head / BRK_SLICES : RN.plan[sl].slice / BRK_SLICES, at = bk * BRK_SLICES + sl;
        const RnStep *s = &RN.plan[sl];
        const int now = play && sl == c_at.step;
        for (b = 0; b < BRK_BARS_A_SLICE; b++) {        /* the slice */
            const int32_t top = 95 - 6 - 32 * rinse_ring(at)[b] / 255;
            const int hot = here && play && (hp * BRK_BARS_A_SLICE >> 8) == b;
            x = x0 + (int32_t)b;
            for (y = top; y <= 95; y++)
                if (here) c_px(x, y, hot ? C_HOT : INK_BRK);
                else if (y >= 94 || y <= top + 1 || c_fill(RN.cls[at], x, y)) c_px(x, y, RN.keys >> sl & 1u ? INK_BRK : DIM_BRK);
        }
        if (bk == 1u) c_box(x0 + 2, 98, 2, 2, INK_BRK);  /* which break */
        else if (bk == 2u) { c_box(x0, 98, 2, 2, INK_BRK); c_box(x0 + 4, 98, 2, 2, INK_BRK); }
        if (!s->gap)                                    /* the chop */
            for (x = 0; x < 6; x++) {
                const int thick = now || s->slice % BRK_SLICES != sl;
                if (s->rolls > 1u && ((uint32_t)x * s->rolls * 2u / 6u & 1u)) continue;
                c_box(x0 + x, thick ? 102 : 104, 1, thick ? 5 : 2, now ? C_HOT : thick ? INK_BRK : DIM_BRK);
            }
        if (RN.line != LINE_STEPS && kn[K_BASS]) {      /* the bass: its notes, each to the next or fading */
            uint32_t i = sl, n = 0;
            while (RN.bline[i].deg == RN_REST && n < 15u) i = (i + 15u) % 16u, n++;
            if (RN.bline[i].deg != RN_REST && n < 6u)
                for (x = n ? x0 - 1 : x0; x < x0 + 6; x++) if (n < 2u || (x & 1)) { c_px(x, 52, INK_BASS); if (n < 2u) c_px(x, 53, INK_BASS); }
        }
    }
}
/* BSTEP: the bar as a roll, a 32nd 3.5 cells: the break's hits at the top (an eighth a piece: a kick solid, a snare its
 * two edges, a hat dotted), the notes (higher up the higher, an accent thicker, a slide a line from the one before),
 * the 16ths at the foot. Still, the place being edited a dotted column under a head; playing, a line goes across */
typedef struct { int16_t at, len; uint8_t r; uint8_t from, feel, live; } StNote;
static void steps_strip(const StNote *nt, uint32_t n, uint32_t bar, uint32_t rot, int still, int made)
{
    uint32_t i, e;
    int32_t x, y;
    for (e = 0; e < 8u; e++) {                          /* the break as chopped */
        const RnStep *s = &RN.plan[(bar & 1u) * 8u + e];
        const uint32_t cls = RN.cls[s->slice];
        const int32_t x0 = 4 + 14 * (int32_t)e;
        if (s->gap) continue;
        for (x = 1; x < 13; x++) {
            if (s->rolls > 1u && ((uint32_t)(x - 1) * s->rolls * 2u / 12u & 1u)) continue;
            if (cls == 0u) c_box(x0 + x, 52, 1, 4, INK_BRK);
            else if (cls == 1u) { c_px(x0 + x, 52, INK_BRK); c_px(x0 + x, 55, INK_BRK); }
            else if (x & 2) c_px(x0 + x, 53, DIM_BRK);
        }
    }
    for (i = 0; i < 16u; i++) c_box(5 + 7 * (int32_t)i, i % 4u ? 106 : 104, 2, i ? (i % 4u ? 1 : 3) : 4, i % 4u ? DIM_BASS : INK_BASS);   /* the 16ths */
    for (i = 0; i < n; i++) {                           /* the notes: r 24 .. 40, rows 99 .. 59 */
        const StNote *t = &nt[i];
        const int32_t x0 = 4 + t->at * 112 / 1024, x1 = 4 + (t->at + t->len) * 112 / 1024, yy = 99 - ((int32_t)t->r - 24) * 40 / 16;
        const int32_t th = t->feel & BF_ACCENT ? 3 : 2;
        const uint16_t c = t->live ? C_HOT : made ? DIM_BASS : INK_BASS;
        c_box(x0, yy - th / 2, x1 - x0 > 1 ? x1 - x0 : 1, th, c);
        c_box(x0, yy - 2, 1, 5, c);                     /* (where it starts) */
        if (t->feel & BF_SLIDE && t->from != t->r) {    /* a slide: from the note before */
            const int32_t y0 = 99 - ((int32_t)t->from - 24) * 40 / 16;
            c_box(x0, y0 < yy ? y0 : yy, 1, (y0 < yy ? yy - y0 : y0 - yy) + 1, c);
        }
    }
    if (still) {                                        /* the place being edited */
        x = 4 + (int32_t)(rot >> 5) * 7 / 2;
        for (y = 60; y < 102; y += 2) c_box(x, y, 2, 1, C_HOT);
        for (i = 0; i < 3u; i++) c_box(x - 2 + (int32_t)i, 56 + (int32_t)i, 6 - 2 * (int32_t)i, 1, C_HOT);
    } else if (RN.play) {
        x = 4 + (int32_t)(rot * 112u / 1024u);
        for (y = 57; y < 102; y++) c_px(x, y, C_HOT);
    }
}
#endif

/* ---- BSTEP ---- */
static void draw_steps(void)
{
#if RN_STRIPS
    static StNote nt[BT_BAR];                           /* (the same, named for the strip) */
#else
    static struct { int16_t at, len; uint8_t r; uint8_t from, feel, live; } nt[BT_BAR];   /* the bar's notes: angle, length, their ring */
#endif
    static uint32_t bar, rot, n;
    static char big[8], top[8], foot[8];
    static uint8_t gv[BT_BAR], gl[BT_BAR], gf[BT_BAR], made;   /* the bar's notes: the steps, or while LINE makes them, the made line (dim) */
    const int still = bt_still();
    int32_t x, y;
    uint32_t i;
    if (!c_oy) {                                        /* (the top half is drawn first: the lower one the same moment) */
        uint32_t fr = 0, at = still ? bt_pos : rinse_place(&RN, &fr), lo = BT_TOP, hi = 1, prev = 0, v = 0;
        made = RN.line != LINE_STEPS && !(still && RN.play);
        if (made && RN.play) at = at % BT_BAR + (RN.step >> 3) * BT_BAR;
        bar = at / BT_BAR; rot = (at % BT_BAR) * 32u + (fr >> 3);
        for (i = 0; i < BT_BAR; i++) {
            const uint32_t p = (bar * BT_BAR + i) % BT_MAX, j = (bar & 1u) * 8u + i / 4u;
            gv[i] = made ? 0u : RN.bt_note[p]; gl[i] = RN.bt_len[p]; gf[i] = RN.bt_feel[p];
            if (made && !(i & 3u) && RN.bline[j].deg != RN_REST) {
                uint32_t e = j + 1u;
                while (e < (bar & 1u) * 8u + 8u && RN.bline[e].deg == RN_REST) e++;
                gv[i] = (uint8_t)(BT_ROOT + rinse_note(&RN, rinse_bass_root(&RN) + RN.bline[j].deg, 1) - rinse_note(&RN, rinse_bass_root(&RN), 1)); gl[i] = (uint8_t)(2u * (e - j)); gf[i] = RN.bline[j].slide ? BF_SLIDE : 0u;
            }
            if (gv[i]) { if (gv[i] < lo) lo = gv[i]; if (gv[i] > hi) hi = gv[i]; }
        }
        for (i = 0; i < RN.phrase * BT_BAR && !made; i++) if (RN.bt_note[i]) { if (RN.bt_note[i] < lo) lo = RN.bt_note[i]; if (RN.bt_note[i] > hi) hi = RN.bt_note[i]; }
        if (lo > hi) lo = hi = BT_ROOT;
        while (hi - lo < 12u) { if (hi < BT_TOP) hi++; if (hi - lo < 12u && lo > 1u) lo--; }   /* (an octave at the least) */
        for (i = 0, n = 0; i < BT_BAR; i++) {
            v = gv[i];
            if (!v) continue;
            nt[n].at = (int16_t)(i * 32u); nt[n].len = (int16_t)(gl[i] * 64u - 8u > 1000u ? 1000u : gl[i] * 64u - 8u);
            nt[n].r = (uint8_t)(24u + (16u * (v - lo) + (hi - lo) / 2u) / (hi - lo)); nt[n].feel = gf[i];
            nt[n].from = (uint8_t)(prev ? prev : nt[n].r); prev = nt[n].r;
            nt[n].live = (uint8_t)(!still && rot >= i * 32u && rot < i * 32u + (uint32_t)nt[n].len);
            n++;
        }
        for (i = 0; i < n; i++) if ((int32_t)i + 1 < (int32_t)n && nt[i].at + nt[i].len > nt[i + 1].at) { nt[i].len = (int16_t)(nt[i + 1].at - nt[i].at - 4); if (rot >= (uint32_t)nt[i + 1].at) nt[i].live = 0; }   /* (one voice: the next note ends it) */
        num(top, (int32_t)bar + 1); str_cpy(top + str_len(top), ":", 2); num(top + str_len(top), (int32_t)(at % BT_BAR) / 2 + 1);
        if (still && at & 1u) str_cpy(top + str_len(top), "+", 2);
        v = still ? RN.bt_note[at] : 0;
        for (i = 0; i < n && !still; i++) if (nt[i].live) v = gv[(uint32_t)nt[i].at / 32u];
        if (v) { int m = rinse_step_note(&RN, v); if (m < 0) m = 0; str_cpy(big, KEY_NAME[m % 12], 4); if (str_len(big) < 2u || m >= 12) num(big + str_len(big), m / 12 - 1); } else str_cpy(big, "-", 2);
        num(foot, (int32_t)bar + 1); str_cpy(foot + str_len(foot), "/", 2); num(foot + str_len(foot), made ? 2 : RN.phrase);
        if (made) str_cpy(foot, LINE_NAME[kn[K_LINE]], 6);
    }
#if RN_STRIPS
    if (!c_oy) str_cpy(c_strip_top, top, sizeof c_strip_top);
    steps_strip(nt, n, bar, rot, still, made);
    return;
#endif
    for (y = c_oy; y < c_oy + 60; y++) {
        const int32_t dy = y - R_Y;
        if (dy < -54 || dy > 54) continue;
        for (x = R_X - 54; x <= R_X + 54; x++) {
            int32_t d, a = c_polar(x - R_X, dy, &d), u = ((int32_t)rot - a) & 1023, off = a > 512 ? 1024 - a : a;
            if (d < 21 * 4 || d >= 53 * 4) continue;
            if (d >= 48 * 4) {                          /* the break as chopped, an eighth a piece */
                const RnStep *s = &RN.plan[(bar & 1u) * 8u + ((uint32_t)u >> 7)];
                const uint32_t in = (uint32_t)u & 127u, cls = RN.cls[s->slice];
                if (s->gap || in < 5u || in >= 122u || (s->rolls > 1u && (in * s->rolls * 2u >> 7 & 1u))) continue;
                if (cls == 0u || (cls == 1u ? d < 49 * 4 || d >= 52 * 4 : d < 49 * 4 && (in & 8u))) c_px(x, y, INK_BRK);
                continue;
            }
            if (d >= 44 * 4) {                          /* the 16ths: a dot, a beat a bar, the bar's first a block */
                const int32_t q = (u + 32) & 63, w = q > 32 ? q - 32 : 32 - q, st = ((u + 32) >> 6) & 15;
                if (w * d < (st ? 450 : 1200) && (st % 4 == 0 || (d >= 45 * 4 && d < 46 * 4 + 2))) c_px(x, y, st % 4 ? DIM_BASS : INK_BASS);
                continue;
            }
            if (d < 23 * 4) continue;
            for (i = 0; i < n; i++) {                   /* the notes: an arc each, higher further out */
                const int32_t e = (u - nt[i].at) & 1023, t = d - 4 * nt[i].r, r4 = 4 * nt[i].from;
                const int32_t half = nt[i].feel & BF_ACCENT ? 9 : 5;
                int on = e < nt[i].len && t >= -half && t <= half;
                if (!on && nt[i].feel & BF_SLIDE && e < 9 && d >= (r4 < 4 * nt[i].r ? r4 : 4 * nt[i].r) && d <= (r4 < 4 * nt[i].r ? 4 * nt[i].r : r4)) on = 1;   /* a slide: a line from the note before */
                if (on) { c_px(x, y, nt[i].live ? C_HOT : made ? DIM_BASS : INK_BASS); break; }
            }
            if (i == n && still && off * d >= 32 * 4 * 42 && off < 40 && off * d < 32 * 4 * 42 + 700) c_px(x, y, C_HOT);   /* the place under the head */
            else if (i == n && !still && off * d < 330 && (d >> 2 & 1)) c_px(x, y, DIM_BASS);
        }
    }
    {   /* the head */
        int32_t k;
        for (k = 0; k < 4; k++) c_box(R_X - 3 + k, 1 + k, 7 - 2 * k, 1, C_HOT);
        if (still) c_box(R_X - 3, 16, 7, 1, C_HOT);
    }
    ring_middle(top, big, foot, still && RN.bt_note[bt_pos] ? C_HOT : INK_BASS, DIM_BASS);
    ring_corners();
    if (c_oy) ring_place();
}

/* ---- the other pages: dials over the two bars ---- */
static void draw_kit(int32_t hx)                        /* the DRUMS: three lanes of the two bars' 16ths, kick, snare and hats, a hit as tall as it is hard */
{
    uint32_t i, ln;
    int32_t x, y;
    for (ln = 0; ln < 3u; ln++) {
        const int32_t base = 87 + 10 * (int32_t)ln;
        const uint32_t on = kn[K_KIT] && kn[ln == 0u ? K_KKICK : ln == 1u ? K_KSNR : K_KHATS], under = ln == 0u ? RN.kit_fol != KIT_MAP_ALL : ln == 1u && RN.kit_fol == KIT_ALL;
        for (i = 0; i < 32u; i++) {
            const int32_t x0 = 4 + (int32_t)(i * 7u / 2u);
            uint32_t v = under ? 0u : kit_step(&RN, ln, i);
            if (under && !(i & 1u)) { const RnStep *s = &RN.plan[i / 2u]; if (!s->gap && !s->rev && RN.cls[s->slice] == ln) v = 90; }
            if (!v) { if (!(i & 3u)) c_px(x0, base, DIM_BRK); continue; }
            for (y = base - (int32_t)(v * 7u / 100u); y <= base; y++) for (x = x0; x < x0 + 3; x++) c_px(x, y, !on ? DIM_BRK : c_at.play && hx >= x0 && hx < x0 + 4 ? C_HOT : INK_BRK);
        }
    }
}
static void draw_scenes(void)                           /* SCENES: the eight, as on the keys' first eight; in each, its break, drums, bass and pad as bars; the one playing solid at the top, the next blinking */
{
    static const uint8_t LV[4] = {K_BREAK, K_KIT, K_BASS, K_PAD};
    uint32_t i, j;
    if (sc_asking()) {                                  /* another firmware's presets are there */
        static const char *const Q[4] = {0, "SAVED HERE TOO.", "SAME KEY AGAIN:", "RINSE REPLACES IT"};
        for (i = 0; i < 4u; i++) { const char *t = i ? Q[i] : sc_whose; c_text(60 - c_tw(t) / 2, 56 + 12 * (int32_t)i, t, 1, i ? c_ink : C_HOT); }
        return;
    }
    for (i = 0; i < SC_N; i++) {
        const int32_t x = 2 + 29 * (int32_t)(i & 3u), y = 53 + 28 * (int32_t)(i >> 2);
        const uint8_t *s = sc_slot(i), *v = s + SC_KN;
        const int now = sc_now == i + 1u, next = sc_q == i + 1u;
        char b[2] = {(char)('1' + i), 0};
        if (!sc_has(i)) { c_px(x, y, c_dim); c_px(x + 26, y, c_dim); c_px(x, y + 25, c_dim); c_px(x + 26, y + 25, c_dim); c_text(x + 11, y + 10, b, 1, c_dim); continue; }
        if (next ? (fm1_ms >> 8 & 1u) : 1u) c_frame(x, y, 27, 26, next ? C_HOT : now ? c_ink : c_dim);
        if (now) { c_box(x, y, 27, 10, c_ink); c_text(x + 3, y + 2, b, 1, c_ground); } else c_text(x + 3, y + 2, b, 1, next ? C_HOT : c_ink);
        for (j = 0; j < 4u; j++) {
            const uint16_t c = j < 2u ? INK_BRK : j == 2u ? INK_BASS : INK_PAD;
            const int32_t h = (j == 0u && s[2] & 1u) || (j == 2u && s[2] & 2u) ? 0 : (v[LV[j]] * 11 + 10) / 20;
            c_box(x + 3 + 6 * (int32_t)j, y + 23 - h, 4, h + 1, c);
        }
    }
}
static void draw_song(void)                             /* SONG: its sixteen rows, two lines of eight; in each the scene over its bars; the row playing solid, filling as its bars go by; ROW's framed */
{
    const uint32_t n = sg_len();
    uint32_t i;
    for (i = 0; i < SG_ROWS; i++) {
        const int32_t x = 2 + (int32_t)(i & 7u) * 29 / 2, y = 53 + 28 * (int32_t)(i >> 3);
        const int now = RN.play && kn[K_SONG] && sg_now == i, next = RN.play && sg_ask == i + 1u && (fm1_ms >> 8 & 1u);
        const uint32_t s = sg_row[i] & 15u;
        const uint16_t c = s && !sc_has(s - 1u) ? c_dim : c_ink;   /* (an empty scene: passed over) */
        char b[4];
        int32_t w;
        if (i == sg_at || next) c_frame(x, y, 14, 26, C_HOT);
        if (i >= n) { if (i == n) { c_box(x + 5, y + 10, 4, 4, c_dim); } else c_px(x + 6, y + 12, c_dim); continue; }
        if (now) {
            const uint32_t t = sg_bars(i), g = RN.bars > t ? t : RN.bars;
            c_box(x + 2, y + 2, 10, 10, c_ink);
            c_box(x + 2, y + 22, (int32_t)(10u * g / t), 2, C_HOT);
        }
        b[0] = (char)('0' + s); b[1] = 0; c_text(x + 5, y + 4, b, 1, now ? c_ground : c);
        num(b, (int32_t)sg_bars(i)); w = c_tw(b); c_text(x + 7 - w / 2, y + 14, b, 1, now ? c_ink : c_dim);
    }
}
static void draw_perf(void)                             /* PERFORM: its keys. A, B, C and the DRUMS: held, solid; muted, dim and struck through; the one sounding, a bar under it. Then the scenes */
{
    static const char *const N[4] = {"A", "B", "C", "DR"};
    const uint32_t head = c_at.head;
    uint32_t i;
    for (i = 0; i < 4u; i++) {
        const int32_t x = 2 + 29 * (int32_t)i;
        const int only = RN.solo == i + 1u, off = RN.solo ? !only && !(i == 3u && !(RN.mute3 & 8u)) : (int)(RN.mute3 >> i & 1u);
        const int live = c_at.play && !off && (i < 3u ? head < BRK_ALL && head / BRK_SLICES == i : RN.kit.k_on || RN.kit.s_on);
        const uint16_t c = off ? c_dim : c_ink;
        const int32_t tx = x + 14 - c_tw(N[i]);
        if (only) c_box(x, 53, 27, 24, C_HOT); else c_frame(x, 53, 27, 24, c);
        c_text(tx, 58, N[i], 2, only ? c_ground : c);
        if (off) c_box(x + 3, 64, 21, 2, c_dim);
        if (live) c_box(x + 3, 73, 21, 2, only ? c_ground : C_HOT);
    }
    for (i = 0; i < SC_N; i++) {
        const int32_t x = 2 + (int32_t)i * 29 / 2;
        const int now = sc_now == i + 1u, next = sc_q == i + 1u && (fm1_ms >> 8 & 1u);
        char b[2] = {(char)('1' + i), 0};
        if (now) c_box(x, 82, 13, 22, c_ink); else if (sc_has(i) || next) c_frame(x, 82, 13, 22, next ? C_HOT : c_ink);
        c_text(x + 4, 90, b, 1, now ? c_ground : next ? C_HOT : sc_has(i) ? c_ink : c_dim);
    }
}
static void draw_macros(void)                           /* MACROS and MAP: under each macro what it turns, and how far each is; MAP's slot solid */
{
    uint32_t m, i;
    for (m = 0; m < MC_N; m++) for (i = 0; i < MC_SLOTS; i++) {
        const McSlot *s = &mc[m][i];
        const int32_t cx = 15 + 30 * (int32_t)m, y = 54 + 14 * (int32_t)i;
        const int here = rn_page == PG_MMAP && mc_at == m * MC_SLOTS + i;
        char b[16];
        str_cpy(b, s->to ? KN[s->to - 1u].name : "-", 8); c_fit(b, 4);
        if (here) c_tag(cx - c_tw(b) / 2, y, b, C_HOT); else c_text(cx - c_tw(b) / 2, y, b, 1, s->to ? c_ink : c_dim);
        if (s->to) { c_box(cx - 11, y + 9, 23, 1, c_dim); c_box(cx - 11, y + 9, (int32_t)(23u * fd_level(s->to) / 1000u), 2, here ? C_HOT : c_ink); }
    }
}
static void draw_faders(void)                           /* FADERS: the sixteen, each as high as what it moves; the one shown bright, its name over them */
{
    uint32_t i;
    for (i = 0; i < FD_N; i++) {
        const int32_t x = 5 + 7 * (int32_t)i, h = (int32_t)(fd_level(fd[2u * i + 1u]) * 44u / 1000u);
        const uint16_t c = i == fd_at ? C_HOT : fd[2u * i + 1u] ? c_ink : c_dim;
        c_box(x + 1, 56, 1, 46, i == fd_at ? C_HOT : c_dim);
        if (fd[2u * i + 1u]) c_box(x - 1, 99 - h, 5, 4, c);
        if (i == fd_at) c_box(x - 1, 105, 5, 2, C_HOT);
    }
}
static void draw_score(void)
{
    const uint32_t play = c_at.play;
    int32_t x, y, hx = (int32_t)c_at.hx;
    uint32_t i, k;
    for (i = 0; i < RN_STEPS; i++) {                    /* the break, as the chop plays it, and a turn over it */
        const RnStep *s = rinse_step(&RN, i);
        const int32_t x0 = 4 + 7 * (int32_t)i;
        const int now = play && i == c_at.step && !RN.dropped && !RN.mute_brk;
        if (!(i & 7u)) for (y = 53; y < 108; y += 2) c_px(x0 - 1, y, DIM_BRK);
        if (s->gap) { c_px(x0 + 2, 74, DIM_BRK); continue; }
        for (k = 0; k < s->slice / BRK_SLICES; k++) { c_px(x0 + 1 + 3 * (int32_t)k, 77, INK_BRK); c_px(x0 + 2 + 3 * (int32_t)k, 77, INK_BRK); }   /* (B a dash under it, C two) */
        for (k = 0; k < 6u; k++) {
            uint32_t q = s->rolls > 1u ? k * s->rolls % 6u : k;
            int32_t h;
            const int32_t by = s->rolls > 1u ? (int32_t)(k * s->rolls / 6u) : 0, up = rn_bend_of(&RN, s), b0 = 75 - (up > 0 ? by : up < 0 ? -by : 0);   /* (a roll that bends: its hits step up or down) */
            if (s->rev) q = 5u - q;
            h = 2 + 19 * rinse_ring(s->slice)[q] / 255;
            for (y = b0 - h; y < b0; y++) if (y == b0 - h || c_fill(RN.cls[s->slice], x0 + (int32_t)k, y) || now) c_px(x0 + (int32_t)k, y, now ? INK_BRK : DIM_BRK);
        }
    }
    if (rn_page >= PG_KIT && rn_page <= PG_TOPS) draw_kit(hx); else {
    {   /* the bass: a block a note, at its pitch; STEPS: the phrase's two bars there now */
        const uint32_t two = RN.phrase > 1u && RN.bars ? ((RN.bars - 1u) % RN.phrase) & ~1u : 0u;
        int32_t end = 0;
        for (i = 0; i < 64u; i++) {
            const int32_t x0 = 4 + (int32_t)(i * 7u / 4u);
            int32_t v = 99;
            uint32_t l = 0;
            if (RN.line == LINE_STEPS) { const uint32_t p = ((two + i / BT_BAR) % RN.phrase) * BT_BAR + i % BT_BAR; if (RN.bt_note[p]) { v = (int32_t)RN.bt_note[p] - BT_ROOT; l = RN.bt_len[p] * 2u; } }
            else if (!(i & 3u) && RN.bline[i / 4u].deg != RN_REST) {
                v = rinse_note(&RN, RN.bline[i / 4u].deg, 1) - rinse_note(&RN, 0, 1);
                for (k = i / 4u + 1u; k < RN_STEPS && RN.bline[k].deg == RN_REST; k++) {}
                l = 4u * (k - i / 4u); if (l > 14u) l = 14u;
            }
            if (v == 99) continue;
            y = 90 - v / 2; if (y < 79) y = 79; if (y > 97) y = 97;
            if (end > x0) c_px(x0 - 1, y, c_ground);
            end = x0 + (int32_t)(l * 7u / 4u) - 1; if (end > 116) end = 116;
            for (x = x0; x < end; x++) { const int now = play && hx >= x0 && hx < end; c_px(x, y, INK_BASS); c_px(x, y + 1, INK_BASS); if (now) { c_px(x, y - 1, INK_BASS); c_px(x, y + 2, INK_BASS); } }
        }
    }
    if (RN.pad.keep > 0 && (kn[K_PAD] || RN.pad.track))  /* the pad: its chord, held */
        for (i = 0; i < (uint32_t)RN.pad.nwant && i < (uint32_t)RN.pad.max && i < PAD_NOTES; i++) { if (!pad_open(&RN.pad, RN.pad.want[i])) continue; y = 107 - ((int32_t)RN.pad.want[i] - 36) / 5; if (y < 99) y = 99; if (y > 107) y = 107; for (x = 4; x < 116; x++) if ((x + (int32_t)i) % 3) c_px(x, y, INK_PAD); }
    else for (x = 4; x < 116; x += 7) c_px(x, 104, DIM_PAD);
    }
    for (y = 52; y < 108; y++) c_px(hx, y, C_HOT);
}
/* a chord on the degree root, with EVOLVE's move ev, by name: its root, then M7 minor, MAJ7 major; as Soft Wax names them. SEMI moves the name with it */
static const char *chord_name(int root, uint32_t ev, char *b)   /* b: its root; the kind returned */
{
    static const char *const MIN[4] = {"M", "M7", "M9", "M7B5"}, *const MAJ[5] = {"", "7", "MAJ7", "MAJ9", "ADD9"};
    float f[4];
    int top, n = rinse_chord_notes(&RN, root, ev, f, &top), i;
    uint32_t rp, has = 0;
    const char *q;
    if (!n) n = rinse_chord_notes(&RN, root, EVM_HOME, f, &top);
    rp = (uint32_t)rinse_note(&RN, top, 0) % 12u;
    for (i = 0; i < n; i++) has |= 1u << ((uint32_t)f[i] + 12u - rp) % 12u;
    if (has >> 3 & 1u) q = has >> 6 & 1u && !(has >> 7 & 1u) ? MIN[3] : has >> 5 & 1u && has >> 10 & 1u ? "M11" : !(has >> 10 & 3u) ? MIN[0] : has >> 2 & 1u ? MIN[2] : MIN[1];
    else if (has >> 4 & 1u) q = has >> 11 & 1u ? MAJ[has >> 2 & 1u ? 3 : 2] : has >> 10 & 1u ? MAJ[1] : MAJ[has >> 2 & 1u ? 4 : 0];
    else q = has >> 5 & 1u ? "SUS4" : has >> 2 & 1u ? has >> 10 & 3u ? "9NO3" : "SUS2" : has >> 10 & 1u ? "7NO3" : "5";
    str_cpy(b, KEY_NAME[(rp + 12u + (uint32_t)((int32_t)RN.psemi + 12)) % 12u], 3);
    return q;
}
static void pad_name(char *b) { const char *q = chord_name(RN.root, RN.ev, b); str_cpy(b + str_len(b), q, 6); }   /* the one the pad holds now */
static void draw_chords(void)                           /* CHORDS: the progression, a box a chord, by name; the one playing solid, SLOT's framed. PROG off: your own, dim */
{
    const int off = !kn[K_PROG], own = off || kn[K_PROG] >= PG_OWN;
    const uint32_t len = own ? pg_len() : rinse_prog_len(&RN), at = !off && len && RN.play && RN.bars ? ((RN.bars - 1u) >> (RN.pgbar & 3u)) % len : PG_MAX;
    uint32_t i;
    for (i = 0; i < PG_MAX; i++) {
        const int32_t x = 2 + 29 * (int32_t)(i & 3u), y = 53 + 28 * (int32_t)(i >> 2);
        const int now = i == at;
        const uint16_t c = off ? c_dim : c_ink;
        const char *q;
        char b[8];
        if (i < len) {
            q = chord_name(own ? pg_deg(RN.pg_own[i]) : rinse_prog(&RN, i), EVM_HOME, b);
            if (now) c_box(x, y, 27, 26, c_ink); else c_frame(x, y, 27, 26, c_dim);
            c_text(x + 13 - c_tw(b) / 2, y + 5, b, 1, now ? c_ground : c);
            c_text(x + 13 - c_tw(q) / 2, y + 15, q, 1, now ? c_ground : c);
        } else if (own) { if (i == len) c_box(x + 11, y + 11, 4, 4, c_dim); else c_px(x + 13, y + 13, c_dim); }
        if (own && i == pg_slot) c_frame(x, y, 27, 26, C_HOT);
    }
}
static void draw_groove(void)                           /* GROOVE: a bar's 16ths where they fall, the DRUMS and the parts above, the break's slices below; the dots: straight */
{
    const int brk = kn[K_SWBRK] && !kn[K_HALF];
    const uint32_t now = RN.play && RN.bars ? RN.step % 8u * 2u + (uint32_t)(rn_swung(&RN, RN.q8, rn_len(&RN)) * 2u >= rn_len(&RN)) : 99u;
    uint32_t i, r;
    for (r = 0; r < 2u; r++) {
        const int32_t y = 76 + 26 * (int32_t)r;
        c_text(2, y - 19, r ? "BREAK" : "DRUMS, BASS, PAD", 1, c_dim);
        for (i = 0; i < 16u; i++) {
            const int32_t at = 5 + 7 * (int32_t)i, x = at + (i & 1u && (!r || brk) ? (14 * (int32_t)kn[K_SWING] + 50) / 100 : 0), h = i & 3u ? i & 1u ? 5 : 7 : 9;
            c_box(x, y - h, 2, h, i == now ? C_HOT : c_ink);
            c_px(at, y + 2, c_dim);
        }
    }
}
static void draw_radio(void)                            /* the RADIO: its mast on a roof, the waves going out, fewer as the signal slips; the scene on air, the one to come and how far off */
{
    const uint32_t len = rd_len(), at = RN.bars ? RN.bars - 1u : 0u;
    const int air = rd_on() && RN.play;
    char b[16];
    int32_t i, k;
    for (i = 0; i < 22; i++) { c_px(24 - i / 4, 66 + i, c_ink); c_px(24 + i / 4, 66 + i, c_ink); if (i % 5 == 4) c_box(24 - i / 4, 66 + i, 2 * (i / 4) + 1, 1, c_dim); }
    c_box(6, 88, 37, 1, c_ink); c_box(10, 89, 29, 16, c_dim);
    for (i = 0; i < 6; i++) c_box(13 + 9 * (i % 3), 91 + 7 * (i / 3), 4, 4, c_ground);
    if (air) {
        const int32_t n = 3 - (int32_t)(RN.rd_loss * 3.0f + 0.4f);
        for (k = 0; k < 3; k++) for (i = -(3 + k); i <= 3 + k; i++) {
            const int32_t out = 6 + 5 * k - (i < 0 ? -i : i) / 2;
            const uint16_t c = k >= n ? c_ground : (fm1_ms >> 8) % 3u == (uint32_t)k ? C_HOT : c_ink;
            c_px(24 - out, 65 + i, c); c_px(24 + out, 65 + i, c);
        }
        c_box(23, 64, 3, 3, C_HOT);
    } else c_box(23, 64, 3, 3, c_dim);
    c_text(52, 55, air ? "ON AIR" : "OFF AIR", 1, air ? C_HOT : c_dim);
    if (!rd_on()) { if (rd_count() < 2u) { c_text(52, 70, "KEEP TWO", 1, c_dim); c_text(52, 80, "SCENES", 1, c_dim); } return; }
    str_cpy(b, "SCENE ", 8); if (sc_now) num(b + 6, sc_now); else str_cpy(b + 6, "-", 2);
    c_text(52, 70, b, 1, c_ink);
    str_cpy(b, "NEXT ", 8); if (rd_next) num(b + 5, rd_next); else str_cpy(b + 5, "-", 2);
    c_text(52, 80, b, 1, c_dim);
    c_frame(52, 93, 64, 6, c_dim); c_box(54, 95, (int32_t)(60u * (at < len ? at : len) / len), 2, c_ink);
}
static void c_knobs(void)                               /* the row of four: rows 12 .. 46 */
{
    char v[4][16];
    int32_t x[4], w[4], n;
    uint8_t box[4];
    uint32_t i, p;
    for (i = 0; i < 4u; i++) {
        const uint32_t k = page_knob(i);
        v[i][0] = 0; box[i] = 0;
        if (kn_name(k)[0]) { kn_text(k, v[i]); c_fit(v[i], 5); box[i] = (uint8_t)kn_list(k); }
    }
    for (i = 0; i < 3u; i++) if (box[i] && box[i + 1u] && str_len(v[i]) > 4u && str_len(v[i + 1u]) > 4u) { c_fit(v[i], 4); c_fit(v[i + 1u], 4); }   /* (two long words side by side) */
    for (i = 0; i < 4u; i++) {
        w[i] = c_tw(v[i]) + (box[i] ? 4 : 0);
        if (box[i] && w[i] < 27) w[i] = 27;
        x[i] = 15 + 30 * (int32_t)i - w[i] / 2;
        if (x[i] < 0) x[i] = 0;
        if (x[i] + w[i] > C_N) x[i] = C_N - w[i];
    }
    for (p = 0; p < 3u; p++) for (i = 0; i < 3u; i++) {   /* a clear cell between two: a box narrows toward its word, else one moves a cell */
        if (!v[i][0] || !v[i + 1u][0]) continue;
        while ((n = x[i + 1u] - x[i] - w[i]) < 2) {
            if (box[i] && w[i] - c_tw(v[i]) >= 6) { x[i]++; w[i] -= 2; }
            else if (box[i + 1u] && w[i + 1u] - c_tw(v[i + 1u]) >= 6) { x[i + 1u]++; w[i + 1u] -= 2; }
            else if (n < 1 && x[i] > 0 && (!i || x[i] - x[i - 1u] - w[i - 1u] > 1)) x[i]--;
            else if (n < 1 && x[i + 1u] + w[i + 1u] < C_N) { x[i + 1u]++; }
            else break;
        }
    }
    for (i = 0; i < 4u; i++) {
        const uint32_t k = page_knob(i);
        const int on = c_mark == i + 1u;
        const int32_t cx = 15 + 30 * (int32_t)i;
        const uint16_t c = on ? C_HOT : c_ink;
        if (!v[i][0]) continue;
        c_text(cx - c_tw(kn_name(k)) / 2, 12, kn_name(k), 1, on ? C_HOT : c_dim);
        if (box[i]) {
            if (on) c_box(x[i], 21, w[i], 15, C_HOT); else c_frame(x[i], 21, w[i], 15, c);
            c_text(x[i] + (w[i] - c_tw(v[i])) / 2, 25, v[i], 1, on ? c_ground : c);
            continue;
        }
        c_dial(cx, 28, kn_ratio(k), c);
        if (on) c_tag(x[i], 39, v[i], C_HOT); else c_text(x[i], 39, v[i], 1, c);
    }
}
static void draw_page(void)
{
    char b[16];
    uint32_t i;
    if (!c_oy) {
        const char *w = rn_said && fm1_ms - rn_said_ms < 1100u ? rn_said : 0;
        c_text(1, 1, PAGE_NAME[rn_page], 1, c_ink);
        if (w) c_tag(66 - c_tw(w) / 2, 1, w, C_HOT);
        else {
            page_place(b); c_text(5 + c_tw(PAGE_NAME[rn_page]), 1, b, 1, c_dim);
#if RN_STRIPS
            strip_head();
#endif
#if MELODEE_USB_HOST
            if (uh.on) c_tag(67, 1, "HOST", c_ink);
#endif
        }
        kn_text(K_BPM, b);
        c_text(C_N - 1 - c_tw(b), 1, b, 1, c_ink);
        if (RN.play) for (i = 0; i < 4u; i++) c_box(C_N - 7 - c_tw(b) + (int32_t)i, 1 + (int32_t)i, 1, 7 - 2 * (int32_t)i, c_ink);
        c_box(0, 9, C_N, 1, c_ink);
        c_knobs();
        for (i = 0; i < C_N; i += 2u) c_px((int32_t)i, 50, c_dim);
    }
#if RN_STRIPS
    if (rn_page == PG_CHOP) { strip_chop(); if (c_oy) c_foot(); return; }
    if (rn_page == PG_BSTEP) { draw_steps(); if (c_oy) c_foot(); return; }
#endif
    if (rn_page == PG_SCENE) draw_scenes(); else if (rn_page == PG_SONG) draw_song(); else if (rn_page == PG_CHORDS) draw_chords(); else if (rn_page == PG_GROOVE) draw_groove(); else if (rn_page == PG_PERF) draw_perf(); else if (rn_page == PG_MACRO || rn_page == PG_MMAP) draw_macros(); else if (rn_page == PG_RADIO) draw_radio(); else if (rn_page == PG_FADERS) draw_faders(); else draw_score();
    if (rn_page == PG_PAD5 && RN.pad.keep > 0) {        /* over the pad's own row: its chord, and whether it is home */
        char b[20]; pad_name(b); str_cpy(b + str_len(b), RN.ev ? " MOVED" : " HOME", 7);
        c_box(60 - c_tw(b) / 2 - 2, 98, c_tw(b) + 4, 10, c_ground); c_text(60 - c_tw(b) / 2, 99, b, 1, INK_PAD);
    }
    if (c_oy) c_foot();
}
/* ---- ABOUT: the build and who made it; KNOB 1: the manual's QR code, then the maker's mark (mark.h) alone, no words on it (Theo 2026-12-29) ---- */
#include "mark.h"
#include "about_qr.h"
static uint8_t ab_words;                                /* AB_* */
enum { AB_WORDS, AB_CODE, AB_MARK, AB_USB };             /* (USB HOST's scan: between the first two, while it is on) */
#if MELODEE_USB_HOST
/* ABOUT, KNOB 1 right of the words while USB HOST is on: what the port found, the devices by name, then the platform's scan port by port
 * (usb_host.c uh_diag_line, as Tessera's ABOUT). KNOB 2 scrolls */
static int uh_diag_line(uint32_t i, char *b);
static uint8_t ab_top;
static int ab_usb_line(uint32_t i, char *b)             /* line i (24 letters); 0: past the last */
{
    uint32_t s, n = 0;
    for (s = 0; s < UH_DEVS; s++)
        if (uh_d[s].addr && i == n++) { b[0] = (char)('0' + n); b[1] = ' '; str_cpy(b + 2, uh_d[s].name[0] ? uh_d[s].name : "DEVICE", 14); return 1; }
    if (!n && i == n++) { str_cpy(b, uh_dg.root ? "NO MIDI DEVICE" : "NOTHING FOUND", 20); return 1; }
    return uh_diag_line(i - n, b);
}
static uint32_t ab_usb_lines(void) { char b[25]; uint32_t n = 0; while (n < 48u && ab_usb_line(n, b)) n++; return n; }
static void ab_usb_turn(int32_t st, uint32_t rows)      /* KNOB 2 */
{
    const uint32_t n = ab_usb_lines(), top = n > rows ? n - rows : 0u;
    if (st > 0 && ab_top < top) ab_top++; else if (st < 0 && ab_top) ab_top--;
    if (ab_top > top) ab_top = (uint8_t)top;
}
enum { AB_ROWS = 10 };
static void draw_about_usb(void)
{
    char b[25];
    int32_t i, n = (int32_t)ab_usb_lines();
    const char *f = n > AB_ROWS ? "KNOB 2 SCROLLS" : "SELECT > MANUAL";
    ab_usb_turn(0, AB_ROWS);
    c_text(1, 1, "USB HOST", 1, INK_BRK);
    for (i = 0; i < 120; i++) { c_px(i, 9, INK_BRK); c_px(i, 109, INK_BRK); }
    for (i = 0; i < AB_ROWS && ab_usb_line((uint32_t)(ab_top + i), b); i++) { b[20] = 0; c_text(1, 13 + 9 * i, b, 1, INK_BRK); }
    c_text(60 - c_tw(f) / 2, 112, f, 1, DIM_BRK);
}
#endif
static void draw_about(void)
{
    const uint16_t INK[16] = {0, INK_BRK, DIM_BRK, INK_BASS, DIM_BASS, INK_PAD, DIM_PAD, C_HOT};
    static const char *const BY[] = {"BY THEO DAINIS", "ON TESSERA'S", "PLATFORM, FROM", "MELODEE, FELUCCA", "AND FM1-BASE"};
    char b[16];
    int32_t x, y, i;
    const char *next = "SELECT > MANUAL";
#if MELODEE_USB_HOST
    if (uh.on) next = "SELECT > USB HOST"; else if (ab_words == AB_USB) ab_words = AB_WORDS;
    if (ab_words == AB_USB) { draw_about_usb(); return; }
#endif
    if (ab_words == AB_CODE) {                               /* dark on light, night or day: six pixels a module, four modules clear round it */
        const uint16_t light = rn_day ? c_ground : C_HOT, dark = rn_day ? C_HOT : c_ground;
        c_box(4, 9, 3 * ABOUT_QR_N + 24, 3 * ABOUT_QR_N + 24, light);
        for (y = 0; y < ABOUT_QR_N; y++) for (x = 0; x < ABOUT_QR_N; x++)
            if (ABOUT_QR[y] >> (ABOUT_QR_N - 1 - x) & 1u) c_box(16 + 3 * x, 21 + 3 * y, 3, 3, dark);
        c_text(1, 1, "MANUAL", 1, INK_BRK);
        return;
    }
    if (ab_words == AB_WORDS) {
        c_text(60 - (6 * 5 - 1), 4, "RINSE", 2, INK_BRK);
        c_text(60 - c_tw(SW_BUILD) / 2, 22, SW_BUILD, 1, C_HOT);
        str_cpy(b, "LOAD ", 8); num(b + 5, (int32_t)(rn_cpu_q8 * 100u >> 8)); str_cpy(b + str_len(b), "%", 2);
        c_text(60 - c_tw(b) / 2, 32, b, 1, DIM_BRK);
        for (i = 0; i < 120; i += 2) c_px(i, 43, DIM_BRK);
        for (i = 0; i < 5; i++) c_text(60 - c_tw(BY[i]) / 2, 49 + 10 * i, BY[i], 1, i ? INK_PAD : INK_BASS);
        c_text(60 - c_tw("GPL-3.0") / 2, 100, "GPL-3.0", 1, DIM_BRK);
        c_text(60 - c_tw(next) / 2, 112, next, 1, DIM_BRK);
        return;
    }
    for (y = c_oy; y < c_oy + 60; y++)
        for (x = 0; x < C_N; x++) { const uint32_t v = MARK[(y * C_N + x) >> 1] >> (x & 1 ? 4 : 0) & 15u; if (v) c_px(x, y, INK[v]); }
}
static void ab_turn(uint32_t i, int32_t t)               /* ABOUT's KNOB 1, and KNOB 2 on the scan */
{
#if MELODEE_USB_HOST
    if (i == 1u && ab_words == AB_USB) ab_usb_turn(t, AB_ROWS);
    if (!i && ab_words == AB_USB) { ab_words = t > 0 ? AB_CODE : AB_WORDS; return; }
    if (!i && uh.on && ab_words == (t > 0 ? AB_WORDS : AB_CODE)) { ab_words = AB_USB; ab_top = 0; return; }
#endif
    if (!i) ab_words = (uint8_t)(t > 0 ? ab_words + (ab_words < AB_MARK) : ab_words - (ab_words > 0u));
}
#include "help.c"
#include "settings.c"
#include "boot.c"
static void draw_half(int32_t oy)
{
    static uint8_t have;
    if (!have) { have = 1; c_init(); }
    if (c_mark && fm1_ms - c_mark_ms > 1200u) c_mark = 0;
    c_oy = oy / 2;
    if (!c_oy) {
        const uint32_t len = (2u * RN.f16 * (RN.half != RN.h_half ? 2u : 1u) >> 8) + 1u, q = RN.q8 >> 8;
        c_at.step = RN.step; c_at.head = RN.head; c_at.play = RN.play; c_at.ph = RN.head_rev ? 255u - (RN.head_ph & 255u) : RN.head_ph & 255u;
        c_at.hx = 4u + (RN.play ? c_at.step * 7u + (q < len ? q : len - 1u) * 7u / len : 0u);
    }
    cv_begin(240, 120, ux.bg);
    if (rn_page >= PG_BASS && rn_page <= PG_BSTEP) { c_ink = INK_BASS; c_dim = DIM_BASS; }
    else if (is_pad(rn_page) || rn_page == PG_CHORDS) { c_ink = INK_PAD; c_dim = DIM_PAD; }
    else if (rn_page >= PG_MIDI) { c_ink = INK_OUT; c_dim = DIM_OUT; }
    else { c_ink = INK_BRK; c_dim = DIM_BRK; }
    if (!boot_done && !c_oy) { boot_t = fm1_ms - boot_ms; boot_done = boot_t >= BOOT_END; }   /* (both halves the same moment) */
    if (!boot_done && boot_t < BOOT_TURN) draw_boot(boot_t);
    else if (h_show() || sv_card()) draw_help();
    else if (st_on) { c_ink = INK_BRK; c_dim = DIM_BRK; draw_settings(); }
#if RN_STRIPS
    else if (rn_page == PG_ABOUT) draw_about(); else draw_page();   /* (CHOP and BSTEP too: strips) */
#else
    else if (rn_page == PG_CHOP) draw_chop(); else if (rn_page == PG_BSTEP) draw_steps(); else if (rn_page == PG_ABOUT) draw_about(); else draw_page();
#endif
    if (!boot_done && boot_t >= BOOT_TURN) draw_boot(boot_t);
    cv_blit(0, (uint32_t)oy);
}
