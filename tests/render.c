/* SPDX-License-Identifier: GPL-3.0-only
 * The engine alone on the PC: checks, and renders to listen to.   cc -O2 -o build/render tests/render.c && build/render build */
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "../dsp/rinse.c"
static uint8_t ram[2][BRK_N]; static int16_t em[RN_ECHO]; static Rinse R;
static int fails, checks;
static void ok(int c, const char *w) { checks++; if (!c) { fails++; printf("FAIL %s\n", w); } }
static float l[RN_BLOCK], rr[RN_BLOCK];
static uint32_t f16(float bpm) { return (uint32_t)(44100.0f * 60.0f * 256.0f / (bpm * 4.0f)); }
static void fresh(int q, float bpm) { rinse_init(&R, ram[q], em); R.f16 = f16(bpm); }
static FILE *w; static uint32_t wn; static float pk; static double sum;
static void w_open(const char *dir, const char *n) { char p[300]; snprintf(p, 300, "%s/%s.wav", dir, n); w = fopen(p, "wb"); fseek(w, 44, 0); wn = 0; pk = 0; sum = 0; }
static void run(uint32_t blocks)
{
    while (blocks--) {
        rinse_block(&R, l, rr);
        for (int i = 0; i < RN_BLOCK; i++) {
            float a = fabsf(l[i]); if (a > pk) pk = a; sum += l[i] * l[i];
            if (w) { int16_t s[2] = {(int16_t)(l[i] * 32000), (int16_t)(rr[i] * 32000)}; fwrite(s, 2, 2, w); }
            wn++;
        }
    }
}
static void w_close(void)
{
    uint32_t b = wn * 4, v; uint16_t h;
    fseek(w, 0, 0); fwrite("RIFF", 1, 4, w); v = b + 36; fwrite(&v, 4, 1, w); fwrite("WAVEfmt ", 1, 8, w); v = 16; fwrite(&v, 4, 1, w);
    h = 1; fwrite(&h, 2, 1, w); h = 2; fwrite(&h, 2, 1, w); v = 44100; fwrite(&v, 4, 1, w); v = 176400; fwrite(&v, 4, 1, w);
    h = 4; fwrite(&h, 2, 1, w); h = 16; fwrite(&h, 2, 1, w); fwrite("data", 1, 4, w); fwrite(&b, 4, 1, w); fclose(w); w = 0;
}
static uint32_t bars(float bpm, float n) { return (uint32_t)(n * 4 * 60 / bpm * 44100 / RN_BLOCK); }

int main(int c, char **v)
{
    memcpy(ram[0], BRK_MU, BRK_N); rinse_decode4(BRK_AD, ram[1], 0, (BRK_N + 503) / 504);
    fresh(0, 136); double e = 0, s = 0;
    for (int i = 0; i < BRK_N; i++) { double d = rn_mu[ram[0][i]] - rn_mu[ram[1][i]]; e += d * d; s += rn_mu[ram[0][i]] * rn_mu[ram[0][i]]; }
    printf("4-bit against 8-bit: %.1f dB\n", 10 * log10(s / e)); ok(10 * log10(s / e) > 15, "the 4-bit break decodes");

    /* CHOP 0: the break straight: one voice that never starts again */
    fresh(0, 170); R.play = 1; R.restart = 1; run(8);
    int starts = 0; uint32_t most = 0; float last = 0;
    for (uint32_t b = 0; b < bars(170, 8); b++) { run(1); uint32_t n = 0; for (int i = 0; i < RN_VOICES; i++) { n += R.v[i].on; if (R.v[i].on && R.v[i].env < last) {} if (R.v[i].on && R.v[i].denv > 0) starts++; } if (n > most) most = n; }
    ok(most == 1 && !starts, "CHOP 0 is the break, seamless"); printf("  CHOP 0, 8 bars: %d restarts, %u voice at most\n", starts, most);
    ok(R.bars == 9 || R.bars == 8, "8 bars counted");

    /* the plan: the same seed the same; more CHOP keeps the edits there; the first step and the backbeat hold */
    fresh(0, 170); int bad = 0, kept = 1, edits[21] = {0};
    for (uint32_t sd = 1; sd < 400; sd++) {
        RnStep was[16]; R.seed = sd * 7919u;
        for (int ch = 0; ch <= 20; ch++) {
            R.chop = ch; rinse_plan(&R);
            if (R.plan[0].slice != 0 || R.plan[0].gap) bad++;
            for (int i = 2; i < 16; i += 4) if (BRK_CLASS[R.plan[i].slice] != 1) bad++;
            for (int i = 0; i < 16; i++) { edits[ch] += R.plan[i].slice != i; if (ch && ch <= 12 && was[i].slice != i && R.plan[i].slice != was[i].slice) kept = 0; }
            memcpy(was, R.plan, sizeof was);
        }
    }
    ok(!bad, "the first step and the backbeat hold"); ok(kept, "CHOP up keeps the edits there"); ok(!edits[0] && edits[20] > edits[10], "CHOP 0 none, more with more");
    printf("  steps changed of 16: CHOP 5 %.1f, 10 %.1f, 20 %.1f\n", edits[5] / 399.0, edits[10] / 399.0, edits[20] / 399.0);

    /* everything at once, long: never past full scale, never a NaN; every control anywhere */
    fresh(0, 174); R.play = 1; R.restart = 1; pk = 0; uint32_t x = 5;
    for (int k = 0; k < 40000; k++) {
        x = x * 1664525u + 1013904223u; uint32_t q = x >> 12;
        if (!(k & 15)) switch (q % 17) { case 0: R.chop = (q >> 5) % 21; rinse_plan(&R); break; case 1: R.rolls = (q >> 5) % 21; rinse_plan(&R); break; case 2: R.gaps = (q >> 5) % 21; rinse_plan(&R); break;
            case 3: R.h_stutter ^= 1; break; case 4: R.h_rev ^= 1; break; case 5: R.h_drop ^= 1; break; case 6: R.h_pitch ^= 1; break; case 7: R.h_filter ^= 1; break; case 8: R.h_space ^= 1; break;
            case 9: R.h_half ^= 1; break; case 10: R.keys = (q >> 5) & 0xFFFF; break; case 11: R.keys = 0; break; case 12: R.throw_next = 1; break; case 13: R.tune = (int8_t)((q >> 5) % 25) - 12; break;
            case 14: R.crunch = (q >> 5) % 21; break; case 15: R.sub_level = (q >> 5) % 21; break; default: R.f16 = f16(60 + (q >> 5) % 140); }
        run(1); for (int i = 0; i < RN_BLOCK; i++) if (!(fabsf(l[i]) <= 1.0f)) { ok(0, "in range"); k = 1 << 30; break; }
    }
    ok(pk > 0.1f && pk <= 1.0f, "soak: in range"); 
    /* DROP comes back on a bar; STOP goes quiet; a key plays its slice */
    fresh(0, 170); R.play = 1; R.restart = 1; run(bars(170, .4f)); R.h_drop = 1; run(40); R.h_drop = 0; run(20); ok(R.dropped, "DROP lasts to the bar"); run(bars(170, .6f)); ok(!R.dropped, "and is back on it");
    R.play = 0; run(60); int on = 0; for (int i = 0; i < RN_VOICES; i++) on += R.v[i].on; ok(!on, "STOP");
    pk = 0; R.keys = 1u << 2; run(60); ok(pk > 0.1f, "a white key"); R.keys = 0; run(60); on = 0; for (int i = 0; i < RN_VOICES; i++) on += R.v[i].on; ok(!on, "let go");
    /* the clock: 96 pulses a bar */
    fresh(0, 170); R.sync = 1; R.play = 1; R.restart = 1; run(1); for (int i = 0; i < 96 * 4; i++) { rinse_pulse(&R); run(2); } ok(R.bars == 4 || R.bars == 5, "a MIDI clock's bars");

    if (c > 1) {
        fresh(0, 170); R.sub_level = 12; R.play = 1; R.restart = 1; w_open(v[1], "rinse_demo"); uint32_t B = bars(170, 1);
        run(2 * B); R.chop = 9; R.rolls = 6; rinse_plan(&R); run(4 * B); R.throw_next = 1; run(2 * B); R.h_stutter = 1; R.stutter_div = 3; run(B / 4); R.h_stutter = 0; run(B * 3 / 4);
        R.h_filter = 1; run(B); R.h_drop = 1; R.h_filter = 0; run(B); R.h_drop = 0; R.gaps = 5; rinse_plan(&R); run(3 * B); R.half = 1; R.gaps = 0; R.rolls = 9; rinse_plan(&R); run(8 * B); R.half = 0; R.chop = 16; rinse_plan(&R); run(4 * B); R.throw_next = 1; run(B); R.play = 0; run(B * 2);
        printf("demo: %.1f s, peak %.2f, rms %.3f\n", wn / 44100.0, pk, sqrt(sum / wn)); w_close();
        for (int q = 0; q < 2; q++) { fresh(q, 170); R.play = 1; R.restart = 1; w_open(v[1], q ? "straight_4bit" : "straight_8bit"); run(4 * B); w_close(); }
    }
    printf("%d checks, %d failed\n", checks, fails); return fails != 0;
}
