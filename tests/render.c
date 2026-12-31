/* SPDX-License-Identifier: GPL-3.0-only
 * The engine alone on the PC: checks, and renders to listen to.   cc -O2 -o build/render tests/render.c && build/render build */
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "../dsp/pad.c"
#include "../dsp/rinse.c"
static uint8_t ram[2][BREAKS * BRK_N]; static int16_t em[RN_ECHO]; static Rinse R;
static int fails, checks;
static void ok(int c, const char *w) { checks++; if (!c) { fails++; printf("FAIL %s\n", w); } }
static float l[RN_BLOCK], rr[RN_BLOCK];
static uint32_t f16(float bpm) { return (uint32_t)(44100.0f * 60.0f * 256.0f / (bpm * 4.0f)); }
static void fresh(int q, float bpm) { rinse_init(&R, ram[q], em); R.f16 = f16(bpm); R.bass_level = 0; }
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
    for (uint32_t k = 0; k < BREAKS; k++) { memcpy(ram[0] + k * BRK_N, rinse_break(k)->mu, BRK_N); rinse_decode4(rinse_break(k)->ad, ram[1] + k * BRK_N, 0, (BRK_N + 503) / 504); }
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
            for (int i = 2; i < 16; i += 4) if (rinse_break(0)->cls[R.plan[i].slice] != 1) bad++;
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
        if (!(k & 15)) switch (q % 28) { case 0: R.chop = (q >> 5) % 21; rinse_plan(&R); break; case 1: R.rolls = (q >> 5) % 21; rinse_plan(&R); break; case 2: R.gaps = (q >> 5) % 21; rinse_plan(&R); break;
            case 3: R.h_stutter ^= 1; break; case 4: R.h_rev ^= 1; break; case 5: R.h_drop ^= 1; break; case 6: R.h_pitch ^= 1; break; case 7: R.h_filter ^= 1; break; case 8: R.h_space ^= 1; break;
            case 9: R.h_half ^= 1; break; case 10: R.keys = (q >> 5) & 0xFFFF; break; case 11: R.keys = 0; break; case 12: R.throw_next = 1; break; case 13: R.tune = (int8_t)((q >> 5) % 25) - 12; break;
            case 14: R.crunch = (q >> 5) % 21; R.rverb = (q >> 7) % 21; R.tail = (q >> 4) % 21; R.rbrk = (q >> 9) % 21; break; case 26: R.filt = (q >> 5) % 41; break; case 27: R.solo = (q >> 5) % 5; R.mute3 = q >> 9 & 15; break; case 24: R.preso = (q >> 5) % 21; R.ptone = (q >> 7) % 26; R.psound = (q >> 6) % 3; R.pplay = (q >> 8) % 5; R.prate = (q >> 9) % 6; R.psweep = (q >> 4) % 21; R.poct = (q >> 10) % 5; R.pnotes = q >> 11 & 3; R.chord = (q >> 5) % 8; R.prog = (q >> 6) % 14; R.pgbar = q >> 9 & 3; R.pgbas = q >> 8 & 1; R.pevol = (q >> 7) % 21; for (int i = 0; i < 8; i++) R.pg_own[i] = (q >> i) % 8; break; case 15: R.bass_level = (q >> 5) % 21; break; case 16: R.pad_level = (q >> 5) % 21; break; case 17: R.line = (q >> 5) % 4; rinse_plan(&R); break; case 18: R.drive = (q >> 5) % 21; R.btone = (q >> 9) % 21; R.decay = (q >> 7) % 21; R.bsnd = q >> 6 & 1; R.rdet = (q >> 8) % 21; R.rswim = (q >> 4) % 21; R.rsub = (q >> 10) % 21; R.rrate = (q >> 9) % RS_N; break; case 19: R.bkeys = (q >> 5) & 0xFFFF; break; case 23: R.mix[0] = (q >> 5) % 21; R.mix[1] = (q >> 7) % 21; R.mix[2] = (q >> 9) % 21; R.hold = (q >> 6) % 5; for (int i = 0; i < 3; i++) R.from[i] = (q >> (5 + 2 * i)) & 3; R.key_brk = (q >> 11) % 3; rinse_plan(&R); break; case 22: R.bend = (int)((q >> 5) % 25) - 12; R.st_bend = (int)((q >> 7) % 25) - 12; R.bend_many = (q >> 9) % 21; R.bend_flip = (q >> 6) % 21; break; case 21: R.kit_level = (q >> 5) % 21; R.kit_x = (q >> 8) % 21; R.kit_y = (q >> 6) % 21; R.kit_fol = (q >> 9) % 3; R.k_kick = (q >> 7) % 21; R.k_hard = (q >> 4) % 21; R.k_snare = (q >> 10) % 21; R.k_hats = R.k_dec = (q >> 11) % 21; break; case 20: R.bkeys = 0; R.pkeys = q >> 5 & 0x7F; break; default: R.pkeys = 0; R.move = q >> 14 & 3; R.key = (q >> 6) % 12; R.f16 = f16(60 + (q >> 5) % 140); }
        run(1); for (int i = 0; i < RN_BLOCK; i++) if (!(fabsf(l[i]) <= 1.0f)) { ok(0, "in range"); k = 1 << 30; break; }
    }
    ok(pk > 0.1f && pk <= 1.0f, "soak: in range"); 
    /* the PAD: RESO 0 as it was, a peak at the cutoff with it up, and in range at every setting; PLAY's steps in time; its sweep */
    { double lv[3]; for (int k = 0; k < 3; k++) { fresh(0, 170); R.brk_level = R.echo = 0; R.pad_level = 14; R.ptone = 12; R.preso = k * 10; R.play = R.restart = 1; run(6000); sum = 0; wn = 0; pk = 0; run(6000); lv[k] = 10 * log10(sum / wn); printf("  pad, RESO %d: %.1f dB, peak %.2f\n", k * 10, lv[k], pk); ok(pk < .8f, "the pad with RESO"); }
      for (int s = 0; s < 3; s++) for (int p = 0; p < 5; p++) { fresh(0, 170); R.brk_level = R.echo = 0; R.pad_level = 20; R.ptone = 25; R.preso = 20; R.psweep = 20; R.psound = s; R.pplay = p; R.poct = (s + p) % 5; R.pnotes = p % 4; R.swell = 0; R.play = R.restart = 1; pk = 0; run(400); int opens = 0, was = 0; for (uint32_t b = 0; b < bars(170, 4); b++) { run(1); const int op = R.pad.left > 0; opens += op && !was; was = op; for (int i = 0; i < RN_BLOCK; i++) if (!(fabsf(l[i]) <= 1.0f)) ok(0, "the pad in range"); }
        ok(pk > .02f, "a pad"); if (p) ok(opens >= 31 && opens <= 33, "PLAY at 1/8: eight a bar"); } }
    /* PERFORM: ONLY a break, a break muted, the DRUMS alone; FILT in the middle does nothing, and takes the right end off either way */
    for (int k = 0; k < 6; k++) { int in[3] = {0}, kit = 0; fresh(0, 170); R.mix[0] = R.mix[1] = R.mix[2] = 20; R.hold = 0; R.kit_level = 12; R.kit_fol = KIT_KICK; rinse_plan(&R); R.play = R.restart = 1; run(300);
        if (k < 4) R.solo = k + 1; else R.mute3 = k == 4 ? 2 : 15; run(600); pk = 0;
        for (uint32_t b = 0; b < bars(170, 4); b++) { run(1); for (int i = 0; i < RN_VOICES; i++) if (R.v[i].on) in[R.v[i].slice / 16]++; kit += R.kit.k_on; }
        printf("  %s %d: %d %d %d, kick %d\n", k < 4 ? "ONLY" : "MUTE", k < 4 ? k + 1 : k, in[0] > 0, in[1] > 0, in[2] > 0, kit > 0);
        for (int n = 0; n < 3; n++) ok((in[n] > 0) == (k < 3 ? n == k : k == 4 ? n != 1 : 0), "the breaks heard"); ok((kit > 0) == (k != 5), "the DRUMS go on, but muted"); }
    { double lo[5], hi[5]; static float a[2][RN_BLOCK * 400]; int same = 1; for (int k = 0; k < 5; k++) { fresh(0, 170); R.echo = 0; R.filt = k * 10; R.play = R.restart = 1; run(3000); float y = 0; lo[k] = hi[k] = 0; for (int b = 0; b < 4000; b++) { run(1); for (int i = 0; i < RN_BLOCK; i++) { y += (l[i] - y) * .08f; lo[k] += y * y; hi[k] += (l[i] - y) * (l[i] - y); } } }
      for (int k = 0; k < 2; k++) { fresh(0, 170); R.play = R.restart = 1; run(100); if (k) { R.filt = 0; run(1500); R.filt = 20; run(1500); } else run(3000); for (int b = 0; b < 400; b++) { run(1); memcpy(a[k] + b * RN_BLOCK, l, sizeof l); } } for (int i = 0; i < RN_BLOCK * 400; i++) same &= a[0][i] == a[1][i];
      printf("  FILT 0 10 20 30 40: lows %.0f %.0f %.0f %.0f %.0f dB, highs %.0f %.0f %.0f %.0f %.0f dB\n", 10 * log10(lo[0]), 10 * log10(lo[1]), 10 * log10(lo[2]), 10 * log10(lo[3]), 10 * log10(lo[4]), 10 * log10(hi[0]), 10 * log10(hi[1]), 10 * log10(hi[2]), 10 * log10(hi[3]), 10 * log10(hi[4]));
      ok(hi[0] < hi[1] && hi[1] < hi[2] && lo[4] < lo[3] && lo[3] < lo[2], "FILT each way"); ok(same, "back in the middle, exactly as without it"); }
    /* DROP comes back on a bar; STOP goes quiet; a key plays its slice */
    fresh(0, 170); R.play = 1; R.restart = 1; run(bars(170, .4f)); R.h_drop = 1; run(40); R.h_drop = 0; run(20); ok(R.dropped, "DROP lasts to the bar"); run(bars(170, .6f)); ok(!R.dropped, "and is back on it");
    R.play = 0; run(60); int on = 0; for (int i = 0; i < RN_VOICES; i++) on += R.v[i].on; ok(!on, "STOP");
    pk = 0; R.keys = 1u << 2; run(60); ok(pk > 0.1f, "a white key"); R.keys = 0; run(60); on = 0; for (int i = 0; i < RN_VOICES; i++) on += R.v[i].on; ok(!on, "let go");
    /* the clock: 96 pulses a bar */
    fresh(0, 170); R.sync = 1; R.play = 1; R.restart = 1; run(1); for (int i = 0; i < 96 * 4; i++) { rinse_pulse(&R); run(2); } ok(R.bars == 4 || R.bars == 5, "a MIDI clock's bars");

    /* the bass: in tune (its zero crossings), DECAY, a line that LOCK keeps, the pad's chord in the key */
    for (int k = 0; k < 12; k += 5) {
        fresh(0, 170); R.key = k; R.brk_level = 0; R.bass_level = 16; R.punch = 0; R.decay = 20; R.drive = 0; R.bkeys = 1; run(200);
        int zc = 0; float was = 0, first = -1, lastz = 0; for (int b = 0; b < 1400; b++) { run(1); for (int i = 0; i < RN_BLOCK; i++) { if (was <= 0 && l[i] > 0) { float t = b * 32 + i - l[i] / (l[i] - was); if (first < 0) first = t; else zc++; lastz = t; } was = l[i]; } }
        float hz = zc * 44100.0f / (lastz - first), want = 440 * powf(2, (rinse_note(&R, 0, 1) - 69) / 12.0f); ok(fabsf(1200 * log2f(hz / want)) < 4, "the bass in tune"); printf("  bass, key %d: %.2f Hz (%.2f)\n", k, hz, want);
    }
    /* the REESE: in tune; its low end steady while the top beats; it holds; as loud as the 808; no click as SND changes under a note; quiet after STOP */
    for (int k = 0; k < 12; k += 5) {
        fresh(0, 170); R.key = k; R.brk_level = R.echo = 0; R.bass_level = 14; R.punch = 0; R.decay = 20; R.bsnd = BS_REESE; R.bkeys = 1; run(300);
        static float y[RN_BLOCK * 5600]; for (int b = 0; b < 5600; b++) { run(1); for (int i = 0; i < RN_BLOCK; i++) y[b * RN_BLOCK + i] = 0.5f * (l[i] + rr[i]); }
        const float want = 440 * powf(2, (rinse_note(&R, 0, 1) - 69) / 12.0f); const int N = RN_BLOCK * 700; float lo = 1e9f, hi = 0, tl = 1e9f, th = 0, best = 0, bestc = 99;
        for (int w8 = 0; w8 < 8; w8++) { double a = 0, b = 0, t = 0; for (int i = 0; i < N; i++) { const double p = 2 * M_PI * want * i / 44100, x = y[w8 * N + i], h = .5 - .5 * cos(2 * M_PI * i / N); a += x * cos(p) * h; b += x * sin(p) * h; }
            for (int m = 6; m < 14; m++) { double c1 = 0, s1 = 0; for (int i = 0; i < N; i++) { const double p = 2 * M_PI * m * want * i / 44100, h = .5 - .5 * cos(2 * M_PI * i / N); c1 += y[w8 * N + i] * cos(p) * h; s1 += y[w8 * N + i] * sin(p) * h; } t += c1 * c1 + s1 * s1; }
            const float g = sqrt(a * a + b * b), u = sqrt(t); if (g < lo) lo = g; if (g > hi) hi = g; if (u < tl) tl = u; if (u > th) th = u; }
        for (int c = -40; c <= 40; c += 2) { double a = 0, b = 0; const double f = want * pow(2, c / 1200.); for (int i = 0; i < 8 * N; i++) { const double p = 2 * M_PI * f * i / 44100; a += y[i] * cos(p); b += y[i] * sin(p); } if (a * a + b * b > best) { best = a * a + b * b; bestc = c; } }
        printf("  reese, key %d: %+.0f cents; over 4 s its fundamental moves %.1f dB, its top %.1f dB\n", k, bestc, 20 * log10(hi / lo), 20 * log10(th / tl));
        ok(fabsf(bestc) <= 2, "the reese in tune"); ok(hi < lo * 1.6f, "  its low end steady"); ok(th > tl * 1.3f, "  its top moving"); }
    { double lv[2]; for (int s = 0; s < 2; s++) { fresh(0, 170); R.brk_level = R.echo = 0; R.bass_level = 13; R.key = 5; R.bsnd = s; R.play = R.restart = 1; sum = 0; wn = 0; run(bars(170, 8)); lv[s] = 10 * log10(sum / wn); }
      printf("  LONG, by RMS: 808 %.1f dB, reese %.1f dB\n", lv[0], lv[1]); ok(fabs(lv[0] - lv[1]) < 3, "the reese about as loud"); }
    { float e[2]; for (int d = 0; d < 2; d++) { fresh(0, 170); R.bsnd = BS_REESE; R.bass_level = 13; R.decay = d * 20; R.bkeys = 1; run(4 * 1378); e[d] = R.b.env; } printf("  reese held 4 s: DEC 0 %.4f, DEC 20 %.2f\n", e[0], e[1]); ok(e[0] < .001f && e[1] > .7f, "DEC: plucked to held"); }
    { float worst[2] = {0}; for (int sw = 0; sw < 2; sw++) { fresh(0, 170); R.brk_level = R.echo = 0; R.bass_level = 13; R.decay = 20; R.drive = 0; R.btone = 2; R.rswim = 0; R.bkeys = 1; run(200); float was = l[31]; for (int b = 0; b < 4000; b++) { if (sw && b % 100 == 50) R.bsnd ^= 1; if (!sw && b == 2000) R.bsnd = 1; if (!sw && b >= 2000 && b < 2050) { run(1); was = l[31]; continue; } run(1); for (int i = 0; i < RN_BLOCK; i++) { const float d = fabsf(l[i] - was); if (d > worst[sw]) worst[sw] = d; was = l[i]; } } }
      printf("  the biggest step, each held: %.3f; SND changing: %.3f\n", worst[0], worst[1]); ok(worst[1] < worst[0] * 1.6f, "SND under a note: no click"); }
    /* SRAT: as many swings as it says, each lowest on its line; the same each time from PLAY; halftime twice as long; stopped, from the key */
    for (int h = 0; h < 2; h++) for (int k = 1; k < (int)RS_N; k++) { static float a[2][16000]; int n = 0, dips = 0, late = 0, same = 1; const float l = RS_16[k] * (h ? 2 : 1);
        for (int go = 0; go < 2; go++) { fresh(0, 170); R.brk_level = R.echo = 0; R.bass_level = 13; R.bsnd = BS_REESE; R.decay = 20; R.rswim = 14; R.rrate = k; R.half = h; R.play = R.restart = 1; run(1); for (n = 0; n < 16000 && n < (int)bars(170, 8); n++) { run(1); a[go][n] = R.b.sm; } }
        for (int i = 0; i < n; i++) same &= a[0][i] == a[1][i];
        for (int i = 2; i + 2 < n; i++) if (a[0][i] < -.8f && a[0][i] <= a[0][i - 1] && a[0][i] < a[0][i + 1]) { const float s16 = i * 32 / (44100.0f * 60 / 170 / 4), bar = h ? 32 : 16, in = l > bar ? fmodf(s16, l) : fmodf(fmodf(s16, bar), l); dips++; late += in > .12f * l + .15f && in < .9f * l - .1f; }
        const int want = k == 6 ? 8 / (h + 1) * 6 : (int)(128 / l + .5f); if (abs(dips - want) > 2 || late || !same) { printf("  SRAT %d, half %d: %d swings (%d), %d off, same %d\n", k, h, dips, want, late, same); ok(0, "SRAT"); } else ok(1, ""); }
    { fresh(0, 170); R.bsnd = BS_REESE; R.decay = 20; R.rswim = 14; R.rrate = 4; R.bkeys = 1; run(12); const float a = R.b.sm; run((uint32_t)(44100 * 60 / 170.0f / 32)); ok(a < -.9f && R.b.sm > .9f, "  stopped: from the key, half a swing in a beat"); }
    { float worst = 0, was = 0; fresh(0, 170); R.brk_level = R.echo = 0; R.bass_level = 13; R.bsnd = BS_REESE; R.decay = 20; R.drive = 0; R.btone = 2; R.rswim = 20; R.rrate = 6; R.play = R.restart = 1; for (int b = 0; b < 9000; b++) { run(1); for (int i = 0; i < RN_BLOCK; i++) { const float d = fabsf(l[i] - was); if (b > 100 && d > worst) worst = d; was = l[i]; } } printf("  SRAT 3/16 at its most: the biggest step %.3f\n", worst); ok(worst < .12f, "  no click where it starts over"); }
    fresh(0, 170); R.brk_level = R.echo = 0; R.bass_level = 13; R.bsnd = BS_REESE; R.play = R.restart = 1; run(4000); R.play = 0; run(1000); pk = 0; run(200); ok(pk < 1e-4f && R.b.amp == 0, "the reese quiet after STOP");
    for (int ln = 0; ln < 3; ln++) { int n = 0; for (uint32_t sd = 1; sd < 200; sd++) { R.seed = sd; R.line = ln; R.chop = 9; R.density = R.wander = sd % 21; rinse_plan(&R); RnNote a[16]; memcpy(a, R.bline, sizeof a); rinse_plan(&R); if (memcmp(a, R.bline, sizeof a)) ok(0, "a locked line"); for (int i = 0; i < 16; i++) n += a[i].deg != RN_REST; if (a[0].deg != 0) ok(ln == 0, "the line starts on the root"); } printf("  line %d: %.1f notes a 2 bars\n", ln, n / 199.0); }
    /* STEPS: two bars placed, a 32nd among them; each once a phrase, on its place */
    fresh(0, 150); R.line = LINE_STEPS; R.phrase = 2; R.bt_note[0] = 13; R.bt_len[0] = 4; R.bt_note[13] = 16; R.bt_len[13] = 2; R.bt_note[32 + 24] = 11; R.bt_len[56] = 3; R.bt_feel[56] = BF_SLIDE; R.brk_level = 0; R.bass_level = 14; R.play = 1; R.restart = 1;
    { int got[3] = {0}, off = 0; float t = 0, pl = 44100 * 60 / 150.0f / 8; int root = rinse_note(&R, 0, 1); R.bass_note = 0;
      for (uint32_t b = 0; b < bars(150, 4); b++, t += 32) { R.bass_note = 0; run(1); if (!R.bass_note) continue; float at = fmodf(t, 64 * pl) / pl; int k = R.bass_note - root; int w = k == 0 ? 0 : k == 3 ? 1 : 2; float want = w == 0 ? 0 : w == 1 ? 13 : 56, d = at - want; if (d > 32) d -= 64; got[w]++; if (d < -.05f || d > 0.05f) off++; }
      printf("  STEPS, 4 bars: %d %d %d, %d off their place\n", got[0], got[1], got[2], off); ok((got[0] == 2 || got[0] == 3) && got[1] == 2 && got[2] == 2 && !off, "each placed note once a phrase, on its place"); }
    fresh(0, 150); R.line = LINE_RIFF; rinse_plan(&R); { int n = 0, m = 0; for (int i = 0; i < 8; i++) n += R.bline[i].deg != RN_REST; rinse_from_line(&R); for (int i = 0; i < 128; i++) m += R.bt_note[i] != 0; ok(n == m && m, "the made line copied into the steps"); }
    fresh(0, 170); R.brk_level = 0; R.pad_level = 16; R.play = 1; R.restart = 1; pk = 0; run(bars(170, 2)); ok(pk > 0.03f && pk < 0.6f, "the pad"); printf("  pad peak %.2f, %d notes\n", pk, pad_count(&R.pad)); R.play = 0; run(5000); pk = 0; run(100); ok(pk < 0.002f, "the pad lets go");
    /* EVOLVE: a phrase starts home and ends near it, never the same twice running, in the key, nothing a semitone from the bass's root that wasn't there, the same each time; SEMI and GLIDE */
    { int seen = 0, moved = 0, all = 0, bad = 0, far = 0;
      for (int ph = 0; ph < 3; ph++) for (int ch = 0; ch < 5; ch++) for (int amt = 1; amt <= 20; amt += (amt == 1 ? 4 : 5)) for (int mv = 0; mv < 4; mv += 3) {
        uint8_t log[2][40]; const uint32_t len = 4u << ph;
        for (int go = 0; go < 2; go++) {
          fresh(0, 200); R.brk_level = R.echo = 0; R.pad_level = 12; R.chord = ch; R.key = (ch * 5) % 12; R.pevol = amt; R.pebar = ph; R.move = mv; R.pnotes = 3; R.play = R.restart = 1; uint32_t was = 0, last = 0;
          while (was < 40) { run(1); if (R.bars == was) continue; was = R.bars; const uint32_t b = was - 1; if (b >= 40) break; log[go][b] = R.ev; all++; moved += R.ev != 0; seen |= 1 << R.ev;
            bad += b % len == 0 && R.ev; bad += R.ev && R.ev == last; bad += EV_FROM[R.ev] > amt; far += b % len == len - 1 && EV_FROM[R.ev] > 6; last = R.ev;
            float f[4]; int n = rinse_pad_notes(&R, R.ev, f, 0); if (!n) n = rinse_pad_notes(&R, 0, f, 0); bad += n < 2; bad += R.pad.nwant < 2;
            for (int i = 0; i < n; i++) { int in = 0; for (int d = 0; d < 7; d++) in |= ((int)f[i] - R.key - RN_MINOR[d] + 120) % 12 == 0; bad += !in; } } }
        ok(!memcmp(log[0], log[1], 40), "EVOLVE: the same from PLAY each time"); }
      printf("  EVOLVE: %d of %d bars moved, moves seen %x\n", moved, all, seen); ok(!bad, "EVOLVE: home first, in the key, never twice running"); ok(!far, "  its last bar near home"); ok(seen == (1 << EVM_N) - 1, "  every move used");
      fresh(0, 170); R.pad_level = 12; R.chord = 1; R.pevol = 0; R.play = R.restart = 1; run(bars(170, 6)); ok(!R.ev, "  0: never");
      for (int g = 0; g <= 20; g += 10) { fresh(0, 170); R.pad_level = 12; R.play = R.restart = 1; R.pglid = g; run(bars(170, 1)); R.psemi = -1; int t = 0; while (fabsf(R.pad.sh + 25 - 24 - 0) > 1e-3f && t < 60000) { run(1); t++; } printf("  SEMI, GLID %d: %.2f s\n", g, t * 32 / 44100.0f); ok(R.pad.sh == R.pad.shift, "SEMI: there"); if (g) ok(t * 32 / 44100.0f > .7f * rinse_glide_s(g) && t * 32 / 44100.0f < 1.4f * rinse_glide_s(g), "  in GLIDE's time"); }
      fresh(0, 170); R.pad_level = 12; R.play = R.restart = 1; R.pglid = 20; run(bars(170, 1)); R.poct++; run(700); ok(fabsf(R.pad.sh - R.pad.shift) < .02f, "OCT at once, whatever GLIDE"); }
    /* PROG: each of the ready-made in order, CBAR bars a chord, round again; MOVE rests; the bass with it or on the root; a PAD key holds till the next; off: home */
    { static const char *const S[PG_READY] = {"16", "17", "14", "1637", "1674", "1467", "1763", "1645", "1375", "6717", "1147", "6451"}; int bad = 0, low = 0, bass = 0, moved = 0;
      for (int p = 0; p <= PG_READY; p++) for (int cb = 0; cb < 4; cb++) for (int rt = 0; rt < 2; rt++) {
        static const int OWN_[5] = {3, 7, 1, 5, 2}; const int n = p < PG_READY ? (int)strlen(S[p]) : 5;
        fresh(0, 200); R.brk_level = R.echo = 0; R.bass_level = 10; R.pad_level = 12; R.move = 1; R.line = LINE_LONG; R.wander = 0; R.key = 3; R.prog = p + 1; R.pgbar = cb; R.pgbas = rt; for (int i = 0; i < 5; i++) R.pg_own[i] = OWN_[i]; rinse_plan(&R); R.play = R.restart = 1; uint32_t was = 0; run(1);
        while (was < (uint32_t)(2 * n + 1) << cb && was < 40) { if (R.bars != was) { was = R.bars; const int c = p < PG_READY ? S[p][((was - 1) >> cb) % n] - '0' : OWN_[((was - 1) >> cb) % n], d = c > 5 ? c - 8 : c - 1; bad += R.root != d; low += c > 5 && R.root >= 0; moved++;
              if (R.step == 0) { const int want = rinse_note(&R, rt ? 0 : d, 1); bass += R.bass_note != want; } } run(1); } }
      printf("  PROG: %d bars, %d wrong, %d bass notes wrong\n", moved, bad + low, bass); ok(!bad && !low, "PROG: its chords in order, each for its bars"); ok(!bass, "  the bass with them, or on the root");
      fresh(0, 200); R.pad_level = 12; R.prog = 4; R.pgbar = 1; R.play = R.restart = 1; run(bars(200, .5f)); R.pkeys = 8; run(40); R.pkeys = 0; ok(R.root == 3, "a PAD key over it"); run(bars(200, 1)); ok(R.root == 3, "  until"); run(bars(200, 1)); ok(R.root == -2, "  its next chord"); R.prog = 0; run(bars(200, 1.2f)); ok(!R.root, "PROG off: home"); R.prog = PG_OWN; R.move = 0; run(bars(200, 2)); ok(!R.root && !rinse_prog_len(&R), "OWN with none: as off"); }
    /* the parallel chords: one shape on every root; M11 in the key; EVOLVE leaves their colours alone, and all of it stays two notes or more */
    { int bad = 0; for (int k = 0; k < 12; k++) for (int d = -2; d < 5; d++) { static const int W[2][4] = {{0, 3, 10, 14}, {0, 4, 7, 11}}; float f[4]; fresh(0, 170); R.key = k; R.root = d;
        for (int s = 0; s < 2; s++) { R.chord = 6 + s; bad += rinse_pad_notes(&R, 0, f, 0) != 4; for (int i = 0; i < 4; i++) bad += (int)f[i] != rinse_note(&R, d, 0) + W[s][i]; for (int m = 1; m < EVM_N; m++) { int top, n = rinse_pad_notes(&R, m, f, &top); bad += n == 1 || (n && m >= EVM_SUS4 && m <= EVM_NINE); } }
        R.chord = 5; bad += rinse_pad_notes(&R, 0, f, 0) != 4; for (int i = 0; i < 4; i++) { int in = 0; for (int e = 0; e < 7; e++) in |= ((int)f[i] - k - RN_MINOR[e] + 120) % 12 == 0; bad += !in; } }
      ok(!bad, "M11, MIN9, MAJ7"); }
    /* the REVERB: TAIL's time; at 0 it costs nothing and changes nothing; turned to 0 it rings on; rung out it stops; GAP's silence is one; no low end in it */
    for (int tl = 0; tl <= 20; tl += 10) { fresh(0, 165); R.echo = 0; R.rverb = R.rbrk = 20; R.tail = tl; R.keys = 2; run(400); R.keys = 0; run(100); sum = 0; wn = 0; run(200); const double a = sum; double b = a; int n = 0; while (b > a * .001 && n < 90000) { sum = 0; run(200); n += 200; b = sum; }
        const float got = 2 * n * 32 / 44100.f, want = rinse_tail_s(tl); int m = 0; while (R.verb.on && m < 90000) { run(1); m++; } printf("  REVERB, TAIL %d: %.1f s (%.1f), idle %.1f s after\n", tl, got, want, m * 32 / 44100.f); ok(got > .75f * want - .15f && got < 1.25f * want + .15f, "TAIL's time"); ok(!R.verb.on, "  rung out: idle"); }
    { static float a[2][RN_BLOCK * 3000]; for (int k = 0; k < 2; k++) { fresh(0, 165); R.pad_level = 12; R.tail = k ? 20 : 12; R.rbrk = k ? 20 : 0; R.play = R.restart = 1; for (int b = 0; b < 3000; b++) { run(1); memcpy(a[k] + b * RN_BLOCK, l, sizeof l); } ok(!R.verb.on, "RVRB 0: never on"); } ok(!memcmp(a[0], a[1], sizeof a[0]), "  and nothing changed"); }
    { double lv[3]; for (int k = 0; k < 3; k++) { fresh(0, 165); R.brk_level = R.echo = 0; R.pad_level = 14; R.ptone = 10; R.tail = 14; R.rverb = k * 10; R.play = R.restart = 1; run(16000); sum = 0; wn = 0; run(8000); lv[k] = 10 * log10(sum / wn); } printf("  the pad, RVRB 0 10 20: %.1f %.1f %.1f dB\n", lv[0], lv[1], lv[2]); ok(lv[1] > lv[0] + .5f && lv[2] > lv[0] + 4 && lv[2] < lv[0] + 10, "RVRB: some, then a wash"); }
    { fresh(0, 165); R.echo = 0; R.pad_level = 14; R.rverb = 16; R.tail = 16; R.play = R.restart = 1; run(16000); R.rverb = 0; R.pad_level = 0; R.brk_level = 0; run(1400); sum = 0; wn = 0; run(1400); const double on = 10 * log10(sum / wn); R.hush = 1; for (int b = 0; b < 100; b++) { R.play = 0; run(1); } R.verb.gate = 1; printf("  RVRB to 0: a second on, %.1f dB\n", on); ok(on > -45, "a scene without it: what rings rings on"); }
    { float wl_[RN_BLOCK], wr_[RN_BLOCK]; double lo = 0, mid = 0; for (int k = 0; k < 2; k++) { fresh(0, 165); R.tail = 12; float ph = 0; for (int b = 0; b < 6000; b++) { for (int i = 0; i < RN_BLOCK / 2; i++) { ph += (k ? 500 : 45) / 22050.f; if (ph >= 1) ph -= 1; R.verb.in[i] = .2f * sinf(6.2831853f * ph); } rn_verb(&R, wl_, wr_); if (b > 4000) for (int i = 0; i < RN_BLOCK; i++) *(k ? &mid : &lo) += wl_[i] * wl_[i] + wr_[i] * wr_[i]; } } printf("  into the reverb, 45 Hz against 500: %.1f dB\n", 10 * log10(lo / mid)); ok(lo < mid * .1, "no low end in it"); }
    /* the three BREAKS: A alone is as ever; the shares come out as turned; HOLD keeps to one; BY DRUM; and it runs on through a break's own steps */
    { int n[3] = {0}, split = 0, wrong = 0, places = 0; fresh(0, 170); R.mix[1] = 20; R.mix[2] = 10; R.hold = 2;
      for (uint32_t sd = 1; sd < 2000; sd++) { R.seed = sd * 7919u; rinse_plan(&R); for (int i = 0; i < 16; i++) { n[R.plan[i].slice / 16]++; places += R.plan[i].slice % 16 != i; if (i & 3) split += R.plan[i].slice / 16 != R.plan[i - 1].slice / 16; } }
      float t = (n[0] + n[1] + n[2]) / 100.f; printf("  BREAKS 20 20 10: %.0f %.0f %.0f %%\n", n[0] / t, n[1] / t, n[2] / t);
      ok(fabsf(n[0] / t - 40) < 4 && fabsf(n[1] / t - 40) < 4 && fabsf(n[2] / t - 20) < 4, "the breaks' shares"); ok(!split, "HOLD 1/2: four steps from one"); ok(!places, "each step from its own place in its break");
      R.from[0] = 2; R.from[1] = 3; R.from[2] = 1; R.chop = 14; for (uint32_t sd = 1; sd < 500; sd++) { R.seed = sd * 7919u; rinse_plan(&R); for (int i = 0; i < 16; i++) { int c = R.cls[R.plan[i].slice]; wrong += R.plan[i].slice / 16 != (c == 0 ? 1 : c == 1 ? 2 : 0); } } ok(!wrong, "BY DRUM: kicks B, snares C, hats A"); }
    fresh(0, 170); R.mix[0] = 0; R.mix[1] = 20; rinse_plan(&R); R.play = 1; R.restart = 1; run(8); { int st = 0, in = 1; for (uint32_t b = 0; b < bars(170, 4); b++) { run(1); for (int i = 0; i < RN_VOICES; i++) if (R.v[i].on) { st += R.v[i].denv > 0; in &= R.v[i].slice >= 16 && R.v[i].slice < 32; } } ok(!st && in, "B alone: seamless, and only B"); }
    /* what is heard is the break asked for (Theo 2026-12-29: B played A, and C played B): each slice, forwards and backwards, against its own samples */
    { int bad = 0; for (int s = 0; s < (int)BRK_ALL; s++) for (int rev = 0; rev < 2; rev++) { float m[RN_BLOCK], sd[RN_BLOCK]; double e = 0, p = 0; fresh(0, 136); rn_start(&R, s, 65536u, rev, 0, 0, 1.0f);
        for (int b = 0; b < 100; b++) { memset(m, 0, sizeof m); memset(sd, 0, sizeof sd); rn_voice(&R, &R.v[0], m, sd, 1.0f, 1.0f); if (b) for (int i = 0; i < RN_BLOCK; i++) { const int at = b * RN_BLOCK + i; const float x = rn_mu[ram[0][s * BRK_SLICE + (rev ? BRK_SLICE - 1 - at : at)]]; e += (m[i] - x) * (m[i] - x); p += x * x; } }
        bad += e > p * 1e-6; } printf("  the breaks as heard: %d of %d slices wrong\n", bad, 2 * (int)BRK_ALL); ok(!bad, "each break's slices sound as its own"); }
    /* HALFTIME: each slice rings on to the next, dying away, with no hole (Theo 2026-12-29); at TUNE -12 it fills the step by itself */
    for (int t = 0; t < 2; t++) { int holes = 0, tails = 0; fresh(0, 170); R.half = 1; R.tune = t ? -12 : 0; R.play = R.restart = 1; run(8);
        for (uint32_t b = 0; b < bars(170, 8); b++) { run(1); int n = 0; for (int i = 0; i < RN_VOICES; i++) { n += R.v[i].on != 0; tails += R.v[i].on == 2; } holes += !n; }
        printf("  HALFTIME, TUNE %d: %d blocks silent, %d ringing on\n", R.tune, holes, tails); ok(!holes && !tails == t, "halftime has no holes"); }
    fresh(0, 170); R.mix[0] = 0; rinse_plan(&R); ok(R.plan[5].slice == 5, "all three at 0: A");
    /* ROLL: every roll climbs to BEND by its last hit; FLIP turns them over; MANY 0 none; STUTTER climbs a beat at a time */
    for (int k = 0; k < 4; k++) {
        const int want = k == 0 ? 12 : k == 1 ? -12 : k == 2 ? 0 : -5; int seen = 0, bad = 0; fresh(0, 170); R.rolls = 20; R.bend = k == 1 ? -12 : k == 3 ? 5 : 12; R.bend_many = k == 2 ? 0 : 20; R.bend_flip = k == 3 ? 20 : 0; R.play = 1; R.restart = 1; rinse_plan(&R);
        for (uint32_t b = 0; b < bars(170, 8); b++) { run(1); const RnStep *s = &R.plan[R.step]; if (s->gap || s->rolls < 2 || R.hit != s->rolls - 1u) continue;
            uint32_t rt = 0; for (int i = 0; i < RN_VOICES; i++) if (R.v[i].on && !R.v[i].key && R.v[i].denv >= 0) rt = R.v[i].rate; if (!rt) continue; seen++; bad += fabsf(12 * log2f(rt / (float)rn_rate(&R)) - want) > .1f; }
        printf("  ROLL, BEND to %d: %d blocks, %d wrong\n", want, seen, bad); ok(seen > 50 && !bad, "a roll's last hit at BEND"); }
    fresh(0, 170); R.play = 1; R.restart = 1; run(200); R.st_bend = 12; R.stutter_div = 1; R.h_stutter = 1; run(bars(170, .27f)); { uint32_t rt = 0; for (int i = 0; i < RN_VOICES; i++) if (R.v[i].on && R.v[i].key == 60 && R.v[i].rate > rt) rt = R.v[i].rate; float o = log2f(rt / (float)rn_rate(&R)); printf("  STUTTER held a beat at +12: %.2f octaves\n", o); ok(o > .7f && o < 1.2f, "STUTTER climbs"); }
    /* the DRUMS: the map (a two-step's kicks and snares; FILL only ever adds; every feel has a downbeat and a snare), FOLLOW, DROP, and the kick's weight */
    { int same = 1, adds = 1, whole = 1; fresh(0, 174); R.kit_y = 4; R.kit_x = 0;
      for (uint32_t s = 0; s < 32; s++) same &= !!kit_step(&R, 0, s) == (s % 16 == 0 || s % 16 == 10) && !!kit_step(&R, 1, s) == (s % 8 == 4);
      for (R.kit_y = 0; R.kit_y <= 20; R.kit_y++) for (uint32_t ln = 0; ln < 3; ln++) for (uint32_t s = 0; s < 32; s++) { int had = 0; for (R.kit_x = 0; R.kit_x <= 20; R.kit_x++) { int n = kit_step(&R, ln, s) != 0; adds &= n >= had; had = n; } }
      R.kit_x = 0; for (uint32_t y = 0; y < 6; y++) { int sn = 0; R.kit_y = y * 4; for (uint32_t s = 0; s < 16; s++) sn += !!kit_step(&R, 1, s); whole &= kit_step(&R, 0, 0) == 100 && sn; }
      ok(same, "DRUMS: a bare two-step"); ok(adds, "FILL up never takes a hit out"); ok(whole, "every feel: a downbeat and a snare"); }
    for (int fol = 0; fol < 3; fol++) {
        int kicks = 0, snares = 0, bk = 0, bs = 0; fresh(0, 174); R.kit_level = 12; R.kit_fol = fol; R.k_snare = 10; R.k_hats = 6; R.play = 1; R.restart = 1;
        for (int i = 0; i < 16; i++) { bk += R.cls[i] == 0; bs += R.cls[i] == 1; }
        float ko = 0, so = 0; for (uint32_t b = 0; b < bars(174, 4); b++) { run(1); kicks += R.kit.k_on && R.kit.k_n > ko; ko = R.kit.k_on ? R.kit.k_n : 0; snares += R.kit.s_on && R.kit.s_n > so; so = R.kit.s_on ? R.kit.s_n : 0; }
        printf("  DRUMS, FOLO %d, 4 bars: %d kicks, %d snares (the break has %d and %d in two)\n", fol, kicks, snares, bk, bs);
        ok(kicks == (fol ? bk * 2 : 8) && snares == (fol == 2 ? bs * 2 : 8), "FOLLOW: whose kicks and snares");
        R.h_drop = 1; run(2); ok(R.dropped, "drop"); float n = R.kit.k_n; int hit = 0; for (int i = 0; i < 150; i++) { run(1); hit |= R.kit.k_n > n && R.kit.k_on; n = R.kit.k_n; } ok(!hit, "DROP: no drums"); }
    { double low[2] = {0}; for (int on = 0; on < 2; on++) { fresh(0, 174); R.kit_level = on ? 12 : 0; R.play = 1; R.restart = 1; float y1 = 0, y2 = 0; pk = 0; for (uint32_t b = 0; b < bars(174, 8); b++) { run(1); for (int i = 0; i < RN_BLOCK; i++) { y1 += (l[i] - y1) * .0128f; y2 += (y1 - y2) * .0128f; low[on] += y2 * y2; } } printf("  break %s: peak %.2f\n", on ? "and kick" : "alone", pk); }
      printf("  under 90 Hz, the kick adds %.1f dB\n", 10 * log10(low[1] / low[0])); ok(low[1] > low[0] * 2, "the kick has weight"); }
    fresh(0, 174); R.kit_level = 20; R.kit_x = 20; R.k_kick = R.k_snare = R.k_hats = 20; R.play = 1; R.restart = 1; run(4000); R.play = 0; run(6000); pk = 0; run(200); ok(pk < 0.0001f && !R.kit.k_on && !R.kit.s_on && !R.kit.h_on, "DRUMS: quiet after STOP");
    if (c > 1) {
        static const char *F[6] = {"half", "2step", "ghost", "roll", "jungle", "step"}; char nm[40];
        for (int i = 0; i < 8; i++) { fresh(0, 174); R.bass_level = 11; R.chop = 5; rinse_plan(&R); if (i) { R.kit_level = 12; R.k_snare = 8; R.k_hats = 7; R.kit_y = (i - 1) * 4; R.kit_x = 8; if (i == 7) { R.kit_y = 4; R.kit_fol = KIT_KICK; } } R.play = 1; R.restart = 1; pk = 0; sum = 0;
            sprintf(nm, "drums_%s", !i ? "off" : i == 7 ? "follow" : F[i - 1]); w_open(v[1], nm); run(bars(174, 4)); printf("  %s: peak %.2f, rms %.3f\n", nm, pk, sqrt(sum / wn)); w_close(); }
        static const char *const BN[6] = {"brk_a", "brk_b", "brk_c", "brk_abc", "brk_bydrum", "brk_abc_drums"};
        for (int i = 0; i < 6; i++) { fresh(0, 170); if (i < 3) { R.mix[0] = 0; R.mix[i] = 20; } else { R.mix[1] = R.mix[2] = 20; R.bass_level = 11; R.chop = 3; } if (i == 4) { R.mix[1] = R.mix[2] = 0; R.from[0] = 3; R.from[1] = 2; R.from[2] = 1; } if (i == 5) { R.kit_level = 12; R.k_snare = 8; R.k_hats = 7; } rinse_plan(&R); R.play = R.restart = 1; pk = 0; sum = 0; w_open(v[1], BN[i]); run(bars(170, 4)); printf("  %s: peak %.2f, rms %.3f\n", BN[i], pk, sqrt(sum / wn)); w_close(); }
        for (int h = 0; h < 3; h++) { fresh(0, 174); R.brk_level = 0; R.kit_level = 16; R.k_hard = h * 10; R.k_hats = 0; R.play = 1; R.restart = 1; sprintf(nm, "kick_hard%d", h * 10); w_open(v[1], nm); run(bars(174, 1)); w_close(); }
        for (int ln = 0; ln < 3; ln++) { static const char *N[3] = {"bass_kick", "bass_long", "bass_riff"}; fresh(0, 168); R.bass_level = 13; R.line = ln; R.chop = 9; R.rolls = 4; R.move = 2; R.pad_level = ln == 1 ? 9 : 0; R.seed = 5 + ln; rinse_plan(&R); R.play = 1; R.restart = 1; w_open(v[1], N[ln]); run(bars(168, 8)); printf("%s: peak %.2f, rms %.3f\n", N[ln], pk, sqrt(sum / wn)); w_close(); }
        for (int i = 0; i < 4; i++) { static const char *N[4] = {"reese_long", "reese_riff", "reese_bare", "reese_sour"}; fresh(0, 172); R.key = 5; R.bass_level = 13; R.bsnd = BS_REESE; R.line = i == 1 ? LINE_RIFF : LINE_LONG; R.chop = 7; R.rolls = 4; R.seed = 6; if (i == 2) R.brk_level = R.echo = 0; else { R.kit_level = 12; R.k_snare = 8; R.k_hats = 7; } if (i == 3) { R.rdet = 16; R.rswim = 14; R.drive = 14; R.btone = 11; } rinse_plan(&R); R.play = R.restart = 1; pk = 0; sum = 0; w_open(v[1], N[i]); run(bars(172, 8)); printf("  %s: peak %.2f, rms %.3f\n", N[i], pk, sqrt(sum / wn)); w_close(); }
        fresh(0, 170); R.bass_level = 13; R.pad_level = 7; R.move = 2; R.play = 1; R.restart = 1; w_open(v[1], "rinse_demo"); uint32_t B = bars(170, 1);
        run(2 * B); R.chop = 9; R.rolls = 6; rinse_plan(&R); run(4 * B); R.throw_next = 1; run(2 * B); R.h_stutter = 1; R.stutter_div = 3; run(B / 4); R.h_stutter = 0; run(B * 3 / 4);
        R.h_filter = 1; run(B); R.h_drop = 1; R.h_filter = 0; run(B); R.h_drop = 0; R.gaps = 5; rinse_plan(&R); run(3 * B); R.half = 1; R.gaps = 0; R.rolls = 9; rinse_plan(&R); run(8 * B); R.half = 0; R.chop = 16; rinse_plan(&R); run(4 * B); R.throw_next = 1; run(B); R.play = 0; run(B * 2);
        printf("demo: %.1f s, peak %.2f, rms %.3f\n", wn / 44100.0, pk, sqrt(sum / wn)); w_close();
        for (int q = 0; q < 2; q++) { fresh(q, 170); R.play = 1; R.restart = 1; w_open(v[1], q ? "straight_4bit" : "straight_8bit"); run(4 * B); w_close(); }
    }
    {   /* SWING: every other 16th of the drums, the bass steps, the pad and a two-hit roll late by the same; the eighths where they were; the break's own only if asked */
        for (int sy = 0; sy < 2; sy++) for (int sw = 0; sw <= 25; sw += 5) for (int half = 0; half < 2; half++) {
            const float len = (half ? 4.0f : 2.0f) * (float)f16(170) / 256.0f; int on = 0, off = 0, bad = 0, was = -1, bt = -1, pd = -1; long at0 = 0, t = 0; uint32_t st = 99, pls = 0;
            fresh(0, 170); R.kit_level = 12; R.line = LINE_STEPS; R.phrase = 1; for (int i = 0; i < 32; i++) { R.bt_note[i] = 13; R.bt_len[i] = 1; } R.pad_level = 8; R.pplay = 1; R.prate = 0; R.swing = sw; R.half = half; R.sync = sy; R.play = R.restart = 1;
            const float pulse = len / (half ? 24.0f : 12.0f); double next = 0;
            for (int b = 0; b < (int)bars(170, half ? 8 : 4); b++, t += RN_BLOCK) {
                if (sy) while (next <= t) { rinse_pulse(&R); next += pulse; }
                run(1); if (!R.bars) continue; if (R.step != st) { st = R.step; at0 = t; }
                const float want = len * (50 + sw) / 100.0f, now = (float)(t - at0);
                if (R.kit.at != was) { was = R.kit.at; if (was & 1) { off++; bad += fabsf(now - want) > 2.5f * RN_BLOCK; } else { on++; bad += now > RN_BLOCK; } }
                if (R.pp_at != pd) { pd = R.pp_at; bad += fabsf(now - (pd & 1 ? want : 0)) > 2.5f * RN_BLOCK; }
                if (R.bt_at != bt) { bt = R.bt_at; const int k = bt & 3; bad += fabsf(now - (k == 0 ? 0 : k == 1 ? want * .5f : k == 2 ? want : (want + len) * .5f)) > 2.5f * RN_BLOCK; }
            }
            if (bad || off < 28 || on < 28) printf("  %s %d%%%s: %d wrong of %d and %d\n", sy ? "a clock," : "alone,", 50 + sw, half ? " half" : "", bad, on, off); ok(!bad && off >= 28 && on >= 28, "SWING: drums, bass steps and pad together");
        }
        for (int own = 0; own < 2; own++) for (int tune = -12; tune <= 12; tune += 6) { int late = 0, steps = 0, early = 0, most = 0; long at0 = 0, t = 0; uint32_t st = 99; int mid = 0;
            fresh(0, 170); R.swing = 16; R.sw_brk = own; R.tune = tune; R.play = R.restart = 1; const float len = 2.0f * (float)f16(170) / 256.0f; pk = 0;
            for (int b = 0; b < (int)bars(170, 8); b++, t += RN_BLOCK) { run(1); if (R.step != st) { st = R.step; at0 = t; steps++; mid = 0; }
                int n = 0; for (int i = 0; i < RN_VOICES; i++) { const RnVoice *x = &R.v[i]; n += x->on; if (x->on == 1 && !x->key && x->denv >= 0 && x->at >= BRK_SLICE / 2 + 8 && !mid) { mid = 1; const float now = (float)(t - at0) / len; late += now > .655f && now < .69f; early += now < .64f; } } if (n > most) most = n; }
            printf("  the break %s, TUNE %d: %d steps, the second half late in %d, early in %d; %d voices, peak %.2f\n", own ? "swings" : "keeps its feel", tune, steps, late, early, most, pk);
            ok(own ? tune < 0 || (late >= steps - 2 && !early) : !late || tune, "  the break's own 16ths"); ok(pk < 1.0f && pk > 0.05f && most <= 4, "  and clean"); }
        for (int q = 0; q < 3; q++) { fresh(0, 170); R.kit_level = 10; R.kit_x = 14; R.k_hats = 14; R.swing = q ? 14 : 0; R.sw_brk = q == 2; R.play = R.restart = 1; w_open(v[1], q == 0 ? "swing_none" : q == 1 ? "swing_drums" : "swing_all"); run(bars(170, 4)); w_close(); }
    }
    printf("%d checks, %d failed\n", checks, fails); return fails != 0;
}
