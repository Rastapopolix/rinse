/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis */
/* The settings, HOME held, as in Achuma, Carpincho and Strofa: what is set once and left alone. SELECT, PRESETS or KNOB 1 picks a row, KNOB 2 turns it, OCT+
 * tapped takes its next value or goes in, OCT- goes back. Kept with the FM-1's own (scenes.c sc_dev), by themselves, once Rinse has its place in the flash.
 * Andamento, which runs Rinse on its own panel, has no lights, battery or screen of the FM-1's to set (RN_FM1) */
enum { ST_COLOR, ST_DAY,
#if RN_FM1
       ST_LIGHTS, ST_DARK, ST_BATT,
#endif
#if MELODEE_USB_HOST
       ST_HOST,
#endif
       ST_MIDI, ST_FADERS, ST_MON, ST_ABOUT, ST_ROWS };
static const RnCard ST_ROW[ST_ROWS] = {{"COLOUR", "THE INKS. ALSO SAVE + OCT+."}, {"DAY OR NIGHT", "DARK INK ON PAPER, OR LIGHT ON BLACK. ALSO SAVE + GLO."},
#if RN_FM1
    {"LIGHTS", "HOW BRIGHT THE BUTTONS ARE THAT ARE NOT LIT. +KEYS: THE KEYS GLOW TOO. ALSO SAVE + LFO."}, {"SCREEN OFF", "AFTER THIS LONG UNTOUCHED. A TOUCH BRINGS IT BACK. THE SOUND GOES ON."},
    {"BATTERY", "OF THREE BARS. USB: IT IS NOT RUNNING ON IT."},
#endif
#if MELODEE_USB_HOST
    {"USB HOST", "THE USB PORT RUNS YOUR GEAR: MIDI DEVICES, A CROW, A HUB. OFF AT EVERY POWER-ON. ALSO SAVE + SEQ."},
#endif
    {"MIDI + CROW", "WHERE EACH PART PLAYS, THE CLOCK, CROW. ALSO GLO."}, {"FADERS", "WHAT A 16N, OR ANYTHING THAT SENDS CCS, MOVES."}, {"MONITOR", "THE LAST MIDI MESSAGE EACH WAY, THE USB PORT, AND THE LAST LINE TO CROW AND FROM IT. LOOK HERE WHEN SOMETHING IS SILENT."}, {"ABOUT", "WHICH BUILD THIS IS, WHO MADE IT, AND THE MANUAL'S CODE."}};
static const char *st_text(uint32_t r)
{
#if RN_FM1
    static const char *const LIT[LIGHTS_N] = {"OFF", "LOW", "MID", "HIGH", "LOW+KEYS", "MID+KEYS", "HIGH+KEYS"}, *const DARK[DARK_N] = {"NEVER", "5 MIN", "15 MIN", "30 MIN", "60 MIN"}, *const BAT[5] = {"LOW", "1 BAR", "2 BARS", "3 BARS", "USB"};
    if (r == ST_LIGHTS) return LIT[rn_lights % LIGHTS_N];
    if (r == ST_DARK) return DARK[rn_dark % DARK_N];
    if (r == ST_BATT) return rn_batt < 0 ? "-" : BAT[rn_batt % 5];
#endif
#if MELODEE_USB_HOST
    if (r == ST_HOST) return uh.want ? "ON" : "OFF";
#endif
    return r == ST_COLOR ? LOOK_NAME[rn_day][rn_look] : r == ST_DAY ? rn_day ? "DAY" : "NIGHT" : ">";
}
static uint32_t st_step(uint32_t v, int32_t t, uint32_t n)       /* t clicks, stopping at the ends; 0: the next, and round */
{
    const int32_t to = (int32_t)v + t;
    return !t ? (v + 1u) % n : to < 0 ? 0u : to >= (int32_t)n ? n - 1u : (uint32_t)to;
}
static void st_set(int32_t t)
{
    if (st_on > 1u) return;
    switch (st_row) {
    case ST_COLOR: rn_look = (uint8_t)st_step(rn_look, t, LOOKS); look_set(); break;
    case ST_DAY: rn_day = (uint8_t)st_step(rn_day, t, 2); look_set(); break;
#if RN_FM1
    case ST_LIGHTS: rn_lights = (uint8_t)st_step(rn_lights, t, LIGHTS_N); break;
    case ST_DARK: rn_dark = (uint8_t)st_step(rn_dark, t, DARK_N); break;
    case ST_BATT: break;
#endif
#if MELODEE_USB_HOST
    case ST_HOST: uh.want = (uint8_t)st_step(uh.want != 0, t, 2); break;
#endif
    case ST_MON: if (t >= 0) st_on = 2; break;
    default: if (t >= 0) { page_to(st_row == ST_MIDI ? PG_MIDI : st_row == ST_FADERS ? PG_FADERS : PG_ABOUT); st_on = 0; } break;
    }
}
static void st_move(int32_t t) { if (st_on > 1u) return; const int32_t r = (int32_t)st_row + t; st_row = (uint8_t)(r < 0 ? 0 : r >= (int32_t)ST_ROWS ? ST_ROWS - 1 : r); }
#if MELODEE_USB_HOST
static int ab_usb_line(uint32_t i, char *b);            /* screen.c: what the port has */
#endif
static void draw_monitor(void)
{
    char b[25];
    int32_t x;
    c_text(1, 1, "MONITOR", 1, c_ink); c_box(0, 9, C_N, 1, c_ink);
    c_text(2, 14, "MIDI IN", 1, c_dim); c_text(2, 24, mon_says(b, mon_min), 1, c_ink);
    c_text(2, 37, "MIDI OUT", 1, c_dim); c_text(2, 47, mon_says(b, mon_mout), 1, c_ink);
    for (x = 0; x < C_N; x += 2) c_box(x, 58, 1, 1, c_dim);
#if MELODEE_USB_HOST
    if (!uh.on || !ab_usb_line(0, b)) *mon_s(b, "HOST IS OFF") = 0;
    b[19] = 0; if (c_tw(b) < 96) c_text(2, 63, "USB", 1, c_dim);
    c_text(C_N - 2 - c_tw(b), 63, b, 1, c_ink);
#endif
    c_text(2, 74, "TO CROW", 1, c_dim); c_text(2, 83, mon_out[0] ? mon_out : "-", 1, c_ink);
    c_text(2, 92, "FROM CROW", 1, c_dim); c_text(2, 101, mon_in[0] ? mon_in : "-", 1, c_ink);
    c_box(0, 109, C_N, 1, c_ink); c_text(3, 112, "OCT-: BACK", 1, c_dim);
}
static void draw_settings(void)
{
    enum { VIS = 9 };                                   /* rows in sight: the list moves with the row */
    const int32_t more = (int32_t)ST_ROWS > VIS, wide = more ? C_N - 4 : C_N, most = more ? (int32_t)ST_ROWS - VIS : 0, half = (int32_t)st_row - VIS / 2, first = half < 0 ? 0 : half > most ? most : half;
    uint32_t i;
    if (st_on > 1u) { draw_monitor(); return; }
    const char *f = "HOLD OCT+ FOR HELP";
    c_text(1, 1, "SETTINGS", 1, c_ink); c_box(0, 9, C_N, 1, c_ink);
    for (i = (uint32_t)first; i < ST_ROWS && i < (uint32_t)(first + VIS); i++) {
        const int32_t y = 13 + 11 * ((int32_t)i - first);
        const char *v = st_text(i);
        if (i == st_row) c_box(0, y - 1, wide, 9, c_ink);
        c_text(2, y, ST_ROW[i].name, 1, i == st_row ? c_ground : c_ink); c_text(wide - 2 - c_tw(v), y, v, 1, i == st_row ? c_ground : c_dim);
    }
    if (more) { const int32_t h = 95 * VIS / (int32_t)ST_ROWS; for (i = 12; i < 107u; i += 2u) c_box(C_N - 2, (int32_t)i, 1, 1, c_dim); c_box(C_N - 2, 12 + (95 - h) * first / (most ? most : 1), 2, h, c_dim); }   /* where in the list */
    c_box(0, 109, C_N, 1, c_ink);
#if MELODEE_USB_HOST
    if (st_row == ST_HOST) f = "NOT KEPT"; else
#endif
    if (sc_there != SC_OURS && st_row < ST_MIDI) f = "KEEP A SCENE FIRST";   /* (nothing is written before the player keeps one) */
    c_text(3, 112, f, 1, c_dim);
}
static RnCard st_card(uint32_t id)                               /* help, by h_card's numbers */
{
    if (!id || id == 4u) return ST_ROW[st_row];
    if (id == 1u || id == 3u || id == 7u) return (RnCard){"WHICH SETTING", "UP AND DOWN THE LIST."};
    if (id == H_OF_BTN) return st_on > 1u ? (RnCard){"OCT-", "BACK TO THE LIST."} : (RnCard){"OCT-", "BACK TO THE PAGE."};
    if (id == H_OF_BTN + 1u) return (RnCard){"OCT+", "TAPPED: THE NEXT VALUE, OR IN. HELD, THIS HELP."};
    return (RnCard){"", "NOTHING IN THE SETTINGS."};
}
