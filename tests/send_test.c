/* SPDX-License-Identifier: GPL-3.0-only
 * A break sent over USB (app/send.c): the very messages the break editor sends (tests/send_dump.mjs), into the firmware on the PC (app_host.py), playing. */
#include <stdio.h>
#include <sys/mman.h>
#define FM1_TICKS_PER_US 24u
#define SXQ 64u
#define OFF 144u
uint32_t sim_room = 0x40000u; static uint8_t nor[0x100000]; static int writes, bad_at, bad_on, dead; static uint32_t lo = 0xFFFFFFFFu, hi;
static void where(uint32_t o, uint32_t n) { writes++; if (o < lo) lo = o; if (o + n > hi) hi = o + n; if (!((o >= 0x93000u && o + n <= 0x9D000u) || (o >= 0xB4000u && o + n <= 0xD8000u) || (o >= 0xEA000u && o + n <= 0xF8000u))) bad_at++; }
int sim_erase(uint32_t o) { where(o, 4096); if (dead) return 1; memset(nor + o, 0xFF, 4096); return 0; }
int sim_prog(uint32_t o, const uint8_t *p, uint32_t n) { where(o, n); if (dead) return 1; for (uint32_t i = 0; i < n; i++) { if (~nor[o + i] & p[i]) bad_on++; nor[o + i] &= p[i]; } return 0; }
int sim_read(uint32_t o, uint8_t *p, uint32_t n) { memcpy(p, nor + o, n); return 0; }
static uint16_t scr[240 * 240];
void sim_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p) { for (uint32_t r = 0; r < h; r++) for (uint32_t c = 0; c < w; c++) scr[(y + r) * 240 + x + c] = p[r * w + c]; }
static int fails, checks; static void ok(int c, const char *w) { checks++; if (!c) { fails++; printf("FAIL %s\n", w); } }
static int32_t o[2 * RN_BLOCK]; static uint32_t q, peak;
static void block(void) { app_audio_block(o, RN_BLOCK, 0); mo_r = mo_w; for (int i = 0; i < 2 * RN_BLOCK; i++) { uint32_t a = (uint32_t)(o[i] < 0 ? -(int64_t)o[i] : o[i]); if (a > peak) peak = a; } q += 320; if (q >= 441u * 16u) { q -= 441u * 16u; app_service(fm1_ms); app_frame(fm1_ms); } }
static void run(uint32_t ms) { for (uint32_t i = 0; i < ms * 441u / 320u; i++) block(); }
static void press(uint32_t b) { fm1_in.buttons |= 1u << b; fm1_in.pressed |= 1u << b; run(40); fm1_in.buttons &= ~(1u << b); run(40); }
static void power(void) { fm1_ms += 5000; app_boot_settings(); app_boot_storage(); app_boot_state(); app_master(1024); boot_done = 1; run(100); }
static uint8_t rx[8000]; static uint32_t rn;
static void take(void) { rn = 0; while (so_r != so_w) { uint32_t p = sx_out_q[so_r % SXQ], k = p & 15u, c = k == 5u ? 1u : k == 6u ? 2u : 3u; so_r++; for (uint32_t i = 0; i < c; i++) rx[rn++] = (uint8_t)(p >> (8u + 8u * i)); } }
static uint8_t syx[200000], brk[130000]; static uint32_t at[400], nm, len;
static void msg(const uint8_t *m, uint32_t n) { for (uint32_t i = 0; i < n; i++) { if (i == 9) app_sysex_byte(0xF8); app_sysex_byte(m[i]); } }
static int cmd(uint8_t c, int arg) { uint8_t m[7] = {0xF0, 0x7D, 'R', 'N', c, (uint8_t)arg, 0xF7}; take(); if (arg < 0) { m[5] = 0xF7; msg(m, 6); } else msg(m, 7); app_service(fm1_ms); take(); return rn > 6 && rx[4] == c + 0x10 ? rx[5] : -1; }
static int part(uint32_t i) { take(); msg(syx + at[i], at[i + 1] - at[i]); app_service(fm1_ms); take(); return rn == 8 && rx[4] == 0x31 ? rx[5] << 7 | rx[6] : -1; }
static int same(uint32_t n, const uint8_t *mu) { return !memcmp(rn_ram + n * BRK_N, mu, BRK_N); }
static uint32_t rd(const char *f, uint8_t *p, uint32_t n) { FILE *h = fopen(f, "rb"); if (!h) { printf("no %s\n", f); _Exit(2); } n = fread(p, 1, n, h); fclose(h); return n; }
static int sent(uint32_t n) { if (cmd(0x20, n)) return 0; for (uint32_t i = 0; i < nm; i++) part(i); return cmd(0x22, -1) == 0; }
static int keep2(uint8_t c, int n, int yes) { uint8_t m[8] = {0xF0, 0x7D, 'R', 'N', c, (uint8_t)n, 1, 0xF7}; if (!yes) m[6] = 0xF7; take(); msg(m, yes ? 8 : 7); app_service(fm1_ms); take(); for (int i = 0; !rn && i < 40; i++) { app_service(fm1_ms); take(); } return rn > 6 && rx[4] == c + 0x10 ? rx[5] : -1; }
static uint8_t was[0x100000];
static void kept_(void)
{
    power(); lo = 0xFFFFFFFFu; hi = 0; memset(nor, 0xFF, sizeof nor);
    ok(keep2(0x25, 0, 0) == 1, "KEEP: nothing sent, nothing to keep"); ok(sent(0), "one sent"); writes = 0;
    press(BTN_PLAY); run(100); ok(keep2(0x25, 0, 0) == 5 && !writes, "  while it plays: refused"); press(BTN_PLAY); run(300);
    memcpy(nor + 0xD2000, "FELU", 4); ok(keep2(0x25, 0, 0) == 4 && rx[6] == 1 && !writes, "  a Tessera project there: asks, nothing written");
    memset(nor + 0xD2000, 0xFF, 4); nor[0xF6123] = 7; ok(keep2(0x25, 0, 0) == 4 && rx[6] == 2 && !writes, "  another's: asks too");
    memset(nor + 0xA0000, 0x5A, 0x14000); memset(nor + 0xF8000, 0x5A, 0x8000); memset(nor + 0x9D000, 0x5A, 0x3000); memset(nor + 0xD8000, 0x5A, 0x8000); memset(nor + 0xE5000, 0x5A, 0x5000); memcpy(was, nor, sizeof nor);
    ok(keep2(0x25, 0, 1) == 0 && kp_has[0] && rn_kept[0] && !strcmp(rn_said, "KEPT A"), "  with a yes: KEPT A"); ok(same(0, brk + OFF), "  and it plays on as it was");
    ok(!memcmp(was + 0xA0000, nor + 0xA0000, 0x32000) && !memcmp(was + 0x9D000, nor + 0x9D000, 0x3000) && !memcmp(was + 0xD8000, nor + 0xD8000, 0x1C000) && !memcmp(was + 0xF8000, nor + 0xF8000, 0x8000), "  the other projects, presets, settings and the key as they were");
    { int b = 0; for (uint32_t i = 0; i < 20; i++) for (uint32_t k = 0; k < 80; k++) b += nor[kp_at(0, i) + 3840 + k] != 0xFF; ok(!b, "  where the update loader looks, all erased"); }
    power(); ok(rn_sent[0] && rn_kept[0] && same(0, brk + OFF) && !strcmp(rinse_break(0)->name, "SENT ONE") && !memcmp(RN.cls, brk + 32, 16) && !rn_sent[1], "power off and on: it is there"); (void)cmd(0x24, -1); ok(rx[5] == 7 && rx[18] == 0, "  and says it is kept");
    kn[K_BITS] = 1; run(2000); ok(!same(0, brk + OFF), "BITS 4"); kn[K_BITS] = 0; run(2000); ok(same(0, brk + OFF), "  BITS 8: a kept one is 8-bit again"); kn[K_BITS] = 1; run(100); kn[K_BITS] = 0; run(2000); ok(same(0, brk + OFF), "  turned back halfway too");
    ok(sent(1) && sent(2) && keep2(0x25, 1, 0) == 0 && keep2(0x25, 2, 0) == 0, "B and C kept: free places, no question"); power(); ok(rn_kept[0] && rn_kept[1] && rn_kept[2] && same(1, brk + OFF) && same(2, brk + OFF), "  all three there at power-on"); { int w = writes; ok(keep2(0x25, 1, 0) == 0 && writes == w, "  kept already: not written again"); }
    nor[0xC9000] ^= 1; nor[0xC9000] &= 0xFE; power(); ok(!rn_sent[1] && same(1, RINSE_BREAK_B.mu) && rn_kept[2], "Tessera saved over B's: the installed B plays, C stays");
    { RinseBreak *b = (RinseBreak *)&RINSE_BREAK_C; mprotect((void *)((uintptr_t)b & ~4095ul), sizeof *b + 8192, 7); char nm_[12]; memcpy(nm_, b->name, 12); uint8_t r = b->ring[3]; b->ring[3] ^= 9; power(); ok(rn_kept[2], "an update of Rinse, another built-in C: the kept one stays"); memcpy(b->name, "MINE", 5); power(); ok(!rn_sent[2] && kp_has[2] && !strcmp(rinse_break(2)->name, "MINE"), "a break of yours installed after it: that one plays"); memcpy(b->name, nm_, 12); b->ring[3] = r; power(); ok(rn_kept[2], "  as before"); }
    ok(cmd(0x23, 2) == 0 && same(2, RINSE_BREAK_C.mu) && kp_has[2], "the installed C for now"); power(); ok(rn_kept[2], "  the kept one again at power-on");
    ok(keep2(0x26, 2, 0) == 0 && !rn_sent[2] && !kp_has[2] && same(2, RINSE_BREAK_C.mu), "taken off: the installed C"); { int b = 0; for (uint32_t i = 0xB4000; i < 0xC8000; i++) b += nor[i] != 0xFF; ok(!b, "  its place left empty"); } ok(keep2(0x26, 2, 0) == 1, "  once"); power(); ok(!rn_sent[2], "  for good");
    /* cut off at every sector: never half a break */
    { int b = 0; for (int cut = 0; cut < 21; cut++) { sent(2); uint8_t m[7] = {0xF0, 0x7D, 'R', 'N', 0x25, 2, 0xF7}; memset(nor + 0xB4000, 0xFF, 0x14000); msg(m, 7); for (int k = 0; k <= cut; k++) app_service(fm1_ms); kp_on = 0; power(); b += rn_sent[2] != 0 || !same(2, RINSE_BREAK_C.mu); } ok(!b, "a power cut at any sector: the installed one plays"); }
    memset(nor + 0xB4000, 0xFF, 0x14000); power(); sent(2); dead = 1; ok(keep2(0x25, 2, 0) == 2 && !rn_kept[2] && same(2, brk + OFF), "the flash refuses: it says so, and the sent one plays on"); dead = 0; ok(keep2(0x25, 2, 0) == 0, "  again: kept");
    { uint8_t m[7] = {0xF0, 0x7D, 'R', 'N', 0x26, 2, 0xF7}; msg(m, 7); app_service(fm1_ms); app_service(fm1_ms); RN.play = 1; take(); app_service(fm1_ms); take(); ok(rx[4] == 0x36 && rx[5] == 5 && !rn_kept[2] && same(2, brk + OFF), "PLAY while it is taken off: it stops there, still playing it"); RN.play = 0; power(); ok(!rn_sent[2], "  gone at power-on"); }
    kn[K_BITS] = 1; sent(2); run(2000); ok(keep2(0x25, 2, 0) == 6, "4-bit already: send it again"); kn[K_BITS] = 0;
    ok(!bad_at, "nothing written outside the three places"); ok(!bad_on, "nothing written over what wasn't erased");
}
int main(void)
{
    static const uint32_t IO[][2] = {{0x10000u, 0x60000u}, {0x1C00000u, 0x80000u}, {0x1EE0000u, 0x10000u}};
    for (int i = 0; i < 3; i++) mmap((void *)(uintptr_t)IO[i][0], IO[i][1], 3, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED, -1, 0);
    memset(nor, 0xFF, sizeof nor); fm1_ms = 1000;
    len = rd("build/sent.syx", syx, sizeof syx); rd("build/sent.brk", brk, sizeof brk);
    for (uint32_t i = 0; i < len; i++) if (syx[i] == 0xF0) at[nm++] = i;
    at[nm] = len;
    power(); ok(nm == SB_N + 1, "as many messages as the FM-1 expects");
    { int bad = 0, i; press(BTN_PLAY); kn[K_MIXB] = 20; run(300); ok(cmd(0x20, 1) == 0, "one for B: go on"); peak = 0;
      for (i = 0; i < (int)nm; i++) { bad += part((uint32_t)i) != i; run(3); } ok(!bad, "every part taken, while it plays"); ok(peak > 1000, "  and it goes on playing"); }
    ok(!rn_sent[1], "not there before the end"); ok(cmd(0x22, -1) == 0 && rn_sent[1] && !rn_busy, "the end: it plays"); ok(!strcmp(rn_said, "NEW B"), "  NEW B");
    ok(same(1, brk + OFF), "  its sound, byte for byte"); ok(same(0, RINSE_BREAK.mu) && same(2, RINSE_BREAK_C.mu), "  A and C untouched");
    ok(!strcmp(rinse_break(1)->name, "SENT ONE") && rinse_break(1)->bpm == 172 && !memcmp(&RN.cls[16], brk + 32, 16) && !memcmp(rinse_ring(16), brk + 48, 96), "  its name, tempo, kinds and ring");
    (void)cmd(0x24, -1); ok(rn == 5 + 39 + 1 && !rx[5] && rx[18] == 1 && !memcmp(rx + 19, "SENT ONE", 9) && !rx[31], "what plays: B a sent one, by name");
    run(3000);
    { float e = 0, s = 0; kn[K_BITS] = 1; run(2000); for (uint32_t i = 0; i < BRK_N; i++) { const float a = rn_mu[brk[OFF + i]], b = rn_mu[rn_ram[BRK_N + i]]; s += a * a; e += (a - b) * (a - b); }
      printf("  4-bit: the signal is %.0f times the noise\n", s / e); ok(s / e > 30 && e > 0, "BITS 4: it is made 4-bit too"); static uint8_t w[BRK_N]; memcpy(w, rn_ram + BRK_N, BRK_N);
      kn[K_BITS] = 0; run(2000); ok(same(0, RINSE_BREAK.mu) && !memcmp(w, rn_ram + BRK_N, BRK_N), "BITS 8: the installed are 8-bit again, the sent one as it was"); kn[K_BITS] = 1; run(2000); ok(!memcmp(w, rn_ram + BRK_N, BRK_N), "  and never twice through it"); kn[K_BITS] = 0; run(2000); }
    /* damage, gaps, more at once than there is room for */
    ok(cmd(0x20, 2) == 0, "one for C"); syx[at[5] + 40] ^= 1; ok(part(5) == -1, "a damaged part: not taken"); syx[at[5] + 40] ^= 1;
    for (uint32_t i = 0; i < nm; i++) if (i != 7) part(i); ok(cmd(0x22, -1) == 1 && rn_busy == 3, "one missing: it says so, and waits"); ok(part(7) == 7 && cmd(0x22, -1) == 0 && same(2, brk + OFF), "  sent, then whole");
    ok(cmd(0x20, 0) == 0, "six at once"); take(); msg(syx, at[6]); app_service(fm1_ms); take(); ok(rn == 32, "  four taken, the rest not answered"); for (uint32_t i = 0; i < nm; i++) part(i); ok(cmd(0x22, -1) == 0 && same(0, brk + OFF), "  sent again: whole");
    ok(cmd(0x23, 0) == 0 && same(0, RINSE_BREAK.mu) && !rn_sent[0], "the installed one again");
    { const uint32_t c = at[nm - 1] + 6 + 144 * 8 / 7 + 2; (void)c; uint8_t was = rn_ram[0]; cmd(0x20, 0); for (uint32_t i = 0; i < nm; i++) part(i); rn_ram[100] ^= 1; ok(cmd(0x22, -1) == 2 && !rn_busy && rn_ram[0] == was && same(0, RINSE_BREAK.mu), "the whole isn't sound: dropped, the installed one back"); }
    cmd(0x20, 0); for (uint32_t i = 0; i < 90; i++) part(i); run(1000); ok(rn_busy, "cut off: it waits"); run(4000); ok(!rn_busy && same(0, RINSE_BREAK.mu) && !rn_sent[0], "  then the installed one is back"); ok(part(3) == -1, "  and a late part goes nowhere");
    ok(cmd(0x22, -1) == 1, "an end without a start"); ok(cmd(0x20, 3) == 1 && cmd(0x20, 127) == 1 && !rn_busy, "no such place");
    cmd(0x20, 0); part(1); cmd(0x20, 1); ok(same(0, RINSE_BREAK.mu) && rn_busy == 2, "another begun: the first is dropped"); cmd(0x23, 1); ok(!rn_busy && same(1, RINSE_BREAK_B.mu), "  and left");
    { const uint8_t ask[6] = {0xF0, 0x7D, 'R', 'N', 1, 0xF7}; take(); msg(ask, 6); app_service(fm1_ms); take(); ok(rn > 6 && rx[4] == 0x10, "the backup answers as before"); }
    run(2000); ok(!writes, "nothing written to the flash"); power(); ok(!rn_sent[2] && same(2, RINSE_BREAK_C.mu), "power off and on: the installed ones");
    kept_();
    printf("send_test: %d checks, %d failed\n", checks, fails); return fails != 0;
}
