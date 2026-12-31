/* SPDX-License-Identifier: GPL-3.0-only
 * REWIND (dsp/rewind.c) and the RADIO (app/radio.c, dsp/radio.c) through the firmware's own frames, audio and MIDI (app_host.py). */
#include <stdio.h>
#include <sys/mman.h>
#define FM1_TICKS_PER_US 24u
#define MQ 64u
uint32_t sim_room = 0x40000u; static uint8_t nor[0x100000]; static int erases;
int sim_erase(uint32_t o) { erases++; memset(nor + o, 0xFF, 4096); return 0; }
int sim_prog(uint32_t o, const uint8_t *p, uint32_t n) { memcpy(nor + o, p, n); return 0; }
int sim_read(uint32_t o, uint8_t *p, uint32_t n) { memcpy(p, nor + o, n); return 0; }
static uint16_t scr[240 * 240];
void sim_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p) { for (uint32_t r = 0; r < h; r++) for (uint32_t c = 0; c < w; c++) scr[(y + r) * 240 + x + c] = p[r * w + c]; }
static int fails, checks; static void ok(int c, const char *w) { checks++; if (!c) { fails++; printf("FAIL %s\n", w); } }
static int32_t o[2 * RN_BLOCK], last[2]; static uint32_t q, peak, jump; static uint64_t blocks;
static uint8_t on[16][128]; static int starts, stops, clocks; static uint64_t start_at;
static uint32_t mag(int64_t a) { return (uint32_t)(a < 0 ? -a : a); }
static void block(void)
{
    app_audio_block(o, RN_BLOCK, 0); blocks++;
    for (int k = 0; k < 2 * RN_BLOCK; k++) { if (mag(o[k]) > peak) peak = mag(o[k]); if (mag((int64_t)o[k] - last[k & 1]) > jump) jump = mag((int64_t)o[k] - last[k & 1]); last[k & 1] = o[k]; }
    for (; mo_r != mo_w; mo_r++) {
        const uint32_t e = midi_out_q[mo_r % MQ], st = e >> 8 & 255u, n = e >> 16 & 127u, v = e >> 24 & 127u;
        if (st == 0xFAu) { starts++; start_at = blocks; } else if (st == 0xFCu) stops++; else if (st == 0xF8u) clocks++;
        else if ((st & 0xF0u) == 0x90u) on[st & 15u][n] = v != 0; else if ((st & 0xF0u) == 0x80u) on[st & 15u][n] = 0;
    }
    q += 320; if (q >= 441u * 16u) { q -= 441u * 16u; app_frame(fm1_ms); }
}
static int held(void) { int n = 0; for (int c = 0; c < 16; c++) for (int k = 0; k < 128; k++) n += on[c][k]; return n; }
static void run(uint32_t ms) { for (uint32_t i = 0; i < ms * 441u / 320u; i++) block(); }
static void press(uint32_t b) { fm1_in.buttons |= 1u << b; fm1_in.pressed |= 1u << b; run(40); fm1_in.buttons &= ~(1u << b); run(40); }
static void turn(uint32_t e, int n) { fm1_in.enc_steps[e] += n; run(40); }
static const uint8_t WK[8] = {0, 2, 4, 6, 7, 9, 11, 12};
static void key(int i) { fm1_in.notes = 1u << WK[i]; run(40); fm1_in.notes = 0; run(40); }
static void keep(int i) { fm1_in.buttons |= 1u << BTN_SAVE; run(40); key(i); fm1_in.buttons &= ~(1u << BTN_SAVE); run(40); }
static void rew(uint32_t ms) { fm1_in.buttons |= 1u << BTN_SAVE; run(20); fm1_in.buttons |= 1u << BTN_PLAY; fm1_in.pressed |= 1u << BTN_PLAY; run(ms); fm1_in.buttons = 0; }
static void power(void) { fm1_ms += 5000; app_boot_settings(); app_boot_storage(); app_boot_state(); app_master(1024); boot_done = 1; run(100); }
static void shot(const char *n) { char p[99]; run(80); sprintf(p, rn_day ? "build/%s-day.ppm" : "build/%s.ppm", n); FILE *f = fopen(p, "wb"); fprintf(f, "P6 240 240 255\n"); for (int i = 0; i < 57600; i++) { uint16_t v = scr[i] >> 8 | scr[i] << 8; fputc((v >> 11) * 255 / 31, f); fputc((v >> 5 & 63) * 255 / 63, f); fputc((v & 31) * 255 / 31, f); } fclose(f); }
static void clk(uint32_t st) { const uint32_t at = mi_w % MQ; midi_in_q[at] = 0x0Fu | st << 8; midi_in_time[at] = midi_render_time; midi_in_source[at] = 1; mi_w++; }

static void rewind_(void)
{
    power(); kn[K_PAD] = 12; kn[K_KIT] = 12; kn[K_CHOP] = 14; kn[K_EDIT] = 0; kn[K_MO_CLOCK] = 1; kn[K_MP_SLICE] = MP_BOTH; kn[K_MP_BASS] = MP_BOTH; kn[K_MP_PAD] = MP_BOTH; kn[K_MP_KIT] = MP_BOTH; run(60);
    press(BTN_PLAY); run(60); const uint32_t sd = RN.seed; while (RN.bars < 3u) block(); run(200);
    ok(RN.seed != sd && starts == 1 && held() > 0, "playing: the chop has moved on, notes out there");
    const uint32_t st = RN.step, sl = RN.head < 48 ? RN.head : RN.pat_now; rew(200); ok(RN.play && RN.rw == 1 && stops == 1, "SAVE + PLAY: REWIND, still playing; MIDI Stop");
    ok(!held(), "  no note hangs"); (void)st; (void)sl;
    fm1_in.buttons = 1u << BTN_PLAY; { uint32_t n = 0, was = RN.head, wrong = 0, t0 = 0; float r0 = 0, r1 = 0; peak = jump = 0;
      for (int i = 0; i < 2400; i++) { block(); if (RN.head != was) { n++; if (RN.head != (was % 16 ? was - 1 : was + 15)) { wrong++; printf("  %u to %u\n", was, RN.head); } was = RN.head; } for (int v = 0; v < RN_VOICES; v++) if (RN.v[v].on && RN.v[v].key == RW_KEY && RN.v[v].denv >= 0) { if (i == 5) r0 = RN.v[v].rate; r1 = RN.v[v].rate; } } (void)t0;
      printf("  %u slices back\n", n); ok(n > 20 && !wrong, "  backwards, a slice at a time"); ok(r1 > 4 * r0, "  faster and higher"); ok(peak > 5000, "  you hear it"); }
    shot("rewind"); ok(!held(), "  still no note");
    fm1_in.buttons = 0; while (RN.rw == 1) block(); run(60); peak = 0; run(200); ok(peak < 900, "let go: nothing");
    { uint64_t t = blocks; while (RN.rw) block(); const uint64_t went = blocks; block(); ok(RN.bars == 1 && RN.step == 0 && RN.seed == sd, "  then from the first step, with the chop it began with"); ok(starts == 2 && start_at == went + 1, "  MIDI Start with it"); (void)t; }
    { while (RN.step != 1) block(); int c = clocks; while (RN.step != 5) block(); ok(clocks - c >= 47 && clocks - c <= 49, "  the clock at its own pace"); }
    /* a tap; stopped in the middle; PLAY from stop with SAVE as ever */
    run(900); rew(30); run(150); ok(RN.rw == 1, "a tap spins a little"); run(2500); ok(!RN.rw && RN.play && RN.bars >= 1, "  and drops"); rew(400); fm1_in.buttons = 0; run(20); press(BTN_PLAY); run(1200); ok(!RN.play && !RN.rw && !held() && !RN.hush, "stopped in it: clean"); peak = 0; run(4000); peak = 0; run(200); ok(peak < 40, "  silent");
    rew(60); run(100); ok(RN.play && !RN.rw, "SAVE + PLAY while stopped: PLAY"); press(BTN_PLAY); run(500);
    /* a silent break is heard spinning */
    kn[K_BREAK] = 0; press(BTN_PLAY); run(3000); rew(150); fm1_in.buttons = 1u << BTN_PLAY; peak = 0; run(500); ok(peak > 3000, "BRK at 0: the spin is heard"); fm1_in.buttons = 0; run(2000); press(BTN_PLAY); run(300); kn[K_BREAK] = 16;
    /* a clock followed: back on the top of one of its bars, wherever it is let go; HALF too */
    for (int h = 0; h < 2; h++) for (int at = 7; at < 192; at += 37) {
        kn[K_HALF] = h; run(60); clk(0xFAu); block(); block(); uint32_t p = 0, due = 0, ph = 0, drop = 0, rel = 0; int go = 0;
        for (uint32_t b = 0; b < 60000 && !drop; b++) {
            if (!due) { clk(0xF8u); p++; due = 27; if (p == 100u + (uint32_t)at) { fm1_in.buttons = 1u << BTN_SAVE | 1u << BTN_PLAY; fm1_in.pressed |= 1u << BTN_PLAY; } if (p == 150u + (uint32_t)at) fm1_in.buttons = 0; }
            due--; block(); if (RN.rw == 1) go = 1; if (go && RN.rw == 2 && !rel) rel = p; if (go && !RN.rw) { drop = p; ph = RN.step; }
        }
        if (!(drop && (drop - 1) % 96 == 0 && drop - rel >= 24 && drop - rel <= 121 && ph == 0 && RN.bars == 1)) { printf("  at %d half %d: released %u, dropped %u, step %u\n", at, h, rel, drop, ph); ok(0, "a clock followed: on its bar"); } else ok(1, "");
        clk(0xFCu); run(700);
    }
    kn[K_HALF] = 0;
    /* a SONG: the same row again; a scene held by hand: that one; a scene asked for while it spins: it drops with it */
    memset(nor + 0xF9000u, 0xFF, 4096); power(); rn_page = PG_SCENE; for (int i = 0; i < 3; i++) { kn[K_BASS] = 5 + i; RN.seed = 50 + i; run(40); keep(i); } run(1500);
    sg_row[0] = 1 | 1 << 4; sg_row[1] = 2 | 2 << 4; kn[K_SONG] = 1; press(BTN_PLAY); while (sg_now != 1) block(); while (RN.bars < 3) block(); rew(400); run(100); while (RN.rw) block(); block(); ok(sg_now == 1 && sc_now == 2 && RN.bars == 1 && RN.seed == 51, "a SONG: its row, from the top");
    key(2); while (sc_now != 3) block(); ok(sg_now == SG_HELD, "a scene not in it holds"); while (RN.bars < 2) block(); rew(400); run(100); while (RN.rw) block(); block(); ok(sc_now == 3 && sg_now == SG_HELD && RN.bars == 1, "  and REWIND keeps it");
    fm1_in.buttons = 1u << BTN_SAVE; run(20); fm1_in.buttons |= 1u << BTN_PLAY; fm1_in.pressed |= 1u << BTN_PLAY; run(60); fm1_in.buttons = 1u << BTN_PLAY; run(200); key(0); fm1_in.buttons = 0; run(100); while (RN.rw) block(); block(); ok(sc_now == 1 && RN.bars == 1 && !sc_q, "a scene's key while it spins: that one drops"); press(BTN_PLAY); run(500);
}
static void radio_(void)
{
    memset(nor + 0xF9000u, 0xFF, 4096); power(); rn_page = PG_RADIO; ok(!kn[K_RADIO], "RADIO: off at power-on"); turn(2, 1); ok(!kn[K_RADIO] && !strcmp(rn_said, "KEEP TWO"), "  no scenes: it says so"); shot("radio_none");
    rn_page = PG_SCENE; for (int i = 0; i < 4; i++) { kn[K_BASS] = 8 + i; kn[K_PAD] = 4 * i; kn[K_KIT] = 5 * i; kn[K_EDIT] = 4; RN.seed = 900 + i; run(40); keep(2 * i); } run(1500);
    sg_row[0] = 1 | 1 << 4; kn[K_SONG] = 1; uint8_t im[SC_LEN]; memcpy(im, sc_im, SC_LEN); const int e = erases;
    rn_page = PG_RADIO; turn(3, -1); kn[K_BPM] = 160; turn(2, 1); ok(kn[K_RADIO] && RN.play && !strcmp(rn_said, "ON AIR"), "  two or more: on air, and it plays");
    int was = sc_now, n = 0, same = 0, bad = 0, rews = 0, rw = 0; uint32_t seen = 0, bars = 0; peak = jump = 0; float lo = 1, hi = 0;
    for (uint32_t i = 0; i < 1100000u && n < 40; i++) { block(); if (RN.rw && !rw) rews++; rw = RN.rw; if (sc_now != was) { n++; same += !sc_now || !sc_has(sc_now - 1); if (n > 1) bad += bars != 8; seen |= 1u << sc_now; was = sc_now; } bars = RN.bars; if (RN.rd_loss < lo) lo = RN.rd_loss; if (RN.rd_loss > hi) hi = RN.rd_loss; }
    printf("  %d scenes, %d rewinds, signal lost %.2f to %.2f\n", n, rews, lo, hi);
    ok(n == 40 && !same && !bad, "  every 8 bars another kept scene"); ok(seen == (2u | 8u | 32u | 128u), "  all of them, none that isn't there"); ok(rews > 1 && rews < 16, "  a REWIND now and then"); ok(hi > 0.4f && lo < 0.05f, "  the signal slips, and comes back");
    ok(!memcmp(im + 128, sc_im + 128, SC_LEN - 128) && erases == e, "  no scene changed, nothing written"); while (RN.rd_loss > 0.02f) run(100); shot("radio");
    { peak = 0; for (int i = 0; i < 700; i++) { RN.rd_slip = 1; block(); } shot("radio_slip"); }
    rn_page = PG_SCENE; key(2); ok(!kn[K_RADIO] && sc_q == 3, "a scene's key takes it back"); while (sc_q) block(); ok(sc_now == 3, "  and comes in"); run(100); ok(RN.rd_mix <= 0, "  clean again");
    { const uint32_t s = RN.seed; run(20000); ok(RN.seed == s && sc_now == 3, "  its chop on LOCK stays"); }
    rn_page = PG_RADIO; turn(2, 1); turn(6, 1); ok(!kn[K_RADIO], "PRESETS too"); turn(2, 1); turn(2, -1); ok(!kn[K_RADIO] && !rd_next, "left: off"); turn(2, 1); press(BTN_PLAY); run(2500); peak = 0; run(300); ok(peak < 60 && kn[K_RADIO], "stopped: silent, no hiss"); press(BTN_PLAY); ok(RN.play, "  PLAY: on again");
    { const int32_t at = (int32_t)sc_now; for (int i = 0; i < SC_N; i++) if (i + 1 != at) memset(sc_slot(i), 0, SC_ONE); run(60); ok(!kn[K_RADIO], "only one left: off the air"); } press(BTN_PLAY); run(300);
}
int main(int argc, char **argv)
{
    (void)argv;
    static const uint32_t IO[][2] = {{0x10000u, 0x60000u}, {0x1C00000u, 0x80000u}, {0x1EE0000u, 0x10000u}};
    for (int i = 0; i < 3; i++) mmap((void *)(uintptr_t)IO[i][0], IO[i][1], 3, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
    memset(nor, 0xFF, sizeof nor); fm1_ms = 1000; rn_day = argc > 1;
    rewind_(); radio_();
    printf("live_test: %d checks, %d failed\n", checks, fails); return fails != 0;
}
