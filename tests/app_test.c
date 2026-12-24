/* SPDX-License-Identifier: GPL-3.0-only
 * The whole firmware on the PC (app_host.py): it starts, plays, takes its panel and a MIDI clock; screens to look at. */
#include <stdio.h>
#include <sys/mman.h>
#define FM1_TICKS_PER_US 24u
#define MQ 64u
uint32_t sim_room = 0x40000u; static int writes;
int sim_erase(uint32_t o) { writes++; return 0; }
int sim_prog(uint32_t o, const uint8_t *p, uint32_t n) { writes++; return 0; }
int sim_read(uint32_t o, uint8_t *p, uint32_t n) { for (uint32_t i = 0; i < n; i++) p[i] = 0xFF; return 0; }
static uint16_t scr[240 * 240];
void sim_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p) { for (uint32_t r = 0; r < h; r++) for (uint32_t c = 0; c < w; c++) scr[(y + r) * 240 + x + c] = p[r * w + c]; }
static int fails, checks;
static void ok(int c, const char *what) { checks++; if (!c) { fails++; printf("FAIL %s\n", what); } }
static int32_t o[2 * RN_BLOCK]; static uint32_t q, peak;
static void run(uint32_t ms)
{
    for (uint32_t i = 0; i < ms * 441u / 320u; i++) {
        app_audio_block(o, RN_BLOCK, 0);
        for (int k = 0; k < 2 * RN_BLOCK; k++) { uint32_t a = (uint32_t)(o[k] < 0 ? -o[k] : o[k]); if (a > peak) peak = a; }
        q += 320; if (q >= 441u * 16u) { q -= 441u * 16u; app_frame(fm1_ms); }   /* (a frame moves the clock 16 ms) */
    }
}
static void press(uint32_t b) { fm1_in.buttons |= 1u << b; fm1_in.pressed |= 1u << b; run(40); fm1_in.buttons &= ~(1u << b); run(40); }
static void turn(uint32_t e, int n) { fm1_in.enc_steps[e] += n; run(40); }
static void shot(const char *n)
{
    char p[99]; run(80); sprintf(p, "build/%s.ppm", n); FILE *f = fopen(p, "wb"); fprintf(f, "P6 240 240 255\n");
    for (int i = 0; i < 240 * 240; i++) { uint16_t v = scr[i] >> 8 | scr[i] << 8; fputc((v >> 11) * 255 / 31, f); fputc((v >> 5 & 63) * 255 / 63, f); fputc((v & 31) * 255 / 31, f); } fclose(f);
}
int main(void)
{
    static const uint32_t IO[][2] = {{0x10000u, 0x60000u}, {0x1C00000u, 0x80000u}, {0x1EE0000u, 0x10000u}};
    for (int i = 0; i < 3; i++) mmap((void *)(uintptr_t)IO[i][0], IO[i][1], 3, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
    fm1_ms = 1000; app_boot_settings(); app_boot_storage(); app_boot_state(); app_master(1024);
    run(700); ok(peak == 0, "silent at power-on"); ok(rn_dec == RN_BLKS, "the 4-bit break unpacked");
    shot("start");
    fm1_in.notes = 1u << 4; run(60); ok(peak > 3000, "a white key plays its slice"); ok(RN.head == 2, "  A is slice 3"); fm1_in.notes = 0; run(60);
    press(BTN_PLAY); ok(RN.play, "PLAY"); run(1500); shot("straight");
    turn(2, 9); turn(3, 8); turn(4, 5); ok(kn[K_CHOP] == 9 && kn[K_ROLLS] == 8 && kn[K_GAPS] == 5, "KNOB 1-3"); run(900); shot("chopped");
    uint32_t sd = RN.seed; turn(1, 1); ok(RN.seed != sd, "ALGORITHM: the next chop");
    turn(0, 1); ok(rn_page == 1, "SELECT: SOUND"); turn(3, 1); run(40); ok(RN.data == rn_ram[1], "BITS 4"); shot("sound");
    turn(0, 1); turn(3, 12); turn(4, 4); ok(RN.sub_level == 12 && kn[K_BPM] == 134, "MIX"); shot("mix");
    static const uint8_t BK[4] = {1, 3, 5, 8};
    fm1_in.notes = 1u << BK[1]; run(100); ok(RN.h_stutter, "the second black key: STUTTER"); turn(2, 2); ok(RN.stutter_div == 3, "  KNOB 1 its rate"); shot("stutter"); fm1_in.notes = 0; run(60);
    /* a MIDI clock: 150 BPM, 3 bars */
    for (int i = 0; i < 10; i++) press(BTN_PLAY); 
    if (RN.play) press(BTN_PLAY);
    uint32_t t = 0, due = 0, bars0;
    midi_enqueue(0xFu | 0xFAu << 8, 1); 
    for (int i = 0; i < 96 * 3; i++) { midi_render_time = t += (uint32_t)(MF_TICKS_S * 60.0 / 150 / 24); midi_enqueue(0xFu | 0xF8u << 8, 1); midi_in_time[(mi_w - 1) % MQ] = t; midi_render_timed = 1; app_audio_block(o, RN_BLOCK, 0); if (!(i & 3)) app_frame(fm1_ms); }
    int bpm = 44100 * 60 * 64 / RN.f16; printf("clock: %d BPM, %u bars\n", bpm, RN.bars); ok(RN.play && RN.sync && bpm >= 149 && bpm <= 151, "follows a MIDI clock"); ok(RN.bars == 3 || RN.bars == 4, "  bar for bar");
    ok(!writes, "nothing written to the flash");
    printf("%d checks, %d failed\n", checks, fails); return fails != 0;
}
