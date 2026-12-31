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
static uint32_t outq[20000]; static int out_n; static char crow_t[60000]; static int crow_n;
static void run(uint32_t ms)
{
    for (uint32_t i = 0; i < ms * 441u / 320u; i++) {
        app_audio_block(o, RN_BLOCK, 0);
        for (int k = 0; k < 2 * RN_BLOCK; k++) { uint32_t a = (uint32_t)(o[k] < 0 ? -o[k] : o[k]); if (a > peak) peak = a; }
        for (; mo_r != mo_w; mo_r++) if (out_n < 20000) outq[out_n++] = midi_out_q[mo_r % MQ];
        if (crow_wants() && crow_n < 59000) crow_n += crow_take((uint8_t *)crow_t + crow_n, 64);
        q += 320; if (q >= 441u * 16u) { q -= 441u * 16u; app_frame(fm1_ms); }   /* (a frame moves the clock 16 ms) */
    }
}
static void press(uint32_t b) { fm1_in.buttons |= 1u << b; fm1_in.pressed |= 1u << b; run(40); fm1_in.buttons &= ~(1u << b); run(40); }
static void turn(uint32_t e, int n) { fm1_in.enc_steps[e] += n; run(40); }
static void shot(const char *n)
{
    char p[99]; run(80); sprintf(p, rn_day ? "build/%s-day.ppm" : "build/%s.ppm", n); FILE *f = fopen(p, "wb"); fprintf(f, "P6 240 240 255\n");
    for (int i = 0; i < 240 * 240; i++) { uint16_t v = scr[i] >> 8 | scr[i] << 8; fputc((v >> 11) * 255 / 31, f); fputc((v >> 5 & 63) * 255 / 63, f); fputc((v & 31) * 255 / 31, f); } fclose(f);
}
int main(int argc, char **argv)
{
    (void)argv;
    static const uint32_t IO[][2] = {{0x10000u, 0x60000u}, {0x1C00000u, 0x80000u}, {0x1EE0000u, 0x10000u}};
    for (int i = 0; i < 3; i++) mmap((void *)(uintptr_t)IO[i][0], IO[i][1], 3, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
    fm1_ms = 1000; app_boot_settings(); app_boot_storage(); rn_day = argc > 1; app_boot_state(); app_master(1024);
    app_audio_block(o, RN_BLOCK, 0); ok(!peak, "silent at power-on");
    /* the power-on: the logo's inks only, the chopped slices, the logo; it ends by itself, or at any touch, and never holds a key back */
enum { PINK_ = 0xD6FA, HOT_ = 0x9EF7, DIM_PINK_ = 0xCEA9 };    /* (as the canvas holds them) */
#define POWER_ON() do { boot_ms = 0; boot_done = 0; run(20); } while (0)
#define TO(ms) while (!boot_done && fm1_ms - boot_ms < (ms)) run(5)
    run(20); ok(!boot_done, "a power-on");
    { int on = 0, whole = 0, odd = 0, i;
      TO(700); shot("boot-1"); for (i = 0; i < 57600; i++) { on += scr[i] == PINK_; odd += scr[i] && scr[i] != PINK_ && scr[i] != HOT_ && scr[i] != DIM_PINK_; }
      TO(1450); shot("boot-2"); TO(1850); shot("boot-3"); for (i = 0; i < 57600; i++) { whole += scr[i] == PINK_; odd += scr[i] && scr[i] != PINK_ && scr[i] != HOT_ && scr[i] != DIM_PINK_; }
      ok(on > 3000 && whole > on * 3 / 2 && !odd, "  slices land, then the whole logo, in its ink");
      TO(2100); shot("boot-4"); TO(2400); ok(boot_done && fm1_ms - boot_ms < 2400u, "  it ends by itself in 2.3 s"); }
    POWER_ON(); ok(!boot_done, "  again"); fm1_in.notes = 1u; run(60); ok(boot_done && peak > 500, "  a key ends it, and sounds"); fm1_in.notes = 0; run(1500);
    POWER_ON(); turn(3, 1); ok(boot_done && kn[K_ROLLS] == 1, "  a knob ends it, and turns"); turn(3, -1);
    POWER_ON(); press(BTN_PLAY); ok(boot_done && RN.play, "  PLAY ends it, and plays"); press(BTN_PLAY); run(4000); peak = 0;
    run(700); ok(peak == 0, "silent when nothing plays"); ok(rn_have == 3 && rn_dec == 3 * RN_BLKS, "three breaks in RAM");
    shot("start");
    fm1_in.notes = 1u << 4; run(60); ok(peak > 3000, "a white key plays its slice"); ok(RN.head == 2, "  A is slice 3"); fm1_in.notes = 0; run(60);
    press(BTN_PLAY); ok(RN.play, "PLAY"); run(1500); shot("straight");
    turn(2, 9); turn(3, 8); turn(4, 5); ok(kn[K_CHOP] == 9 && kn[K_ROLLS] == 8 && kn[K_GAPS] == 5, "KNOB 1-3"); run(900); shot("chopped");
    uint32_t sd = RN.seed; turn(1, 1); ok(RN.seed != sd, "ALGORITHM: the next chop");
    turn(0, 1); ok(rn_page == PG_MIX, "SELECT: MIX"); shot("mix"); turn(5, 3); ok(kn[K_KIT] == 15 && RN.kit_level == 15 && kn[K_ECHO] == 12, "  KNOB 4: the DRUMS"); turn(5, -3); { const uint8_t ro = kn[K_ROLLS]; turn(0, 1); ok(rn_page == PG_ROLL && RN.bend == 6 && !RN.st_bend, "SELECT: ROLL"); char t[16]; kn_text(K_BEND, t); ok(!strcmp(t, "+6"), "BEND +6"); kn[K_ROLLS] = 20; kn[K_BMANY] = 20; kn[K_BFLIP] = 8; run(40); shot("roll"); kn[K_BFLIP] = 0; kn[K_BMANY] = 8; kn[K_ROLLS] = ro; run(40); turn(0, -1); }
    press(BTN_FX); ok(rn_page == PG_SOUND, "FX: SOUND"); shot("sound"); turn(5, 2); ok(kn[K_ECHO] == 14 && RN.echo == 14 && kn[K_RATE] == 1, "  KNOB 4: the ECHO"); turn(5, -2); press(BTN_FX); ok(rn_page == PG_VERB && !kn[K_VERB], "  FX again: REVERB, off"); { char t[16]; kn_text(K_TAIL, t); ok(!strcmp(t, "3.9S"), "  TAIL 3.9S"); turn(2, 12); turn(3, 8); kn_text(K_TAIL, t); ok(!strcmp(t, "14S") && RN.rverb == 12 && RN.tail == 20, "  RVRB, and 14S at the top"); turn(3, -5); turn(4, 2); ok(RN.rbrk == 6, "  RBRK"); const int ec = kn[K_ECHO]; turn(5, 1); ok(kn[K_ECHO] == ec + 1, "  KNOB 4: the ECHO, the same"); turn(5, -1); shot("reverb"); turn(2, -12); turn(3, -3); turn(4, -2); } turn(0, -1); ok(rn_page == PG_SOUND, "  SELECT back: SOUND"); turn(3, 1); run(4000); { static uint8_t four[BRK_N]; rinse_decode4(rinse_break(2)->ad, four, 0, RN_BLKS); ok(rn_dec == 3 * RN_BLKS && !memcmp(rn_ram + 2 * BRK_N, four, BRK_N), "BITS 4: all three changed over, playing"); turn(3, -1); run(4000); ok(!memcmp(rn_ram + BRK_N, rinse_break(1)->mu, BRK_N), "  and back"); turn(3, 1); run(4000); }
    static const uint8_t BK[4] = {1, 3, 5, 8};
    fm1_in.notes = 1u << BK[1]; run(100); ok(RN.h_stutter, "the second black key: STUTTER"); turn(2, 2); ok(RN.stutter_div == 3, "  KNOB 1 its rate"); fm1_in.notes = 0; run(60);
    /* the bass and the pad */
    press(BTN_SEQ); ok(rn_page == PG_TIME, "SEQ: TIME"); turn(5, 2); shot("time");
    /* CHORDS: a ready-made one named; keys write OWN; SAVE + REC, UNDO; playing, a key makes no slice and jolts nothing; the CCs from 120 on stay MIDI's */
    { const int mv = kn[K_MOVE], pd = kn[K_PAD]; char t[16]; static const uint8_t W_[7] = {0, 2, 4, 6, 7, 9, 11};
#define KEY_(i) do { fm1_in.notes = 1u << W_[i]; run(60); fm1_in.notes = 0; run(60); } while (0)
#define SAVE_(b) do { fm1_in.buttons |= 1u << BTN_SAVE; run(20); fm1_in.buttons |= 1u << (b); fm1_in.pressed |= 1u << (b); run(40); fm1_in.buttons = 0; run(40); } while (0)
      press(BTN_SEQ); ok(rn_page == PG_CHORDS && !kn[K_PROG], "SEQ again: CHORDS, off"); shot("chords_off"); kn[K_PAD] = 10; turn(5, 1); ok(!pg_slot, "  SLOT stays on the first empty place"); turn(2, 4); kn_text(K_PROG, t); ok(!strcmp(t, "1637"), "PROG: 1637"); { char b[8]; ok(!strcmp(chord_name(rinse_prog(&RN, 1), 0, b), "9NO3") && !strcmp(b, "C#"), "  its second in F minor: C#, a ninth without its third"); }
      press(BTN_PLAY); press(BTN_PLAY); ok(RN.play, "  from the top"); while (RN.bars != 2) run(3); run(200); ok(RN.root == -2, "  bar 2: its second"); kn[K_CHORD] = 1; shot("chords"); kn[K_CHORD] = 2;
      { const int was = RN.root; fm1_in.notes = 1u << W_[3]; run(60); ok(!hand_keys && RN.root == was && RN.pg_own[0] == 4 && kn[K_PROG] == PG_OWN && pg_slot == 1, "a key while it plays: OWN's first, no slice, the chord now not touched"); fm1_in.notes = 0; run(60); }
      press(BTN_PLAY); ok(!RN.play, "  stopped"); run(300); KEY_(0); KEY_(5); KEY_(2); ok(pg_len() == 4 && RN.pg_own[1] == 1 && RN.pg_own[2] == 6 && RN.pg_own[3] == 3 && pg_slot == 4, "three keys more: four chords"); turn(5, -3); ok(pg_slot == 1, "SLOT 2"); KEY_(4); ok(RN.pg_own[1] == 5 && pg_len() == 4 && pg_slot == 2, "  a key there: changed, and on"); kn[K_CHORD] = 1; shot("chords_own"); kn[K_CHORD] = 2;
      { const uint8_t c0 = RN.cls[0]; SAVE_(BTN_REC); ok(pg_len() == 3 && RN.pg_own[2] == 3, "SAVE + REC: out"); SAVE_(0); ok(pg_len() == 4 && RN.pg_own[2] == 6, "SAVE + OCT-: UNDO"); SAVE_(0); ok(pg_len() == 3, "  REDO"); fm1_in.buttons |= 1u << BTN_SAVE; run(40); fm1_in.notes = 1; run(40); fm1_in.notes = 0; fm1_in.buttons = 0; run(40); ok(RN.cls[0] == c0 && pg_len() == 3, "  SAVE + a key here: nothing"); }
      for (int i = 0; i < 12; i++) KEY_(1); ok(pg_len() == 8 && pg_slot == 7, "eight at most"); fm1_in.notes = 1u << W_[4]; run(200); ok(pad_count(&RN.pad) == 4 && RN.root == 4, "stopped: heard as you pick it"); fm1_in.notes = 0; run(60);
      { const int a = kn[K_PGBAR], p = kn[K_PROG]; for (int c = 120; c < 128; c++) { midi_in_q[mi_w % MQ] = 0x0Bu | 0xB0u << 8 | (uint32_t)c << 16 | 127u << 24; midi_in_time[mi_w % MQ] = midi_render_time; midi_in_source[mi_w % MQ] = 1; mi_w++; run(40); } ok(kn[K_PGBAR] == a && kn[K_PROG] == p && kn[K_PGBAS] == 0, "CC 120 to 127 turn no knob"); }
      kn[K_CHORD] = 5; run(40); { char b[8]; ok(!strcmp(chord_name(0, 0, b), "M11"), "M11 by name"); kn[K_CHORD] = 6; run(40); ok(!strcmp(chord_name(-2, 0, b), "M9"), "MIN9 on the sixth: still a minor ninth"); kn[K_CHORD] = 7; run(40); ok(!strcmp(chord_name(0, 0, b), "MAJ7"), "MAJ7 on the first"); } kn[K_CHORD] = 2;
      kn[K_PROG] = 0; memset((void *)RN.pg_own, 0, 8); pg_slot = 0; kn[K_PAD] = pd; kn[K_MOVE] = mv; RN.root = 0; run(300); press(BTN_PLAY); run(300);
      press(BTN_SEQ); ok(rn_page == PG_GROOVE && !kn[K_SWING] && kn[K_SWBRK], "SEQ again: GROOVE, straight"); turn(2, 16); { char s[16]; kn_text(K_SWING, s); ok(!strcmp(s, "66%") && RN.swing == 16 && RN.sw_brk, "  SWNG 66%"); } run(1200); shot("groove"); turn(3, -1); ok(!RN.sw_brk, "  SBRK off"); turn(4, 2); ok(kn[K_BPM] == KN[K_BPM].def + 2, "  the tempo there too"); turn(4, -2);
      /* SAVE + REC: TAP */
      { const uint8_t playing = RN.play, was = kn[K_BPM]; for (int k = 0; k < 3; k++) { static const int MS[3] = {400, 600, 353}; SAVE_(BTN_REC); fm1_ms += 3000; for (int i = 0; i < 9; i++) { fm1_in.buttons |= 1u << BTN_SAVE; fm1_in.pressed |= 1u << BTN_REC; app_frame(fm1_ms); fm1_in.buttons = 0; app_frame(fm1_ms); fm1_ms += (uint32_t)MS[k] - 32u + (i & 1 ? 9 : -9); }   /* (two frames: 32 ms) */ const int bpm = kn[K_BPM] + 40, want = (60000 + MS[k] / 2) / MS[k]; if (abs(bpm - want) > 1) printf("  tapped %d, got %d\n", want, bpm); ok(abs(bpm - want) <= 1, "TAP: the tempo tapped, by an uneven hand"); }
        ok(!bt_arm && rn_page == PG_GROOVE, "  nothing else moves"); fm1_ms += 5000; kn[K_BPM] = was; SAVE_(BTN_REC); ok(kn[K_BPM] == was, "  one tap changes nothing"); RN.sync = 1; mf.last = midi_render_time; fm1_ms += 400; SAVE_(BTN_REC); ok(kn[K_BPM] == was, "  nor does any while a clock is followed"); RN.sync = 0;
        press(BTN_ARP); SAVE_(BTN_REC); ok(!bt_arm && RN.play == playing, "  on BASS it doesn't start recording"); press(BTN_SEQ); kn[K_SWING] = 0; kn[K_SWBRK] = 1; kn[K_BPM] = was; run(100); }
      press(BTN_SEQ); ok(rn_page == PG_TIME, "  round to TIME"); }
    press(BTN_ARP); ok(rn_page == PG_BASS, "ARP: BASS"); run(1800); shot("bass"); press(BTN_ARP); ok(rn_page == PG_BASS2, "  again: 808"); shot("bass2");
    fm1_in.notes = 1u << 4; run(60); ok(RN.bass_note == rinse_note(&RN, RN.root + 2, 1), "a white key on BASS: the third degree"); ok(!hand_keys, "  and no slice"); fm1_in.notes = 0; run(60);
    /* BSTEP, stopped: the made line copied, a place edited, a 32nd, keys, CLEAR, UNDO, PHRS */
    press(BTN_PLAY); ok(!RN.play, "stopped"); press(BTN_ARP); press(BTN_ARP); ok(rn_page == PG_BASS4, "ARP: REESE"); { char t[16]; kn_text(K_BSND, t); ok(!strcmp(t, "808") && RN.bsnd == BS_808, "  the 808 at power-on"); turn(2, 1); kn_text(K_BSND, t); ok(!strcmp(t, "REESE") && RN.bsnd == BS_REESE, "  BSND: the reese"); turn(3, 2); turn(4, -3); turn(5, 1); ok(RN.rdet == 10 && RN.rswim == 5 && RN.rsub == 13, "  DETN, SWIM, SUB"); shot("reese"); turn(3, -2); turn(4, 3); turn(5, -1); turn(2, -1); } press(BTN_ARP); ok(rn_page == PG_BASS5, "ARP: SWIM"); { char t[16]; kn_text(K_RRATE, t); ok(!strcmp(t, "FREE"), "  free at power-on"); const int tn = kn[K_BTONE], dr = kn[K_DRIVE]; turn(3, 4); turn(4, 1); turn(5, 1); ok(kn[K_RSWIM] == 12 && kn[K_BTONE] == tn + 1 && kn[K_DRIVE] == dr + 1, "  SWIM, TONE and DRIV, the same knobs"); turn(2, 5); kn_text(K_RRATE, t); ok(!strcmp(t, "1/4") && RN.rrate == 5, "  SRAT 1/4"); shot("swim"); turn(2, -5); turn(3, -4); turn(4, -1); turn(5, -1); } press(BTN_ARP); ok(rn_page == PG_BSTEP, "ARP: BSTEP"); shot("bstep_made");
    press(BTN_ARP); ok(rn_page == PG_BASS, "  round to BASS"); turn(2, 2); ok(kn[K_LINE] == LINE_STEPS && bt_count(), "LINE to STEPS: the made line copied"); { int c = bt_count(); turn(3, 1); ok((int)bt_count() == 2 * c && RN.phrase == 2, "PHRS 2BAR: the bar copied on"); }
    turn(2, 1); turn(2, 1); ok(!bt_count(), "CLEAR? CLEARED"); fm1_in.buttons |= 1u << BTN_SAVE; fm1_in.pressed |= 1u; run(40); fm1_in.buttons = 0; run(40); ok(bt_count(), "SAVE + OCT-: UNDO"); turn(2, 1); turn(2, 1); turn(3, -1);
    press(BTN_ARP); press(BTN_ARP); press(BTN_ARP); press(BTN_ARP); press(BTN_ARP); ok(rn_page == PG_BSTEP, "BSTEP"); bt_pos = 0;
    static const int8_t PL[7][4] = {{0, 0, 4, 1}, {3, 0, 2, 0}, {6, 2, 2, 0}, {8, 4, 1, 0}, {10, 3, 2, 2}, {13, 7, 1, 0}, {14, 1, 2, 2}};   /* 16th, key, length, feel */
    static const uint8_t WK[16] = {0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26};
    for (int i = 0; i < 7; i++) { turn(2, PL[i][0] - (int)bt_pos / 2); fm1_in.notes = 1u << WK[PL[i][1]]; run(40); fm1_in.notes = 0; run(40); RN.bt_len[bt_pos] = PL[i][2]; RN.bt_feel[bt_pos] = PL[i][3]; }
    ok(bt_count() == 7 && RN.bt_note[0] == BT_ROOT && RN.bt_note[16] == BT_ROOT + 7, "white keys place their notes"); run(1300); shot("bstep");
    { int l = 0, r = 0, x, y; bt_pos = 0; for (int i = 0; i < 32; i++) if (i && i != 4) { RN.aud_len = RN.bt_note[i]; RN.bt_note[i] = 0; bt_was[0][i] = RN.aud_len; } else bt_was[0][i] = RN.bt_note[i]; { uint8_t k4 = RN.bt_note[4]; RN.bt_note[4] = BT_ROOT; RN.bt_len[4] = 2; uint8_t k0 = RN.bt_note[0]; RN.bt_note[0] = 0; run(80);
      for (y = 40; y < 120; y++) for (x = 40; x < 200; x++) if (x < 100 || x > 140) { const int d = (x - 120) * (x - 120) + (y - 112) * (y - 112); if (d > 50 * 50 && d < 82 * 82 && scr[y * 240 + x]) { if (x < 120) l++; else r++; } }
      ok(l > 3 * r + 20, "the ring: what comes next is to the left, so it turns clockwise"); RN.bt_note[4] = k4; RN.bt_note[0] = k0; } for (int i = 0; i < 32; i++) RN.bt_note[i] = bt_was[0][i]; RN.bt_len[4] = 2; bt_undo_n = 0; bt_pos = 28; run(80); }
    turn(2, -4); turn(3, 1); shot("bstep2"); ok(RN.bt_note[bt_pos] == BT_ROOT + 6, "KNOB 2: the note up a semitone"); turn(3, -1);
    fm1_in.buttons = 1; run(40); turn(2, 1); fm1_in.buttons = 0; run(40); ok(bt_pos == 21 && bk_oct == 0, "OCT- held: a 32nd on"); fm1_in.notes = 1; run(40); fm1_in.notes = 0; run(40); ok(RN.bt_note[21] == BT_ROOT, "  a note on it"); 
    /* the same key again (Theo 2026-12-29: two presses lost the note): it stays, and sounds again; UNDO, REDO; NOTE fully left */
    { run(1500); peak = 0; run(100); ok(peak < 100, "  silent before"); fm1_in.notes = 1; run(60); ok(peak > 2000 && RN.bt_note[21] == BT_ROOT, "  the same key again: kept, and heard"); fm1_in.notes = 0; run(60);
      const float e = RN.b.env; fm1_in.notes = 1; run(3); run(20); ok(RN.b.pe > 0.2f && RN.b.env > e && RN.bt_note[21] == BT_ROOT, "  and at once again: struck anew"); fm1_in.notes = 0; run(40); }
    #define UNDO_() do { fm1_in.buttons |= 1u << BTN_SAVE; run(20); fm1_in.buttons |= 1u; fm1_in.pressed |= 1u; run(40); fm1_in.buttons = 0; run(40); } while (0)
    UNDO_(); ok(!RN.bt_note[21], "  SAVE + OCT-: the note just placed off"); UNDO_(); ok(RN.bt_note[21] == BT_ROOT, "  again: back"); ok(rn_page == PG_BSTEP, "  still on BSTEP");
    turn(3, -60); ok(!RN.bt_note[21], "  NOTE fully left: off");
    /* STEP: the ring turns clockwise with it, as Soft Wax's record; and its note is heard where it rests, not on the way */
    { int n0; run(1500); fm1_in.enc_steps[2] -= 1; run(20); bt_pos = 12; fm1_in.enc_steps[2] += 1; run(30); fm1_in.enc_steps[2] += 1; run(30); peak = 0; run(60); n0 = (int)peak; run(200); ok(bt_pos == 16 && n0 < 100 && peak > 2000, "STEP: heard at rest"); bt_pos = 20; run(1500); }
    fm1_in.buttons = 1; run(40); fm1_in.buttons = 0; run(40); ok(bk_oct == -1, "OCT- tapped: the keys an octave down"); fm1_in.buttons = 2; run(40); fm1_in.buttons = 0; run(40); ok(!bk_oct, "OCT+: back");
    turn(2, -10); press(BTN_PLAY); run(2500); shot("bstep_play"); peak = 0;
    /* REC: a key held an eighth, from the half bar */
    { int c = bt_count(); press(BTN_REC); ok(bt_arm, "REC"); uint32_t at; while (rinse_place(&RN, 0) != 9) run(3); fm1_in.notes = 1u << 7; run(180); fm1_in.notes = 0; run(60); ok((int)bt_count() == c + 1 && (RN.bt_note[10] || RN.bt_note[8]), "  a key played: at the nearest 16th"); at = RN.bt_note[10] ? 10 : 8; printf("recorded at %u, %d/16\n", at, RN.bt_len[at]); ok(RN.bt_len[at] == 2, "  two 16ths long"); press(BTN_REC); ok(!bt_arm, "REC off"); }
    { press(BTN_LFO); ok(rn_page == PG_KIT && RN.kit_level == 12 && RN.kit_fol == KIT_MAP_ALL, "LFO: DRUMS, on at power-on"); shot("drums"); char t[16]; kn[K_KY] = 13; kn_text(K_KY, t); ok(!strcmp(t, "ROL+1"), "between two feels"); kn[K_KY] = 4;
      press(BTN_LFO); ok(rn_page == PG_KICK, "again: KICK"); shot("kick"); press(BTN_LFO); ok(rn_page == PG_TOPS, "again: TOPS"); shot("tops"); press(BTN_LFO); kn[K_KFOL] = KIT_KICK; run(40); ok(RN.kit_fol == KIT_KICK, "FOLO"); shot("drums_follow"); kn[K_KFOL] = 0; }
    { press(BTN_SEL); ok(rn_page == PG_BRKS, "SEL: BREAKS"); turn(3, 14); turn(4, 9); ok(kn[K_MIXB] == 14 && RN.mix[2] == 9, "  B and C up"); shot("breaks"); int b = 0; for (int i = 0; i < 16; i++) b |= 1 << RN.plan[i].slice / 16; ok(b & 6, "  the chop has them"); press(BTN_HOME); run(4000); shot("chop_abc");
      press(BTN_SEL); press(BTN_SEL); ok(rn_page == PG_BYDR, "again: BY DRUM"); turn(2, 2); ok(RN.from[0] == 2, "  the kicks from B"); shot("bydrum"); turn(5, 2); fm1_in.notes = 1u << 4; run(60); ok(RN.head == 34, "KEYS C: the third key is C3"); fm1_in.notes = 0; run(60);
      kn[K_MIXB] = kn[K_MIXC] = kn[K_FKICK] = kn[K_KEYB] = 0; run(60); ok(RN.plan[0].slice == 0, "A alone again"); }
    press(BTN_ENV); ok(rn_page == PG_PAD, "ENV: PAD"); kn[K_PAD] = 10; fm1_in.notes = 1u << 9; run(200); printf("pad root %d, %d notes, bar %u\n", RN.root, pad_count(&RN.pad), RN.bars); ok(RN.root == -2 && pad_count(&RN.pad) == 4, "a white key on PAD: its chord, the sixth below"); shot("pad"); kn[K_PSOUND] = PS_STRINGS; press(BTN_ENV); ok(rn_page == PG_PAD2, "  ENV again: VOICE"); shot("voice"); kn[K_PPLAY] = PP_UP; press(BTN_ENV); shot("pulse"); kn[K_PSWEEP] = 9; press(BTN_ENV); ok(rn_page == PG_PAD4, "  SWEEP"); shot("sweep"); kn[K_PSOUND] = kn[K_PPLAY] = kn[K_PSWEEP] = 0;
    press(BTN_ENV); ok(rn_page == PG_PAD5, "  EVOLVE"); { char t[20]; const uint8_t ch = kn[K_CHORD]; kn[K_CHORD] = 1; run(60); pad_name(t); ok(!strcmp(t, "C#MAJ7"), "the chord by name: F minor's sixth, a major seventh"); shot("evolve");
      turn(2, 1); ok(RN.psemi == 1 && RN.pad.shift == 1.0f && RN.pad.sh < 0.5f, "SEMI: a semitone up, sliding"); pad_name(t); ok(!strcmp(t, "DMAJ7"), "  its name with it"); kn_text(K_PSEMI, t); ok(!strcmp(t, "+1"), "  +1");
      kn_text(K_PGLID, t); ok(!strcmp(t, "800MS"), "GLID: 800MS"); turn(3, -6); kn_text(K_PGLID, t); ok(!strcmp(t, "230MS"), "  230MS"); turn(3, -9); kn_text(K_PGLID, t); ok(!strcmp(t, "FAST"), "  FAST"); run(500); ok(RN.pad.sh == 1.0f, "  there");
      turn(4, 20); turn(5, 1); ok(RN.pevol == 20 && RN.pebar == 2, "EVOL, EBAR"); kn_text(K_PEBAR, t); ok(!strcmp(t, "16BAR"), "  16BAR"); shot("evolve2");
      kn[K_PSEMI] = 12; kn[K_PGLID] = 10; kn[K_PEVOL] = 0; kn[K_PEBAR] = 1; kn[K_CHORD] = ch; run(100); }
    press(BTN_ENV); ok(rn_page == PG_PAD, "  and round"); fm1_in.notes = 0;
    /* SAVE + a white key: a slice's kind */
    fm1_in.buttons |= 1u << BTN_SAVE; run(40); fm1_in.notes = 1; run(60); ok(RN.cls[0] == 1, "SAVE + F: slice 1 a snare"); fm1_in.notes = 0; run(40); fm1_in.notes = 1; run(40); fm1_in.notes = 0; run(40); fm1_in.notes = 1; run(40); fm1_in.notes = 0; ok(RN.cls[0] == 0, "  round to a kick"); run(40);
    fm1_in.pressed |= 1u << BTN_SEQ; run(40); ok(uh.want, "SAVE + SEQ: USB HOST"); fm1_in.pressed |= 1u << BTN_SEQ; run(40); ok(!uh.want, "  and off"); fm1_in.buttons = 0; run(40);
    /* the looks: SAVE + GLO, SAVE + OCT+ */
    { int bad = 0, page = rn_page; uint32_t l, d, i, j;
#define SAVED(b) do { fm1_in.buttons |= 1u << BTN_SAVE; run(40); fm1_in.buttons |= 1u << (b); fm1_in.pressed |= 1u << (b); run(40); fm1_in.buttons &= ~(1u << (b)); run(40); fm1_in.buttons = 0; run(40); } while (0)
      int oct = bk_oct; SAVED(BTN_GLO); ok(rn_day && (int)rn_page == page && rn_said && !strcmp(rn_said, "DAY"), "SAVE + GLO: DAY, the page the same"); ok(scr[60 * 240 + 1] == c_ground && c_ground == 0x5BEF, "  on paper");
      SAVED(BTN_GLO); ok(!rn_day && !c_ground, "  and NIGHT"); SAVED(1); ok(rn_look == 1 && bk_oct == oct, "SAVE + OCT+: SUNSET, the keys' octave the same");
      for (l = 2; l < LOOKS + 1u; l++) SAVED(1); ok(rn_look == 0, "  round to MOSAIC");
      for (d = 0; d < 2; d++) for (l = 0; l < LOOKS; l++) { static const uint8_t PG[] = {PG_CHOP, PG_MIX, PG_BASS, PG_BSTEP, PG_PAD, PG_MIDI, PG_ABOUT};
        rn_day = d; rn_look = l; look_set(); for (j = 0; j < 7; j++) { rn_page = PG[j]; run(120); for (i = 0; i < 57600; i++) { int k, in = scr[i] == c_ground; for (k = 0; k < 9 && !in; k++) in = scr[i] == c_inks[k]; bad += !in; } }
        for (i = 0; i < 4; i++) for (j = 0; j < i && l < 4; j++) bad += c_inks[2 * i] == c_inks[2 * j]; }
      ok(!bad, "  every page, in every look: its inks, their dims and the ground, nothing else; a set's four all differ");
      rn_look = 0; rn_day = argc > 1; look_set(); rn_page = (uint8_t)page; run(60); }
    press(BTN_GLO); shot("midi"); press(BTN_GLO); ok(rn_page == PG_PARTS, "GLO twice: PARTS"); shot("parts"); press(BTN_GLO); ok(rn_page == PG_LANES, "  LANES"); shot("lanes"); press(BTN_GLO); ok(rn_page == PG_LANE2, "  LANE 2"); press(BTN_GLO); ok(rn_page == PG_FADERS, "  FADERS"); press(BTN_GLO); turn(2, 4); turn(3, 8); turn(4, 9); turn(5, 10); shot("crow"); press(BTN_GLO); turn(2, 1); turn(3, K_SOUNDS + 1); turn(4, 1); turn(5, 2); shot("crow2");
    memset(kn + K_CW_OUT1, 0, 8);
    press(BTN_GLO); ok(rn_page == PG_CROW3, "GLO: CROW 3"); press(BTN_GLO); ok(rn_page == PG_ABOUT && ab_words == AB_WORDS, "GLO: ABOUT, on who made it"); shot("about2");
    { int off = 0, lit = 0, k0 = kn[K_BT]; turn(3, 3); turn(4, 3); turn(5, 3); ok(kn[K_BT] == k0 && !kn[K_X1], "  KNOB 2-4: nothing"); turn(2, 1); ok(ab_words == AB_CODE, "  KNOB 1 right: the manual's code"); shot("about-qr"); turn(2, 1); ok(ab_words == AB_MARK, "  right again: the mark"); shot("about"); for (int y = 0; y < 120; y++) for (int x = 0; x < 120; x++) { uint32_t v = MARK[(y * 120 + x) >> 1] >> (x & 1 ? 4 : 0) & 15; uint16_t c = scr[2 * y * 240 + 2 * x]; lit += v != 0; off += (v != 0) != (c != 0) || c != scr[(2 * y + 1) * 240 + 2 * x + 1]; }
      ok(!off && lit > 3000, "  the mark, cell for cell, and nothing over it");
      turn(2, 1); ok(ab_words == AB_MARK, "  and no further"); turn(2, -1); turn(2, -1); ok(ab_words == AB_WORDS, "  left: back"); turn(2, 1); turn(2, 1); press(BTN_HOME); page_to(PG_ABOUT); ok(ab_words == AB_WORDS, "  opened again: from the first"); }
    press(BTN_GLO); ok(rn_page == PG_MIDI, "GLO: round to MIDI");
    /* MIDI out: play 4 bars and read what leaves */
    /* PERFORM: BLND, ONLY while a key is held, the mutes; the MACROS and MAP; FADERS: a 16n's CCs, LEARN, a move */
    { int was[K_SOUNDS]; for (int i = 0; i < K_SOUNDS; i++) was[i] = kn[i]; char t[16];
#define CC_(c, v) do { midi_in_q[mi_w % MQ] = 0x0Bu | 0xB0u << 8 | (uint32_t)(c) << 16 | (uint32_t)(v) << 24; midi_in_time[mi_w % MQ] = midi_render_time; midi_in_source[mi_w % MQ] = 1; mi_w++; run(60); } while (0)
      RN.play = 0; run(60); press(BTN_FX); while (rn_page != PG_PERF) press(BTN_FX); press(BTN_PLAY); run(300);
      kn[K_MIXA] = 20; kn[K_MIXB] = kn[K_MIXC] = 0; turn(2, 3); ok(kn[K_MIXA] == 14 && kn[K_MIXB] == 6 && !kn[K_MIXC], "BLND: A into B"); kn_text(K_BLND, t); ok(!strcmp(t, "AB"), "  it says AB"); turn(2, 10); ok(!kn[K_MIXA] && kn[K_MIXB] == 14 && kn[K_MIXC] == 6, "  on into C"); turn(2, 30); ok(kn[K_MIXC] == 20 && !kn[K_MIXB], "  C"); turn(2, -10);
      turn(4, -12); ok(RN.filt == 8, "KNOB 3: the filter"); turn(4, 12);
      fm1_in.notes = 1u << WK[0]; run(100); ok(RN.solo == 1 && !hand_keys, "a key held: ONLY A, and no slice"); shot("perform"); fm1_in.notes |= 1u << WK[2]; run(60); ok(RN.solo == 3, "  C over it"); fm1_in.notes = 1u << WK[0]; run(60); ok(RN.solo == 1, "  C let go: A again"); fm1_in.notes = 0; run(60); ok(!RN.solo, "  let go: all");
      fm1_in.notes = 1u << WK[5]; run(60); fm1_in.notes = 0; run(60); ok(RN.mute3 == 2, "a key: B off"); shot("perform_mute"); fm1_in.notes = 1u << WK[5]; run(60); fm1_in.notes = 0; run(60); ok(!RN.mute3, "  again: back");
      press(BTN_FX); ok(rn_page == PG_MACRO, "FX: MACROS"); kn[K_CHOP] = 0; mc_seen(); turn(2, 20); ok(kn[K_CHOP] == 9 && kn[K_ROLLS] == 6 && kn[K_GAPS] == 3, "a macro half up: its three, halfway"); shot("macros"); kn[K_CHOP] = 2; run(60); ok(kn[K_CHOP] == 2, "  one by hand after: it stays"); turn(2, 20); ok(kn[K_CHOP] == 18 && kn[K_ROLLS] == 12, "  the macro on: with it again"); turn(2, -40); ok(!kn[K_CHOP], "  and back");
      press(BTN_FX); ok(rn_page == PG_MMAP, "  MAP"); turn(2, 3); ok(mc_at == 3 && !mc[0][3].to, "SLOT 1D: nothing"); turn(3, K_TUNE + 1); ok(mc[0][3].to == K_TUNE + 1 && mc[0][3].b == 24, "SET: TUNE, from here to its top"); turn(4, -40); turn(5, -6); ok(!mc[0][3].a && mc[0][3].b == 18, "  FROM and TO"); shot("map"); kn_text(K_MMTO, t); ok(!strcmp(t, "+6"), "  as TUNE says them"); { int bad = 0; for (int i = 0; i < 200; i++) { turn(3, 1); bad += mc[0][3].to && !mc_can(mc[0][3].to - 1u); } ok(!bad && mc[0][3].to == K_SOUNDS, "  never a macro, LINE or PHRS"); } turn(3, -200); ok(!mc[0][3].to, "  back to nothing");
      press(BTN_GLO); while (rn_page != PG_FADERS) press(BTN_GLO);
      for (int i = 0; i < 16; i++) { const int k = FD_0[i] - 1; CC_(32 + i, 127); ok(kn[k] == KN[k].max && fd_at == i, "a 16n's fader: its setting, and shown"); CC_(32 + i, 0); ok(!kn[k], "  down"); }
      CC_(101, 127); ok(kn[K_PSEMI] == 24, "CC 101: the pad's SEMI"); CC_(101, 64); ok(kn[K_PSEMI] == 12, "  the middle: 0"); CC_(111, 0); ok(!kn[K_PGLID], "CC 111: GLID"); CC_(113, 127); ok(kn[K_PEBAR] == 2, "CC 113: EBAR"); CC_(116, 127); ok(kn[K_BSND] == BS_REESE, "CC 116: the reese"); CC_(116, 0); CC_(119, 127); ok(kn[K_RSUB] == 20 && !kn[K_BSND], "CC 119: SUB"); CC_(119, 76); ok(kn[K_RSUB] == 12, "  back"); CC_(102 + MV_HALF, 127); ok(RN.h_half, "CC 110: still HALF"); CC_(102 + MV_HALF, 0); kn[K_PGLID] = 10; kn[K_PEBAR] = 1;
      CC_(32, 90); CC_(33, 70); CC_(36, 64); ok(kn[K_CHOP] == 9, "a fader on a macro: its settings with it"); { const int b = kn[K_BPM]; CC_(32, 10); ok(kn[K_BPM] == b, "CC 32 leaves the tempo alone"); } CC_(32, 100); shot("faders");
      turn(2, -20); turn(2, 2); ok(fd_at == 2, "FADR 3"); fm1_in.buttons |= 1u << BTN_SAVE; run(40); CC_(7, 50); fm1_in.buttons = 0; run(40); ok(fd[4] == 7 && fd[5] == K_PAD + 1, "SAVE held: it learns CC 7"); CC_(7, 127); ok(kn[K_PAD] == 20, "  which now moves it");
      turn(4, 200); ok(fd[5] == 128 + MV_HALF, "SET: past the knobs, the moves"); CC_(7, 100); ok(RN.h_half, "  held from halfway up"); CC_(7, 3); ok(!RN.h_half, "  let go"); turn(4, -200); ok(!fd[5], "  OFF");
      for (int i = 0; i < K_SOUNDS; i++) kn[i] = was[i]; mc_seen(); sc_im[FD_AT] = 0; fd_boot(); RN.play = 0; run(200); sc_dirty = 0; }
    /* the DRUMS out: a lane each, in all three ways; every on gets its off; with MIDI alone they are silent here, and the slices keep out of it */
    { static const uint8_t WANT[3][3][2] = {{{9, 36}, {9, 38}, {9, 42}}, {{4, 60}, {5, 60}, {6, 60}}, {{2, 36}, {7, 36}, {11, 36}}};
      for (int m = 0; m < 3; m++) {
        int on[3] = {0}, off[3] = {0}, other = 0; kn[K_KIT] = 12; kn[K_KFOL] = KIT_MAP_ALL; kn[K_MP_KIT] = MP_MIDI; kn[K_LN_MODE] = m == 0 ? 9 : m == 1 ? LN_ROW + 4 : LN_OWN; kn[K_LN_NOTE] = m == 2 ? 36 : LN_AUTO; kn[K_LN_KCH] = 2; kn[K_LN_SCH] = 7; kn[K_LN_HCH] = 11; kn_apply();
        RN.play = 0; run(60); press(BTN_PLAY); mo_r = mo_w; float heard = 0;
        for (int b = 0; b < 9000; b++) { if (b == 8000) RN.play = 0; app_audio_block(o, RN_BLOCK, 0); if (b > 400 && (RN.kit.k_on || RN.kit.s_on || RN.kit.h_on)) heard = 1;
          while (mo_r != mo_w) { const uint32_t e = midi_out_q[mo_r++ % MQ], st = e >> 8 & 0xFF, n = e >> 16 & 127; int hit = 0; if (st < 0x80 || st >= 0xA0) continue;
            for (int k = 0; k < 3; k++) if ((st & 15) == WANT[m][k][0] && n == WANT[m][k][1]) { hit = 1; if (st >= 0x90) on[k]++; else off[k]++; } other += !hit; } }
        printf("  DRUMS out, way %d: %d %d %d on, %d %d %d off, %d elsewhere\n", m, on[0], on[1], on[2], off[0], off[1], off[2], other);
        ok(on[0] > 4 && on[1] > 4 && on[2] > 20 && on[0] == off[0] && on[1] == off[1] && on[2] == off[2] && !other && !heard, "each hit on its own lane"); run(60); }
      kn[K_MP_KIT] = 0; kn[K_LN_MODE] = 9; kn_apply(); }
    /* the pages: SELECT stays in the button's and stops at the ends; a button comes back to the page it was left on, HOME to CHOP */
    { int g, bad = 0, n = 0; char pl[8];
      for (g = 0; g < 9; g++) { rn_page = PGB[g].first; turn(0, -1); bad += rn_page != PGB[g].first; for (int i = 1; i < PGB[g].n; i++) { turn(0, 1); bad += rn_page != PGB[g].first + i; } turn(0, 1); bad += rn_page != PGB[g].first + PGB[g].n - 1; n += PGB[g].n; }
      ok(!bad && n == PAGES, "SELECT: each button's pages, stopping at both ends; every page has a button");
      press(BTN_ARP); while (rn_page != PG_BASS3) press(BTN_ARP); page_place(pl); ok(!strcmp(pl, "3/6"), "TONE is 3/6"); shot("tone"); press(BTN_SEQ); if (rn_page != PG_TIME) press(BTN_SEQ); page_place(pl); ok(!strcmp(pl, "1/3"), "TIME is 1/3"); press(BTN_ARP); ok(rn_page == PG_BASS3, "ARP: back to TONE");
      press(BTN_HOME); press(BTN_HOME); ok(rn_page == PG_MIX, "HOME twice: MIX"); press(BTN_FX); press(BTN_HOME); ok(rn_page == PG_CHOP, "HOME: always CHOP");
      press(BTN_GLO); while (rn_page != PG_CROW3) press(BTN_GLO); shot("crow3"); { const int o_ = kn[K_MP_KIT], l_ = kn[K_LN_MODE]; turn(4, 1); turn(5, 1); ok(kn[K_MP_KIT] == o_ && kn[K_LN_MODE] == l_, "CROW 3: KNOB 3 and 4 turn nothing (they were LANES' first two)"); } press(BTN_GLO); ok(rn_page == PG_ABOUT, "past CROW 3: ABOUT"); press(BTN_FX); press(BTN_GLO); ok(rn_page == PG_CROW3, "GLO comes back to CROW 3, not ABOUT"); }
    /* help: OCT+ held. Every card fits; what is touched does nothing; a tap is still a tap */
    { int bad = 0, cards = 0, page = PG_BASS2, over; char w[H_LINES][H_WIDE + 1];
      for (rn_page = 0; rn_page < PAGES; rn_page++) for (int id = 0; id < 41; id++) { if (id == 9 || (id > 23 && id < 30)) continue; RnCard c = h_card(id); h_wrap(c.says, w, &over); cards++;
        if (over || !*c.name || !*c.says || strlen(c.name) > 15) { bad++; printf("  card %d on %s: %s\n", id, PAGE_NAME[rn_page], c.name); } }
      printf("%d help cards\n", cards); ok(!bad, "every help card fits its nine lines");
      rn_page = page; if (RN.play) press(BTN_PLAY); while (bk_oct > 0) bk_oct--; run(60);
      uint8_t kw[K_COUNT]; memcpy(kw, kn, K_COUNT); uint32_t sd = RN.seed, mb = RN.mute_brk; int oct = bk_oct;
      fm1_in.buttons |= 2; fm1_in.pressed |= 2; run(100); ok(!h_show(), "OCT+ just pressed: no help yet"); run(500); ok(h_show() && !h_id, "  held: the page's"); shot("help");
      for (int e = 0; e < 7; e++) { fm1_in.enc_steps[e] += 3; run(40); ok(h_id == e + 1, h_card(e + 1).name); if (e == 2) shot("help_knob"); }
      for (int b = 2; b < 14; b++) { fm1_in.pressed |= 1u << b; fm1_in.buttons |= 1u << b; if (b == BTN_SAVE) { fm1_in.buttons &= ~(1u << b); continue; } run(40); bad += h_id != H_OF_BTN + b; fm1_in.buttons &= ~(1u << b); run(20); }
      for (int k = 0, at = -1; k < 11; k++) { do at++; while (!key_black(at)); fm1_in.notes = 1u << at; run(60); bad += h_id != H_OF_MOVE + k; fm1_in.notes = 0; run(40); }
      fm1_in.notes = 4; run(60); bad += h_id != H_OF_KEY || RN.bkeys;
      fm1_in.buttons = 0; run(100); bad += RN.bkeys != 0; fm1_in.notes = 0; run(60); ok(!bad, "  every button and key: its card");
      ok(!h_show() && !memcmp(kw, kn, K_COUNT) && RN.seed == sd && rn_page == page && !RN.play && RN.mute_brk == mb && bk_oct == oct, "let go: nothing has changed");
      fm1_in.notes = 4; run(60); ok(RN.bkeys == 2, "  and the keys play again"); fm1_in.notes = 0; run(60);
      press(1); ok(bk_oct == oct + 1, "OCT+ tapped on BASS: the keys an octave up"); press(0); ok(bk_oct == oct, "  OCT-: back");
      press(BTN_HOME); fm1_in.buttons |= 2; fm1_in.pressed |= 2; run(500); shot("help_chop"); fm1_in.buttons = 0; run(60); }
    if (RN.play) press(BTN_PLAY);
    kn[K_CHOP] = 10; kn[K_ROLLS] = 10; kn[K_GAPS] = 6; kn[K_MO_CLOCK] = 1; kn[K_MP_SLICE] = MP_MIDI; kn[K_MP_BASS] = MP_BOTH; kn[K_MP_PAD] = MP_MIDI; run(200);
    ok(!RN.brk_own && RN.bass_own && !RN.pad_own, "MIDI alone: silent here; +: both");
    out_n = 0; press(BTN_PLAY); run(4 * 4 * 60000 / (kn[K_BPM] + 40)); press(BTN_PLAY); run(300);
    { int start = -1, stop = -1, clk = 0, on[3] = {0}, bad = 0; uint8_t held[16][128] = {{0}};
      for (int i = 0; i < out_n; i++) { uint32_t st = outq[i] >> 8 & 255, n = outq[i] >> 16 & 127, v = outq[i] >> 24;
        if (st == 0xFA) start = i; else if (st == 0xFC) stop = i; else if (st == 0xF8) { if (start >= 0 && stop < 0) clk++; }
        else { uint32_t c = st & 15; if (c > 2) bad++; if ((st & 0xF0) == 0x90 && v) { on[c]++; held[c][n]++; if (c == 0 && (n < 12 || n > 27)) bad++; } else if (held[c][n]) held[c][n]--; else bad++; } }
      for (int c = 0; c < 16; c++) for (int n = 0; n < 128; n++) bad += held[c][n];
      printf("MIDI out, 4 bars: %d clocks, %d slices, %d bass, %d pad notes\n", clk, on[0], on[1], on[2]);
      ok(start >= 0 && stop > start && clk >= 384 && clk <= 400, "Start, 96 clocks a bar, Stop"); ok(on[0] > 20 && on[1] > 3 && on[2] >= 4, "slices, bass and pad go out"); ok(!bad, "slices are notes 12 .. 27; every note on gets its off"); }
    /* crow */
    kn[K_MP_SLICE] = kn[K_MP_BASS] = kn[K_MP_PAD] = kn[K_MO_CLOCK] = 0; uh_crow = 1; kn[K_CW_OUT1] = CW_KICK; kn[K_CW_OUT2] = CW_CLOCK; kn[K_CW_OUT3] = CW_BASS; kn[K_CW_IN1] = K_CHOP + 1; kn[K_CW_JF] = CI_PAD; kn[K_CW_WS] = CI_BASS;
    crow_n = 0; run(200); press(BTN_PLAY); run(3000); { static const char *W[] = {"crow.reset()", "output[1].action=pulse(0.01,5)", "output[3].volts=", "input[1].mode('stream',0.02)", "ii.jf.mode(1)", "output[1]()", "output[2]()", "ii.wsyn.play_note(", "ii.jf.play_voice("};
      crow_t[crow_n] = 0; for (int i = 0; i < 9; i++) ok(strstr(crow_t, W[i]) != 0, W[i]); }
    { const char *m = "^^stream(1,2.5)\n\r"; crow_in((const uint8_t *)m, strlen(m)); run(60); ok(kn[K_CHOP] == 10, "2.5 V at IN 1: CHOP 10"); m = "^^stream(1,5)\n\r"; crow_in((const uint8_t *)m, strlen(m)); run(60); ok(kn[K_CHOP] == 20, "5 V: 20"); }
    press(BTN_PLAY); run(300); uh_crow = 0; memset(kn + K_CW_OUT1, 0, 8); run(50);
    /* MIDI in: notes and CCs */
    midi_render_timed = 0;
    midi_enqueue(0x9u | 0x91u << 8 | 40u << 16 | 100u << 24, 2); run(20); ok(RN.bass_note == 40, "a note on the bass's channel"); midi_enqueue(0x8u | 0x81u << 8 | 40u << 16, 2); run(20);
    midi_enqueue(0x9u | 0x90u << 8 | 14u << 16 | 100u << 24, 2); run(20); ok(RN.keys == 4u, "note 14: slice 3"); midi_enqueue(0x9u | 0x90u << 8 | 14u << 16, 2); run(20); ok(!RN.keys, "  let go");
    midi_enqueue(0xBu | 0xB0u << 8 | (20u + K_ROLLS) << 16 | 127u << 24, 2); run(60); ok(kn[K_ROLLS] == 20, "CC 21: ROLL"); midi_enqueue(0xBu | 0xB0u << 8 | 105u << 16 | 127u << 24, 2); run(60); ok(RN.h_drop, "CC 105: DROP held"); midi_enqueue(0xBu | 0xB0u << 8 | 105u << 16, 2); run(60); ok(!RN.h_drop, "  let go");
    /* a MIDI clock: 150 BPM, 3 bars */
    if (RN.play) press(BTN_PLAY);
    uint32_t t = 0, due = 0, bars0;
    midi_enqueue(0xFu | 0xFAu << 8, 1); 
    for (int i = 0; i < 96 * 3; i++) { midi_render_time = t += (uint32_t)(MF_TICKS_S * 60.0 / 150 / 24); midi_enqueue(0xFu | 0xF8u << 8, 1); midi_in_time[(mi_w - 1) % MQ] = t; midi_render_timed = 1; app_audio_block(o, RN_BLOCK, 0); if (!(i & 3)) app_frame(fm1_ms); }
    int bpm = 44100 * 60 * 64 / RN.f16; printf("clock: %d BPM, %u bars\n", bpm, RN.bars); ok(RN.play && RN.sync && bpm >= 149 && bpm <= 151, "follows a MIDI clock"); ok(RN.bars == 3 || RN.bars == 4, "  bar for bar");
    { static const uint8_t WANT[7] = {255, 63, 15, 3, 63, 15, 3}; int good = fm1_led_dim_mask[0] == 15, pg = (int)rn_page; for (int i = 1; i <= 7; i++) { int l = (2 + i) % 7, n = 0; fm1_in.buttons |= 1u << BTN_SAVE; run(40); press(BTN_LFO); fm1_in.buttons &= ~(1u << BTN_SAVE); run(40);
        for (uint32_t c = 0; c < sizeof fm1_led; c++) for (uint32_t r = 1; r < 5u; r++) n += fm1_led_dim[0][c] >> r & 1; good &= rn_lights == l && fm1_led_dim_mask[0] == WANT[l] && n == (l > 3 ? 41 : 14) && (int)rn_page == pg; if (l == 5) shot("lights"); }
      ok(good, "LIGHTS: SAVE + LFO, the buttons, then the keys too; the page stays"); }
    /* the settings: HOME held; the list by SELECT, PRESETS or KNOB 1, a value by KNOB 2 or OCT+ */
#define HOLD(b) do { fm1_in.buttons |= 1u << (b); fm1_in.pressed |= 1u << (b); run(600); fm1_in.buttons &= ~(1u << (b)); run(60); } while (0)
    { const uint32_t look0 = rn_look, day0 = rn_day, lit0 = rn_lights; const int seed0 = (int)RN.seed, prog0 = kn[K_ROLLS]; int over, bad = 0, was; char w[H_LINES][H_WIDE + 1]; if (RN.play) press(BTN_PLAY);
      page_to(PG_MIX); HOLD(BTN_HOME); ok(st_on && !st_row && rn_page == PG_MIX, "HOME held: the settings, the page as it was"); shot("settings");
      turn(3, 1); ok(rn_look == (look0 + 1u) % LOOKS || rn_look == look0, "  KNOB 2: the colour"); rn_look = (uint8_t)look0; look_set(); press(1); ok(rn_look == (look0 + 1u) % LOOKS, "  OCT+: the next"); rn_look = (uint8_t)look0; look_set();
      turn(0, 1); ok(st_row == ST_DAY, "  SELECT: the next row"); press(1); ok(rn_day != day0, "  day or night"); press(1); ok(rn_day == day0, "  and back");
      turn(6, 1); ok(st_row == ST_LIGHTS, "  PRESETS: the next row"); turn(3, -9); ok(!rn_lights, "  LIGHTS: OFF, and stops"); turn(3, 9); ok(rn_lights == LIGHTS_N - 1u, "  to the last, and stops"); rn_lights = (uint8_t)lit0;
      turn(2, 1); ok(st_row == ST_DARK && !rn_dark, "  KNOB 1: SCREEN OFF, NEVER"); turn(3, 1); ok(rn_dark == 1, "  5 MIN"); turn(1, 3); turn(4, 3); ok((int)RN.seed == seed0 && kn[K_ROLLS] == prog0, "  the other knobs turn nothing");
      turn(2, 1); dev_batt = 570; run(1200); ok(st_row == ST_BATT && !strcmp(st_text(ST_BATT), "2 BARS"), "  BATTERY: 2 BARS"); press(1); shot("settings2");
      was = RN.play; press(BTN_PLAY); ok(RN.play != was && st_on, "  PLAY plays, the list stays"); press(BTN_PLAY);
      for (int r = 0; r < ST_ROWS; r++) { st_row = (uint8_t)r; for (int id = 0; id < H_OF_KEY; id++) { RnCard c = h_card((uint32_t)id); h_wrap(c.says, w, &over); bad += over || strlen(c.name) > H_WIDE; } bad += c_tw(ST_ROW[r].name) + c_tw(st_text((uint32_t)r)) + 8 > 120; }
      ok(!bad, "  every card fits, and every row"); st_row = ST_DARK; fm1_in.buttons |= 2; fm1_in.pressed |= 2; run(500); shot("help_settings"); fm1_in.buttons = 0; run(60); ok(st_on && rn_dark == 1, "  OCT+ held: help, the value as it was");
      press(0); ok(!st_on && rn_page == PG_MIX, "  OCT-: back to the page"); HOLD(BTN_HOME); ok(st_on, "  again"); HOLD(BTN_HOME); ok(!st_on, "  HOME held: out"); HOLD(BTN_HOME); press(BTN_HOME); ok(!st_on && rn_page == PG_MIX, "  HOME tapped: out, the page as it was");
      HOLD(BTN_HOME); st_row = ST_ABOUT; press(1); ok(!st_on && rn_page == PG_ABOUT, "  ABOUT: there"); HOLD(BTN_HOME); press(BTN_FX); ok(!st_on && rn_page != PG_ABOUT, "  another page's button: there"); page_to(PG_MIX);
      /* MONITOR: what came and went last, never the clock; the list moves with the row */
      HOLD(BTN_HOME); st_row = ST_MON; mon_min = mon_mout = 0; press(1); ok(st_on == 2, "MONITOR: OCT+ goes in"); shot("monitor0"); midi_enqueue(0xBu | 0xBFu << 8 | 119u << 16 | 127u << 24, 2); run(40); midi_enqueue(0xFu | 0xF8u << 8, 2); run(40); mo_send(0, 0x90, 61, 100); mo_rt(0xF8);
      { char b[24]; ok(!strcmp(mon_says(b, mon_min), "CC 119 127 CH16") && !strcmp(mon_says(b, mon_mout), "C#4 ON 100 CH1"), "  the last each way, not the clock"); crow_in((const uint8_t *)"^^stream(1,2.5)\n\r", 17); mon_line(mon_out, "output[1].volts=0.5 output[2]()", 31); ok(!strcmp(mon_in, "stream(1,2.5)") && !strcmp(mon_out, "output[1].volts=0.5"), "  and crow's lines"); }
      shot("monitor"); turn(2, 1); turn(3, 1); press(1); ok(st_on == 2 && st_row == ST_MON, "  the knobs turn nothing"); press(0); ok(st_on == 1 && st_row == ST_MON, "  OCT-: the list"); shot("settings3"); press(0); page_to(PG_MIX);
      st_row = 0;
      /* the screen off: dark after five minutes, the sound going on; a touch only wakes it */
#define IDLE(min) for (int s = 0; s < (min) * 60; s++) { fm1_ms += 984; app_frame(fm1_ms); }
      run(100); IDLE(4); ok(!ui_shut, "SCREEN OFF: four minutes, lit"); IDLE(2); ok(ui_shut, "  five: dark");
      was = kn[K_ROLLS]; turn(3, 1); run(400); ok(!ui_shut && kn[K_ROLLS] == was, "  a turn wakes it, and turns nothing"); IDLE(6); ok(ui_shut, "  dark again");
      was = RN.play; midi_enqueue(0xBu | 0xB0u << 8 | (20u + K_ROLLS) << 16 | 0u << 24, 2); run(60); ok(ui_shut && !kn[K_ROLLS], "  MIDI plays on in the dark"); kn[K_ROLLS] = (uint8_t)prog0;
      press(BTN_PLAY); run(400); ok(!ui_shut && RN.play == was, "  PLAY wakes it, and does nothing else"); press(BTN_PLAY); ok(RN.play != was, "  the next press plays"); press(BTN_PLAY);
      bt_arm = 1; for (int s = 0; s < 360; s++) { fm1_ms += 984; bt_arm = 1; app_frame(fm1_ms); } ok(!ui_shut, "  REC on: lit"); bt_arm = 0; turn(5, 0); rn_dark = 0;
      run(300); press(1); run(400); dev_batt = 570; run(1100); dev_batt = 520; run(1100); ok(!rn_batt && !strcmp(st_text(ST_BATT), "LOW"), "BATTERY LOW"); shot("battery"); dev_batt = 0; run(1200); }
    ok(!writes, "nothing written to the flash");
    /* USB HOST on: its scan between the words and the code (Theo, 29 Dec: the port's state on every firmware) */
    { page_to(PG_CROW3); turn(0, 1); ok(rn_page == PG_ABOUT && ab_words == AB_WORDS, "SELECT: from CROW 3 to ABOUT"); turn(0, 1); ok(ab_words == AB_CODE, "  on: the code"); turn(0, 1); turn(0, 1); ok(ab_words == AB_MARK, "  the mark, and no further");
      turn(0, -1); turn(0, -1); ok(rn_page == PG_ABOUT && ab_words == AB_WORDS, "  back: the words"); turn(0, -1); ok(rn_page == PG_CROW3, "  then CROW 3"); }
    { char l[25]; rn_page = PG_ABOUT; ab_words = AB_WORDS; uh.on = 1; turn(2, 1); ok(ab_words == AB_USB, "ABOUT, the host on: KNOB 1 to USB HOST's scan");
      ok(ab_usb_line(0, l) && !strcmp(l, "NOTHING FOUND"), "  nothing plugged in");
      memcpy(uh_d[0].name, "EP-40 RIDDIM", 13); uh_d[0].addr = 1; uh_dg.root = UH_R_HUB; uh_dg.root_cls = 9; uh_dg.ports[0] = uh_dg.nbr[0] = 4; for (int i = 0; i < 4; i++) { uh_dg.res[0][i] = i ? UH_R_EMPTY : UH_R_MIDI; uh_dg.st[0][i] = 0x103; } uh_dg.ports[1] = uh_dg.nbr[1] = 4; for (int i = 0; i < 4; i++) uh_dg.res[1][i] = UH_R_EMPTY; run(120); ok(ab_usb_line(0, l) && !strcmp(l, "1 EP-40 RIDDIM"), "  a device: its name first"); shot("about-usb");
      for (int i = 0; i < 50; i++) turn(3, 1); ok(ab_top + (ab_usb_lines() > AB_ROWS ? AB_ROWS : 0u) == (ab_usb_lines() > AB_ROWS ? ab_usb_lines() : 0u), "  KNOB 2 scrolls, to the end"); turn(2, 1); ok(ab_words == AB_CODE, "  on: the code"); turn(2, -1); ok(ab_words == AB_USB && !ab_top, "  back: the scan, from its top");
      uh.on = 0; uh_d[0].addr = 0; memset(uh_d[0].name, 0, sizeof uh_d[0].name); run(120); ok(ab_words == AB_WORDS, "  the host off: the words"); turn(2, 1); ok(ab_words == AB_CODE, "  and straight to the code"); }
    printf("%d checks, %d failed\n", checks, fails); return fails != 0;
}
