/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis */
/* The power-on: Rinse's logo, chopped. A bar at 170 BPM, a slice landing on every 16th in the wrong place; they snap into
 * order, one kick jumps out of line (the logo), the name and the build; then slice by slice the ring of CHOP takes over.
 * Drawn by the main loop: sound, keys and MIDI are live from the start, and any touch, or PLAY from outside, ends it. */
#define BOOT_ST 88u                                     /* ms a slice: a 16th at 170 BPM */
#define BOOT_BAR (16u * BOOT_ST)
#define BOOT_JUMP 1620u
#define BOOT_NAME 1700u
#define BOOT_BUILD 1780u
#define BOOT_TURN 1980u
#define BOOT_END 2300u
static uint32_t boot_ms, boot_t;                        /* when it began; this frame's place in it */
static uint8_t boot_done;

/* slice s of the logo with its middle at angle a (1024 a turn), pushed out by o quarter cells; cells before angle from are
 * left alone. A kick solid, a snare in three bands, a hat short (docs/img/icon.svg: 32 units are the 120 cells) */
static void boot_slice(uint32_t s, int32_t a, int32_t o, uint16_t ink, int32_t from)
{
    static const uint8_t BAND[3][2] = {{69, 99}, {122, 152}, {174, 204}};
    const float t = (float)a * (6.2831853f / 1024.0f), sn = fm_sinf(t), cs = fm_cosf(t);
    const int32_t kind = 0x1290u >> s & 1u ? 1 : 0x0C05u >> s & 1u ? 0 : 2;
    const int32_t ox = (int32_t)((float)o * 0.25f * sn + 100.5f) - 100, oy = (int32_t)(100.5f - (float)o * 0.25f * cs) - 100;
    const int32_t mx = R_X + ox + (int32_t)(34.0f * sn + 100.5f) - 100, my = R_Y + oy + (int32_t)(100.5f - 34.0f * cs) - 100;
    int32_t x, y, y0 = my - 21, y1 = my + 21;
    if (y0 < c_oy) y0 = c_oy;
    if (y1 > c_oy + 59) y1 = c_oy + 59;
    for (y = y0; y <= y1; y++) for (x = mx - 21; x <= mx + 21; x++) {
        const int32_t dx = x - R_X - ox, dy = y - R_Y - oy;
        int32_t d, e;
        if (dx < -56 || dx > 56 || dy < -56 || dy > 56) continue;
        e = (c_polar(dx, dy, &d) - a + 512) & 1023;
        if (e < 512 - 25 || e > 512 + 25 || d < 69 || d > 204) continue;
        if (kind == 2 && d < 141) continue;
        if (kind == 1 && !((d <= BAND[0][1]) || (d >= BAND[1][0] && d <= BAND[1][1]) || d >= BAND[2][0])) continue;
        if (from && c_polar((x - R_X) / 2, (y - R_Y) / 2, &d) < from) continue;
        c_px(x, y, ink);
    }
}
static void draw_boot(uint32_t t)                       /* t < BOOT_END; from BOOT_TURN on, over the CHOP page already drawn */
{
    static const uint8_t ORD[16] = {0, 8, 3, 12, 5, 1, 10, 14, 7, 4, 15, 2, 11, 6, 13, 9}, WRONG[16] = {3, 14, 6, 1, 9, 0, 11, 4, 13, 15, 7, 2, 5, 10, 8, 12};
    static const int8_t OFF[4] = {24, -18, 12, -27};
    const int32_t from = t < BOOT_TURN ? 0 : (int32_t)((t - BOOT_TURN) * 17u / (BOOT_END - BOOT_TURN)) * 64;
    int32_t x, y, d;
    uint32_t i;
    if (t < BOOT_JUMP) {
        const int32_t left = t < BOOT_BAR ? 4 : t < BOOT_BAR + 150u ? 3 - (int32_t)((t - BOOT_BAR) / 50u) : 0;   /* quarters of the way still to snap */
        for (i = 0; i < 16u && t >= i * BOOT_ST; i++) {
            const uint32_t s = ORD[i], a = t - i * BOOT_ST;
            const int32_t in = a < 55u ? (int32_t)(55u - a) * 135 / 55 : 0;   /* (it falls in from outside) */
            d = ((int32_t)WRONG[s] - (int32_t)s + 24) % 16 - 8;
            boot_slice(s, ((int32_t)s * 64 + d * 16 * left) & 1023, OFF[s & 3u] * left / 4 + in, a >= 40u && a < 95u ? C_HOT : INK_BASS, 0);
        }
        return;
    }
    if (from) for (y = c_oy; y < c_oy + 60; y++) for (x = 0; x < C_N; x++) if (c_polar((x - R_X) / 2, (y - R_Y) / 2, &d) >= from) c_px(x, y, c_ground);
    for (i = 0; i < 16u; i++) {
        d = i == 2u ? (int32_t)((t - BOOT_JUMP) / 30u + 1u) * 10 : 0;
        boot_slice(i, (int32_t)i * 64, d > 30 ? 30 : d, i == 2u && t < BOOT_JUMP + 100u ? C_HOT : INK_BASS, from);
    }
    if (!from && t >= BOOT_NAME) c_text(R_X + 1 - c_tw("RINSE") / 2, 57, "RINSE", 1, INK_BASS);
    if (!from && t >= BOOT_BUILD) c_text(C_N - 1 - c_tw(SW_BUILD), 112, SW_BUILD, 1, DIM_BASS);
}
