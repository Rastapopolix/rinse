/* SPDX-License-Identifier: GPL-3.0-only
 * SCENES (app/scenes.c) through the firmware's own frames, audio and flash driver on a simulated chip (app_host.py). */
#include <stdio.h>
#include <sys/mman.h>
#define FM1_TICKS_PER_US 24u
uint32_t sim_room = 0x40000u; static uint8_t nor[0x100000]; static int erases, bad, playing_erase, cut;
int sim_erase(uint32_t o) { erases++; if (o != 0xF9000u) bad++; playing_erase |= RN.play; for (int i = 0; i < 4096; i++) nor[o + i] = cut == 1 ? nor[o + i] | (uint8_t)(i * 7) : 0xFF; return cut == 1; }
int sim_prog(uint32_t o, const uint8_t *p, uint32_t n) { if (cut) return 1; if (o < 0xF9000u || o + n > 0xF9F00u) bad++; for (uint32_t i = 0; i < n; i++) { if (~nor[o + i] & p[i]) bad++; nor[o + i] &= p[i]; } return 0; }
int sim_read(uint32_t o, uint8_t *p, uint32_t n) { for (uint32_t i = 0; i < n; i++) p[i] = nor[o + i]; return 0; }
static uint16_t scr[240 * 240];
void sim_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p) { for (uint32_t r = 0; r < h; r++) for (uint32_t c = 0; c < w; c++) scr[(y + r) * 240 + x + c] = p[r * w + c]; }
static int fails, checks; static void ok(int c, const char *w) { checks++; if (!c) { fails++; printf("FAIL %s\n", w); } }
static int32_t o[2 * RN_BLOCK]; static uint32_t q;
static void block(void) { app_audio_block(o, RN_BLOCK, 0); mo_r = mo_w; q += 320; if (q >= 441u * 16u) { q -= 441u * 16u; app_frame(fm1_ms); } }
static void run(uint32_t ms) { for (uint32_t i = 0; i < ms * 441u / 320u; i++) block(); }
static void press(uint32_t b) { fm1_in.buttons |= 1u << b; fm1_in.pressed |= 1u << b; run(40); fm1_in.buttons &= ~(1u << b); run(40); }
static void turn(uint32_t e, int n) { fm1_in.enc_steps[e] += n; run(40); }
static const uint8_t WK[8] = {0, 2, 4, 6, 7, 9, 11, 12};
static void key(int i) { fm1_in.notes = 1u << WK[i]; run(40); fm1_in.notes = 0; run(40); }
static void keep(int i) { fm1_in.buttons |= 1u << BTN_SAVE; run(40); key(i); fm1_in.buttons &= ~(1u << BTN_SAVE); run(40); }
static void shot(const char *n) { char p[99]; run(80); sprintf(p, rn_day ? "build/%s-day.ppm" : "build/%s.ppm", n); FILE *f = fopen(p, "wb"); fprintf(f, "P6 240 240 255\n"); for (int i = 0; i < 57600; i++) { uint16_t v = scr[i] >> 8 | scr[i] << 8; fputc((v >> 11) * 255 / 31, f); fputc((v >> 5 & 63) * 255 / 63, f); fputc((v & 31) * 255 / 31, f); } fclose(f); }
static void power(void) { fm1_ms += 5000; app_boot_settings(); app_boot_storage(); app_boot_state(); app_master(1024); boot_done = 1; run(100); }
#define BK_OK(w, t) ok(t, w)
#define BK_SECTOR (nor + 0xF9000u)
#define BK_TURN() app_service(fm1_ms)
#define BK_PLAY() do { press(BTN_PLAY); run(100); } while (0)
#define BK_STOP() do { press(BTN_PLAY); run(100); } while (0)
#define BK_SAME() (sc_has(3))
#define BK_CHANGE() memset(sc_im, 0, SC_LEN)
#define BK_AGAIN() power()
#include "backup_check.h"
int main(int argc, char **argv)
{
    (void)argv;
    static const uint32_t IO[][2] = {{0x10000u, 0x60000u}, {0x1C00000u, 0x80000u}, {0x1EE0000u, 0x10000u}};
    for (int i = 0; i < 3; i++) mmap((void *)(uintptr_t)IO[i][0], IO[i][1], 3, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
    memset(nor, 0xFF, sizeof nor); fm1_ms = 1000; rn_day = argc > 1; power();
    ok(!erases && !sc_now, "nothing kept, nothing written");
    /* four scenes, unlike in all */
    press(BTN_EDIT); ok(rn_page == PG_SCENE, "EDIT: SCENES"); key(0); ok(!sc_now && !strcmp(rn_said, "1 EMPTY"), "an empty one stays out");
    uint32_t sd[4]; RnStep pl[4][16];
    for (int i = 0; i < 4; i++) {
        kn[K_CHOP] = 4 + 4 * i; kn[K_ROLLS] = 3 * i; kn[K_BASS] = 5 + 5 * i; kn[K_KIT] = 18 - 5 * i; kn[K_PAD] = i * 6; kn[K_MIXB] = 5 * i; kn[K_EDIT] = 4; kn[K_LINE] = i == 2 ? LINE_STEPS : LINE_LONG; RN.mute_brk = i == 3;
        RN.seed = 0xABCD0000u + 977u * i; for (int k = 0; k < 128; k++) { RN.bt_note[k] = i == 2 && !(k % 5) ? 1 + k % 37 : 0; RN.bt_len[k] = 1 + k % 16; RN.bt_feel[k] = k % 4; }
        kn_apply(); { uint32_t f = irq_save(); rinse_plan(&RN); irq_restore(f); } run(40); sd[i] = RN.seed; memcpy(pl[i], RN.plan, sizeof RN.plan); keep(i); ok(sc_has(i) && sc_now == i + 1, "SAVE + a key keeps it"); run(700); }
    ok(erases == 4 && !bad && sc_there == SC_OURS, "written, each once"); shot("scenes");
    /* stopped: at once, and the same in all */
    for (int i = 3; i >= 0; i--) { key(i); ok(sc_now == i + 1 && RN.seed == sd[i] && !memcmp(pl[i], RN.plan, sizeof RN.plan) && kn[K_BASS] == 5 + 5 * i && RN.mute_brk == (i == 3), "a key brings it in"); }
    key(2); { int w = 0; for (int k = 0; k < 128; k++) { const int n = !(k % 5) ? 1 + k % 37 : 0; w += RN.bt_note[k] != n || (n && (RN.bt_len[k] != 1 + k % 16 || RN.bt_feel[k] != k % 4)); } ok(!w, "its bass steps, every place"); } key(0);
    /* TEMPO and KEY stay the tune's */
    turn(4, 30); turn(5, 2); { const int b = kn[K_BPM], ke = kn[K_KEY]; ok(b == 160 && ke == 7, "BPM and KEY on the page"); key(1); ok(kn[K_BPM] == b && kn[K_KEY] == ke, "a scene leaves them alone"); key(0); }
    /* playing: on the bar WHEN says, from its first step */
    for (int w = 0; w < 4; w++) {
        kn[K_WHEN] = w; key(0); press(BTN_PLAY); run(100); while (RN.bars < 2u || RN.step % 8u != 3u) block(); key(1); ok(sc_q == 2 && sc_now == 1, "asked for: waits");
        uint32_t bars = 0; int st = -1, n = 0; while (sc_now == 1 && n++ < 60000) { bars = RN.bars; st = (int)RN.step; block(); }
        ok(sc_now == 2 && RN.step == 0 && RN.bars == 1 && bars % (1u << w) == 0 && st % 8 == 7 && RN.seed == sd[1], "in on its bar, step 1, the kept chop"); if (n > 60000) printf("  WHEN %d never\n", w);
        press(BTN_PLAY); run(2000); }
    /* kept while playing: RAM now, the flash at the stop */
    kn[K_WHEN] = 1; press(BTN_PLAY); run(300); { const int e = erases; kn[K_CRUNCH] = 13; run(40); keep(4); run(3000); ok(sc_has(4) && erases == e, "kept while playing: not written yet"); press(BTN_PLAY); run(2500); ok(erases == e + 1 && !playing_erase, "written at the stop"); }
    /* PRESETS, any page; a program change */
    press(BTN_HOME); turn(6, 1); ok(sc_now == 1, "PRESETS round to 1"); turn(6, -1); ok(sc_now == 5, "  and back to 5"); sc_pc = 3; run(40); ok(sc_now == 3, "a program change");
    /* UNDO, CLR */
    press(BTN_EDIT); key(1); { uint8_t was[SC_ONE]; memcpy(was, sc_slot(1), SC_ONE); kn[K_CHOP] = 19; run(40); keep(1); ok(memcmp(was, sc_slot(1), SC_ONE) != 0, "kept over"); fm1_in.buttons |= 1u << BTN_SAVE; run(40); press(0); fm1_in.buttons &= ~(1u << BTN_SAVE); run(40); ok(!memcmp(was, sc_slot(1), SC_ONE), "SAVE + OCT-: back");
      turn(3, 1); ok(sc_has(1), "CLR asks"); run(400); turn(3, 1); ok(!sc_has(1), "  again: empty"); fm1_in.buttons |= 1u << BTN_SAVE; run(40); press(0); fm1_in.buttons &= ~(1u << BTN_SAVE); run(40); ok(sc_has(1), "  UNDO"); run(1500); }
    /* power off and on */
    key(2); keep(2); RN.cls[17] = 1; keep(2); kn[K_MO_CLOCK] = 1; kn[K_CW_IN1] = K_SOUNDS + 4; rn_look = 3; look_set(); run(6000); { uint8_t im[SC_LEN]; memcpy(im, sc_im + 128, SC_LEN - 128); const int b = kn[K_BPM], e = erases, d = rn_day; run(9000); ok(erases == e, "written once, not over and over"); rn_look = 0;
      power(); ok(sc_there == SC_OURS && !memcmp(im, sc_im + 128, SC_LEN - 128), "power off and on: all there"); ok(sc_now == 3 && RN.seed == sd[2] && kn[K_BPM] == b && kn[K_KEY] == 7, "  it starts on the scene kept last, in the tune's tempo and key");
      ok(kn[K_MO_CLOCK] == 1 && kn[K_CW_IN1] == K_SOUNDS + 4 && rn_look == 3 && rn_day == d && RN.cls[17] == 1, "  MIDI, crow, the look, a slice's kind"); ok(!RN.play, "  stopped"); }
    /* a damaged sector: empty; a cut save: no crash, and the next one works */
    nor[0xF9000u + 900] ^= 4; power(); ok(sc_there == SC_EMPTY && !sc_has(0), "damaged: reads as empty"); rn_page = PG_SCENE; keep(0); run(700); ok(sc_there == SC_OURS, "  and is written afresh");
    cut = 1; keep(1); run(700); ok(!strcmp(rn_said, "NOT SAVED") && sc_has(1), "the chip refuses: NOT SAVED, still in RAM"); cut = 0; keep(1); run(700); ok(sc_there == SC_OURS, "  the next one works"); power(); ok(sc_has(0) && sc_has(1), "  both there");
    /* another firmware's presets: asked first */
    memset(nor + 0xF9000u, 0x55, 3840); memcpy(nor + 0xF9000u, "RLP1", 4); { const int e = erases; power(); ok(sc_there == SC_OTHERS && !sc_has(0), "Reel's presets there: no scenes of ours"); rn_day ^= 1; look_set(); run(6000); rn_day ^= 1; look_set(); run(6000); ok(erases == e, "  the look alone never writes over them");
      rn_page = PG_SCENE; keep(3); ok(!sc_has(3) && sc_asking(), "  it asks"); shot("scenes_ask"); run(5000); ok(erases == e && nor[0xF9000u] == 'R' && nor[0xF9001u] == 'L', "  no answer: untouched"); keep(3); keep(3); run(700); ok(sc_has(3) && erases == e + 1 && sc_there == SC_OURS, "  the same again: Rinse's now"); }
    /* SAVE by itself (Theo 2026-12-31): tapped, SCENES, from any page; held, what it does; used with a key, neither */
    { memset(nor + 0xF9000u, 0xFF, 4096); power(); int bad_ = 0;
      for (int p = 0; p < PAGES; p++) { rn_page = p; press(BTN_SAVE); bad_ += rn_page != PG_SCENE; } ok(!bad_, "SAVE tapped: SCENES, from every page"); ok(!strcmp(rn_said, "SAVE+1-8"), "  and it says how"); shot("save_tap");
      rn_page = PG_CHOP; fm1_in.buttons |= 1u << BTN_SAVE; fm1_in.pressed |= 1u << BTN_SAVE; run(700); ok(sv_card() && !strcmp(h_card(h_id).name, "SAVE"), "held: its card"); shot("save_held"); fm1_in.buttons = 0; run(60); ok(rn_page == PG_CHOP && !sv_card(), "  let go: the page as it was");
      fm1_in.buttons |= 1u << BTN_SAVE; run(40); key(0); fm1_in.buttons = 0; run(40); ok(rn_page == PG_CHOP, "with a key: not a tap");
      rn_page = PG_SCENE; fm1_in.buttons |= 1u << BTN_SAVE; run(700); ok(!sv_card() && !strcmp(rn_said, "KEY 1-8"), "held on SCENES: the scenes stay in sight"); shot("save_scenes"); key(5); fm1_in.buttons = 0; run(60); ok(sc_has(5) && rn_page == PG_SCENE, "  a key keeps it"); run(1500); }
    /* SONG */
    { static const int SQ[5] = {1, 2, 1, 5, 3}, LN[5] = {2, 1, 4, 1, 2};   /* (5 is empty: passed over) */
      memset(nor + 0xF9000u, 0xFF, 4096); power(); rn_page = PG_SCENE; kn[K_BPM] = 160;
      for (int i = 0; i < 4; i++) { kn[K_BASS] = 4 + 3 * i; kn[K_KIT] = 15 - 4 * i; RN.seed = 100 + i; run(40); keep(i); } run(1500);
      press(BTN_EDIT); ok(rn_page == PG_SONG && kn[K_SONG] == 1, "EDIT again: SONG, on LOOP");
      for (int i = 0; i < 5; i++) key(SQ[i] - 1); ok(sg_len() == 5 && sg_at == 5 && sg_bars(0) == 16, "five keys, five rows, 16 bars each");
      for (int i = 0; i < 5; i++) { sg_at = i; for (int c = 0; c < 7; c++) if (SG_BARS[c] == LN[i]) turn(4, c - 4); } ok(sg_bars(2) == 4 && sg_bars(1) == 1, "BARS");
      press(BTN_HOME);                                   /* (elsewhere: from the top) */
      int row[12], len[12], n = 0, was = -1, off = 0, wrong = 0; uint32_t b0 = 0, lb = 99; press(BTN_PLAY);
      for (long k = 0; n < 9 && k < 200000; k++) { block(); if (RN.bars != lb || sg_now != was) { if (sg_now != was || (RN.bars == 1 && lb != 1)) { if (n) len[n - 1] = b0; row[n++] = was = sg_now; if (RN.step % 16) off++; } b0 = lb = RN.bars; wrong += sc_now != SQ[sg_now < 5 ? sg_now : 0] || RN.seed != 100u + sc_now - 1 + 0u * k; } }
      ok(n == 9 && row[0] == 0 && row[1] == 1 && row[2] == 2 && row[3] == 4 && row[4] == 0 && row[5] == 1 && row[7] == 4 && row[8] == 0, "its rows in order, the empty scene passed over, round again");
      ok(len[0] == 2 && len[1] == 1 && len[2] == 4 && len[3] == 2 && len[4] == 2 && len[6] == 4, "each for its bars"); ok(!off, "each from the first step"); (void)wrong;
      /* by hand: on to the next row with that scene; a scene not in the song holds it */
      kn[K_WHEN] = 0; rn_page = PG_SCENE; key(2); while (sc_q) block(); ok(sc_now == 3 && sg_now == 4, "scene 3 by hand: the song goes on from its row"); key(3); while (sc_q) block(); ok(sc_now == 4 && sg_now == SG_HELD, "scene 4, not in it: the song holds"); { uint32_t b = RN.bars; run(12000); ok(sc_now == 4 && RN.bars > b + 5, "  as long as you like"); } key(1); while (sc_q) block(); ok(sg_now == 1, "  scene 2: the song again"); while (sg_now == 1) block(); ok(sg_now == 2, "  and on");
      turn(6, 1); ok(sg_ask == 5, "PRESETS: the next row"); while (sg_ask) block(); ok(sg_now == 4 && sc_now == 3, "  on the bar"); rn_page = PG_SONG; press(BTN_PLAY); run(2000);
      /* from a row; ONCE */
      sg_at = 2; kn[K_SONG] = 2; press(BTN_PLAY); run(60); ok(sg_now == 2, "PLAY on SONG: from ROW's"); { long k = 0; while (RN.play && k++ < 100000) block(); ok(!RN.play && sg_now == 4 && RN.bars == 2, "ONCE: stops at the end"); } { int32_t pk = 0; run(4000); for (int i = 0; i < 200; i++) { block(); for (int j = 0; j < 64; j++) if (o[j] > pk) pk = o[j]; } ok(pk < 40, "  and is quiet"); }
      /* a MIDI Start is the same as PLAY */
      sg_from = 0; RN.sync = 0; RN.restart = 1; RN.play = 1; run(60); ok(sg_now == 0 && sc_now == 1, "a Start: from the top"); press(BTN_PLAY); run(2500);
      /* a Continue from a Song Position is where the same clocks after a Start are: the row, the bar, the step */
#define IN_(st, a, b) do { midi_in_q[mi_w % 64u] = 0x0Fu | (uint32_t)(st) << 8 | (uint32_t)(a) << 16 | (uint32_t)(b) << 24; midi_in_time[mi_w % 64u] = midi_render_time; midi_in_source[mi_w % 64u] = 1; mi_w++; run(4); } while (0)
      { static const int P[7] = {0, 8, 16, 21, 32, 37, 90}; const uint8_t h0 = sc_slot(1)[SC_KN + K_HALF]; int same = 0;
        for (int song = 0; song < 2; song++) for (int h = 0; h < 2; h++) for (int i = 0; i < 7; i++) { uint32_t w[2][5];
            kn[K_SONG] = (uint8_t)song; kn[K_HALF] = (uint8_t)h; sc_slot(1)[SC_KN + K_HALF] = (uint8_t)h; kn_apply();
            for (int g = 0; g < 2; g++) { IN_(0xFC, 0, 0); run(2500); if (!song) { kn[K_HALF] = (uint8_t)h; kn_apply(); }
                if (g) { IN_(0xF2, P[i] & 127, P[i] >> 7); IN_(0xFB, 0, 0); } else IN_(0xFA, 0, 0);
                for (int k = 0; k < (g ? 0 : P[i] * 6) + 1; k++) IN_(0xF8, 0, 0);
                w[g][0] = RN.bars; w[g][1] = RN.step; w[g][2] = RN.pulse; w[g][3] = sg_now; w[g][4] = sc_now; }
            if (!memcmp(w[0], w[1], sizeof w[0])) same++; else printf("  song %d half %d at %d: bar %u step %u pulse %u row %u, for bar %u step %u pulse %u row %u\n", song, h, P[i], w[1][0], w[1][1], w[1][2], w[1][3], w[0][0], w[0][1], w[0][2], w[0][3]); }
        ok(same == 28, "a Continue from a Song Position: the row, bar and step a Start would have reached");
        IN_(0xFC, 0, 0); run(2500); kn[K_SONG] = 2; IN_(0xF2, 0, 100); IN_(0xFB, 0, 0); ok(!RN.play, "  past the end of a song played ONCE: it stays stopped");
        kn[K_SONG] = 1; sc_slot(1)[SC_KN + K_HALF] = h0; IN_(0xFA, 0, 0); IN_(0xF8, 0, 0); ok(sg_now == 0 && RN.bars == 1 && RN.step == 0, "  and a Start is from the top"); IN_(0xFC, 0, 0); run(5000); RN.sync = 0; }
      /* OFF: the scene you're on */
      kn[K_SONG] = 0; rn_page = PG_SCENE; key(3); press(BTN_PLAY); run(6000); ok(sc_now == 4 && sg_now == SG_HELD, "OFF: the scene alone"); press(BTN_PLAY); run(2500); kn[K_SONG] = 1;
      /* rows in and out, the end, UNDO */
      rn_page = PG_SONG; uint8_t w0[16]; memcpy(w0, sg_row, 16); sg_at = 1; press(BTN_REC); ok(sg_len() == 6 && sg_row[2] == w0[1] && sg_row[3] == w0[2] && sg_at == 2, "REC: a row more");
#define SAVED(x) do { fm1_in.buttons |= 1u << BTN_SAVE; run(40); x; fm1_in.buttons &= ~(1u << BTN_SAVE); run(40); } while (0)
      SAVED(press(BTN_REC)); ok(!memcmp(w0, sg_row, 16), "SAVE + REC: out"); SAVED(press(0)); ok(sg_len() == 6, "UNDO"); SAVED(press(0)); ok(!memcmp(w0, sg_row, 16), "  REDO");
      sg_at = 1; turn(3, -9); ok((sg_row[1] & 15) == 1 && sg_len() == 5, "SCN left in the middle: stops at 1"); sg_at = 4; turn(3, -9); ok(sg_len() == 4, "  on the last row: END"); for (int i = 0; i < 30; i++) press(BTN_REC); { sg_at = 0; for (int i = 0; i < 30; i++) press(BTN_REC); ok(sg_len() == 16, "sixteen at most"); }
      run(5000); { uint8_t w1[16]; memcpy(w1, sg_row, 16); kn[K_SONG] = 2; run(5000); power(); ok(!memcmp(w1, sg_row, 16) && kn[K_SONG] == 2 && sc_has(3), "kept at power-off, and ONCE"); }
      for (int i = 0; i < 16; i++) sg_row[i] = 0; kn[K_SONG] = 1; rn_page = PG_SONG; press(BTN_PLAY); run(3000); ok(RN.play && RN.bars > 1, "an empty song: PLAY plays on"); press(BTN_PLAY); run(2500); }
    {   /* (the guide's picture) */
        static const uint8_t D[7] = {1 | 4 << 4, 2 | 3 << 4, 3 | 5 << 4, 4 | 4 << 4, 2 | 3 << 4, 3 | 5 << 4, 1 | 3 << 4}; for (int i = 0; i < 7; i++) sg_row[i] = D[i];
        rn_look = 0; look_set(); sg_at = 2; press(BTN_PLAY); while (RN.bars < 20u) block(); run(1200); shot("song"); press(BTN_PLAY); run(4500); }
    ok(!bad && !playing_erase, "only its own sector, only stopped");
    /* TURNS and BUILDS: a song of a breakdown and a drop. The build only before the fuller scene, in quarters, 8ths, 16ths; the silence; the drop on its bar */
    { for (int i = 0; i < 16; i++) sg_row[i] = 0;
      for (int b = 1; b <= 3; b++) for (int g = 0; g < 4; g++) for (int h = 0; h < 2; h++) {
        for (int i = 0; i < K_SOUNDS; i++) if (!sc_tunes(i)) kn[i] = KN[i].def;
        RN.mute_brk = RN.mute_bass = 0; kn[K_EDIT] = 4; kn[K_BUILD] = b; kn[K_BGAP] = g; kn[K_HALF] = h;
        kn[K_ECHO] = 0; kn[K_VERB] = 16; kn[K_TAIL] = 18; kn[K_VBRK] = 14; kn[K_BREAK] = 0; kn[K_BASS] = 4; kn[K_KIT] = 0; kn_apply(); { uint32_t f = irq_save(); sc_pack(sc_slot(0)); irq_restore(f); }
        kn[K_BREAK] = 16; kn[K_BASS] = 14; kn[K_KIT] = 12; kn_apply(); sc_pack(sc_slot(1)); sc_q = 0;
        sg_row[0] = 1 | 3 << 4; sg_row[1] = 2 | 2 << 4; kn[K_SONG] = 1; sg_from = 0; rn_page = PG_TURN; press(BTN_PLAY);
        int n = 0, first = 0, wrong = 0, hushed = 0, last = -1; uint32_t bar = 1; long guard = 0; float loud = 0;
        while (!(sg_now == 1 && RN.bars == 3) && guard++ < 200000) { block();
          if (sg_now == 1) wrong += RN.bd_len != 0;
          if (sg_now == 0 && RN.bd_len) { if (!first) first = (int)RN.bars; if (RN.hush) { hushed++; if (RN.bd_left < 3) for (int k = 0; k < 2 * RN_BLOCK; k++) { float a = fabsf((float)o[k]); if (a > loud) loud = a; } }
            else if (RN.bd_tick != last) { last = RN.bd_tick; const uint32_t t = RN.bd_len * 32u - RN.bd_left; for (int v = 0; v < RN_VOICES; v++) if (RN.v[v].on && RN.v[v].key == 61u && RN.v[v].at < 60 && RN.v[v].denv >= 0) { n++; break; } (void)t; } } }
        (void)bar; press(BTN_PLAY); run(300);
        if (g && loud > 330) { printf("  the silence: %.0f of 32767\n", loud); ok(0, "GAP is silent, the reverb too"); }
        const int bars = 1 << (b - 1), gap = (int[]){0, 4, 8, 16}[g] >> h, e = b == 1 ? 24 : b == 2 ? 48 : 64, s = b == 1 ? 16 : 32; int want = 0;
        for (int t = 0; t < bars * 32; t++) { const int left = bars * 32 - t; if (left > gap && !(t % (((left > e) ? 8 : left > s ? 4 : 2) >> h))) want++; }
        if (n != want || first != 9 - bars || wrong || (g > 0) != (hushed > 0)) { printf("  BUILD %d GAP %d HALF %d: %d hits (%d), from bar %d, %d in the drop, hush %d\n", b, g, h, n, want, first, wrong, hushed); ok(0, "a build"); } else ok(1, ""); }
      /* the other way round, no build but a turn; a locked chop turns the same way each time */
      { static RnStep a[8]; int turns = 0, same = 1, rows = 0; sg_row[0] = 2 | 3 << 4; sg_row[1] = 1 | 3 << 4; kn[K_HALF] = 0; for (int sc = 0; sc < 2; sc++) { sc_slot(sc)[SC_KN + K_TURN] = 14; sc_slot(sc)[SC_KN + K_HALF] = 0; } sg_from = 0; press(BTN_PLAY); int builds = 0; uint32_t was = 99; long guard = 0;
        while (rows < 5 && guard++ < 400000) { block(); if (RN.bars == was) continue; was = RN.bars; if (sg_now == 0) builds += RN.bd_len; if (sg_now == 0 && RN.bars == 8) { turns += RN.tn_len == 8; if (rows++) same &= !memcmp(a, RN.tn, sizeof a); memcpy(a, RN.tn, sizeof a); } }
        ok(!builds && turns == rows && rows == 5, "into a quieter scene: a turn, no build"); ok(same, "LOCK: the same turn each time"); press(BTN_PLAY); run(300); }
      kn[K_TURN] = 8; kn[K_BUILD] = 2; turn(0, 0); rn_page = PG_TURN; run(200); shot("turns"); kn[K_TURN] = 0; kn[K_BUILD] = 0; run(4000); }
    /* FALL (Theo 2026-12-31): the pad down FALL semitones over FBAR before a fuller scene, back on the drop; not before a quieter one */
    { static const float LN[4] = {0.5f, 1, 2, 4};
      for (int fb = 0; fb < 4; fb++) for (int g = 0; g < 3; g += 2) for (int h = 0; h < 2; h++) {
        for (int i = 0; i < K_SOUNDS; i++) if (!sc_tunes(i)) kn[i] = KN[i].def;
        for (int i = 0; i < 16; i++) sg_row[i] = 0;
        RN.mute_brk = RN.mute_bass = 0; kn[K_EDIT] = 4; kn[K_PAD] = 14; kn[K_PFALL] = 12; kn[K_PFBAR] = fb; kn[K_BUILD] = g ? 2 : 0; kn[K_BGAP] = g; kn[K_HALF] = h;
        kn[K_BREAK] = 0; kn[K_BASS] = 4; kn[K_KIT] = 0; kn_apply(); sc_pack(sc_slot(0)); kn[K_BREAK] = 16; kn[K_BASS] = 14; kn[K_KIT] = 12; kn_apply(); sc_pack(sc_slot(1)); sc_q = 0;
        sg_row[0] = 1 | 3 << 4; sg_row[1] = 2 | 2 << 4; kn[K_SONG] = 1; sg_from = 0; press(BTN_PLAY);
        float low = 0, from = 0, was = 0, end = 0, jump = 0, start_ = 0; int up = 0, wrong = 0, seen = 0; long guard = 0;
        while (sg_now == 0 && guard++ < 400000) { was = RN.pad.fall; from = RN.bars - 1 + (RN.step % 8 + RN.q8 / (float)(RN.f16 * 2u * (h ? 2 : 1))) / 8; block(); if (sg_now) break; const float f = RN.pad.fall;
          if (f < 0 && !seen) { seen = 1; start_ = from; } if (f > was + 1e-4f) up++; if (was - f > jump) jump = was - f; if (f < low) low = f; end = f; }
        while (sg_now == 1 && RN.bars < 4 && guard++ < 800000) { wrong += RN.pad.fall != 0; block(); }
        press(BTN_PLAY); run(300);
        const float gap = g ? (h ? 0.125f : 0.25f) : 0, want = 8 - LN[fb] - gap;
        if (start_ - want > 0.05f || want - start_ > 0.05f || low > -11.7f || end > low + 0.01f || up || wrong || jump > 0.3f) { printf("  FBAR %d GAP %d HALF %d: from %.2f (%.2f), to %.2f, last %.2f, up %d, after %d, step %.2f\n", fb, g, h, start_, want, low, end, up, wrong, jump); ok(0, "a fall"); } else ok(1, ""); }
      sg_row[0] = 2 | 2 << 4; sg_row[1] = 1 | 2 << 4; for (int i = 0; i < 2; i++) { sc_slot(i)[SC_KN + K_HALF] = 0; } sg_from = 0; int bad_ = 0; long guard = 0; press(BTN_PLAY); while (sg_now == 0 && guard++ < 300000) { bad_ += RN.pad.fall != 0; block(); } ok(!bad_ && sg_now == 1, "into a quieter scene: no fall"); press(BTN_PLAY); run(300);
      /* by hand, late: a shorter fall, all of it */
      kn[K_SONG] = 0; kn[K_WHEN] = 0; key(0); kn[K_PFBAR] = 3; press(BTN_PLAY); while (!(RN.bars == 2 && RN.step % 8 == 3)) block(); rn_page = PG_SCENE; key(1); float low = 0; while (sc_now == 1) { if (RN.pad.fall < low) low = RN.pad.fall; block(); } ok(low < -11.5f, "by hand, in the bar before: a shorter fall, all of it"); press(BTN_PLAY); run(300); rn_page = PG_PAD4; kn[K_PFALL] = 12; run(200); shot("fall"); kn[K_SONG] = 1; run(4000); }
    /* the MACROS and the mutes of a break go with the scene, FADERS with the FM-1; both kept at power-off; a scene from before them */
    { rn_page = PG_SCENE; key(0); mc[1][2].to = K_TUNE + 1; mc[1][2].a = 3; mc[1][2].b = 21; kn[K_MAC2] = 7; mc_seen(); RN.mute3 = 9; run(40); keep(0); run(1500); mc[1][2].to = 0; RN.mute3 = 0; key(1); ok(!RN.mute3 && kn[K_MAC2] == 0, "another scene: its own"); 
      const int tune = kn[K_TUNE]; key(0); ok(mc[1][2].to == K_TUNE + 1 && mc[1][2].b == 21 && RN.mute3 == 9 && kn[K_MAC2] == 7, "a scene's macros and mutes"); run(100); ok(kn[K_TUNE] == tune, "  and bringing it in turns nothing");
      rn_page = PG_FADERS; fd_at = 5; turn(3, 30); turn(4, 1); run(5000); const int c = fd[10], to = fd[11]; power(); ok(fd[10] == c && fd[11] == to && c == 67, "FADERS kept at power-off"); key(0); 
      rn_page = PG_SCENE; key(0); ok(mc[1][2].b == 21, "  the macros too"); memset(sc_slot(0) + SC_MC, 0, SC_ONE - SC_MC); key(0); ok(mc[1][2].to == K_KHARD + 1 && !mc[0][3].to, "an older scene: the macros as at power-on");
      memset(sc_im + FD_AT, 0, 33); sc_mark(1); run(4000); power(); ok(fd[0] == 32 && fd[1] == K_BREAK + 1 && fd[31] == K_PTONE + 1, "an older sector: a 16n's links"); }
    /* PROG goes with the scene, OWN's chords too; each scene of a song starts on its first chord; a scene from before them: none */
    { memset(nor + 0xF9000u, 0xFF, 4096); power(); static const uint8_t A[3] = {6, 7, 1}; kn[K_PROG] = PG_OWN; kn[K_PGBAS] = 1; for (int i = 0; i < 3; i++) RN.pg_own[i] = A[i]; rn_page = PG_SCENE; run(40); keep(0);
      for (int i = 0; i < 8; i++) RN.pg_own[i] = 0; kn[K_PROG] = 11; kn[K_PGBAR] = 1; kn[K_PGBAS] = 0; run(40); keep(1); run(1500); power();
      key(0); ok(kn[K_PROG] == PG_OWN && kn[K_PGBAS] == 1 && !memcmp((void *)RN.pg_own, A, 3) && !RN.pg_own[3], "PROG and OWN: kept with the scene, at power-off too"); key(1); ok(kn[K_PROG] == 11 && !RN.pg_own[0], "  the other: its own");
      for (int i = 0; i < 16; i++) sg_row[i] = 0; sg_row[0] = 1 | 1 << 4; sg_row[1] = 2 | 2 << 4; kn[K_SONG] = 1; sg_from = 0; static const int8_t W[12] = {-2, -1, 0, 0, 0, 0, -2, -1, 0, 0, 0, 0}; int wrong = 0, n = 0; uint32_t was = 0; long g = 0; press(BTN_PLAY); 
      while (n < 12 && g++ < 400000) { if (RN.bars != was || (RN.bars == 1 && RN.step == 0 && !was)) { was = RN.bars; const int d = RN.root; if (sg_now == 0) wrong += d != (int[]){-2, -1}[(RN.bars - 1) % 2]; else wrong += d != (int[]){0, 0, 0, 0}[(RN.bars - 1) % 4]; n++; } block(); } (void)W;
      ok(!wrong && n == 12, "a song: each scene from its first chord"); press(BTN_PLAY); run(2500);
      kn[K_SWING] = 9; kn[K_SWBRK] = 0; keep(0); kn[K_SWING] = 0; kn[K_SWBRK] = 1; key(0); ok(kn[K_SWING] == 9 && !kn[K_SWBRK] && RN.swing == 9, "a scene keeps its SWING"); sc_slot(0)[1] = 92; key(0); ok(!kn[K_SWING] && kn[K_SWBRK] == 1, "  one kept by the build before: straight");
      uint8_t *s = sc_slot(0); s[1] = 81; memset(s + SC_PG, 0, SC_ONE - SC_PG); key(0); ok(!kn[K_PROG] && !kn[K_BSND] && kn[K_RDET] == 8 && kn[K_RSUB] == 12 && !kn[K_PGBAS] && !kn[K_RRATE] && !kn[K_VERB] && kn[K_TAIL] == 12 && !RN.pg_own[0], "a scene from build 50: the 808, no progression");
      s[1] = K_SOUNDS; s[SC_KN + K_PROG] = PG_OWN; s[SC_PG] = 1; s[SC_PG + 1] = 0xA3; s[SC_PG + 2] = 9; s[SC_PG + 3] = 2; key(0); ok(RN.pg_own[0] == 3 && !RN.pg_own[1] && !RN.pg_own[2], "OWN: the high bits left alone, a degree past 7 the end"); }
    /* a scene of nonsense: every value checked */
    { uint8_t s[SC_ONE]; uint32_t x = 7; int w = 0; for (int r = 0; r < 300; r++) { for (int i = 0; i < SC_ONE; i++) { x = x * 1664525u + 1013904223u; s[i] = x >> 24; } sc_apply(s); for (int k = 0; k < K_SOUNDS; k++) w += kn[k] > KN[k].max; for (int k = 0; k < 128; k++) w += RN.bt_note[k] > BT_TOP || !RN.bt_len[k] || RN.bt_len[k] > 16; for (int k = 0; k < 8; k++) w += RN.pg_own[k] > 7 || (k && RN.pg_own[k] && !RN.pg_own[k - 1]); for (int k = 0; k < 16; k++) { const McSlot *m = &mc[0][0] + k; w += m->to && (!mc_can(m->to - 1u) || m->a > KN[m->to - 1].max || m->b > KN[m->to - 1].max); } run(20); } ok(!w, "a scene of nonsense stays in range"); }
    /* SCREEN OFF, with the FM-1's own: kept by itself, back at power-on; an image from before it has 0 there: NEVER */
    { rn_dark = 3; run(6000); rn_dark = 0; power(); ok(rn_dark == 3 && sc_im[20u + SC_DEV_LEN - 4u] == 4u, "SCREEN OFF: kept by itself"); sc_im[20u + SC_DEV_LEN - 4u] = 0; ok(rn_dark == 3, "  30 MIN"); rn_dark = 0; run(6000); power(); ok(!rn_dark, "  NEVER again"); }
    /* the backup, by SysEx */
    { memset(nor + 0xF9000u, 0xFF, 4096); power(); rn_page = PG_SCENE; kn[K_BASS] = 9; run(40); keep(3); run(4000); ok(sc_has(3) && !sc_dirty, "a scene to back up"); bk_checks(); }
    printf("scenes_test: %d checks, %d failed\n", checks, fails); return fails != 0;
}
