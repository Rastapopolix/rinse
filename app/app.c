/* SPDX-License-Identifier: GPL-3.0-only
 * Rinse: the FM-1 firmware's unity build, on Tessera's platform (the tessera/ submodule), as Soft Wax and Reel.
 *   python3 tessera/tools/build.py --app .        (app.json: package rinse)
 * The first test build: one built-in break, 8-bit or 4-bit, played from the white keys and by the chopper; the load
 * on the screen. No presets yet: it writes nothing of its own to the flash. */
#include "build_options.h"
/* the platform's switches (Tessera sets its own in melodee.c). The update entry stays on in every build: an FM-1
 * running Rinse must always take an update over USB */
#ifndef MELODEE_CACHE_RAM
#define MELODEE_CACHE_RAM 0
#endif
#ifndef MELODEE_CORE1_TEST
#define MELODEE_CORE1_TEST 0                /* (fault injection: never released) */
#endif
#define MELODEE_FLASH 1                     /* the flash driver: the update entry needs it */
#define MELODEE_OTA 1                       /* the M-UPGRADE update entry */
#define MELODEE_OTA_DRYRUN 0
#define MELODEE_USB_AUDIO 1                 /* the computer into the echoes (USB IN page), and Rinse out to it */
#define MELODEE_USB_HOST 0
#define MELODEE_CDC 0
#define MELODEE_UART 1                      /* TRS MIDI IN */
#ifndef MELODEE_ID
#define MELODEE_ID "FM-1_746"               /* "RIN" on a phone's keys */
#endif
#ifndef MELODEE_VERSION
#define MELODEE_VERSION "v0.1-dev"
#endif
#if defined(__has_include) && __has_include("build_number.h")
#include "build_number.h"                   /* tools/build_number.sh: "BUILD 51", on a branch "50+938B3C8" */
#endif
#ifndef SW_BUILD
#define SW_BUILD "DEV BUILD"
#endif
/* USB: its own names (usb.c), "FM-1" kept so that every FM-1 installer finds it; its own bcdDevice so that computers
 * that knew Tessera on this FM-1 read them again */
#define APP_USB_BCD 0x0601                       /* (Rinse's own: Soft Wax is 0x0409, Reel 0x0501) */
#define APP_USB_STR2 {22, 3, 'R', 0, 'i', 0, 'n', 0, 's', 0, 'e', 0, ' ', 0, 'F', 0, 'M', 0, '-', 0, '1', 0}
#define APP_USB_STR3 {18, 3, 'R', 0, 'i', 0, 'n', 0, 's', 0, 'e', 0, ' ', 0, 'I', 0, 'n', 0}
#define APP_USB_STR4 {20, 3, 'R', 0, 'i', 0, 'n', 0, 's', 0, 'e', 0, ' ', 0, 'O', 0, 'u', 0, 't', 0}
#define TESS_BIG_SCREEN 0
#include <stdint.h>
#include "fm1_time.h"
#include "fm1_sys.h"
#include "fm1_power.h"
#include "fm1_clock.h"
#include "fm1_irq.h"
#include "fm1_guard.h"
#include "fm1_cache.h"
#include "fm1_multicore.h"
#include "fm1_input.h"
#include "fm1_timer.h"
#include "fm1_audio.h"
#include "fm1_adc.h"
#include "fm1_lcd_hw.h"
#include "melodee_tables.h"

#include "libc.c"
/* the screen's SPI: lcd.c's lsb / (LCD_BAUD + 1), the platform's 4 = 12 MHz. Soft Wax sends at 30 MHz (1): tried on
 * Theo's FM-1 2026-12-18, clean, and the frames go out in well under half the time */
#ifndef LCD_BAUD
#define LCD_BAUD 1u
#endif
#include "lcd.c"
#include "gfx.c"
#include "core.h"            /* (Tessera's header: HALF_FRAMES, the audio profiler; types only, for now) */
#define MIDI_TIME_NOW() fm1_ticks()                    /* MIDI in timed in TIMER4 ticks (as Tessera): the audio */
#define MIDI_TICKS_PER_MS (1000u * FM1_TICKS_PER_US)    /* plays each event at its block, the clock's pulses measured */
#include "usb.c"
#include "midi_uart.c"

static void app_sysex_byte(uint8_t b) { (void)b; }     /* (no SysEx of its own yet: the update and UBOOT are the platform's) */
static int app_sysex_short(const uint8_t *m, uint32_t n) { (void)m; (void)n; return 0; }

static void hexs(char *b, uint32_t v)                  /* v as 8 hex digits (the platform's crash screen) */
{
    uint32_t i;
    for (i = 0; i < 8u; i++)
        b[i] = "0123456789ABCDEF"[(v >> (28u - 4u * i)) & 15u];
    b[8] = 0;
}

static void scr_wake_now(void) {}                       /* the crash screen wakes a dimmed screen: no dimming yet */

/* the crash screen's line: where it happened (Tessera names its page) */
static void crash_where(char *b, uint32_t audio, uint32_t stage, uint32_t page, uint32_t ms)
{
    (void)stage; (void)page; (void)ms;
    str_cpy(b, audio ? "IN AUDIO" : "MAIN LOOP", 10);
}

/* ---- the engine: dsp/ as on the PC ---- */

/* ---- the engine: dsp/ as on the PC ---- */

#define RN_HOT __attribute__((noinline, section(".audio_text"), aligned(16)))
#include "../dsp/rinse.c"

extern uint8_t _resource_start[], _resource_end[];     /* the audio working arena (app.ld): the breaks and the echo */
static Rinse RN;
static uint8_t *rn_ram[2];                              /* the break as 8-bit, and as 4-bit unpacked */
static uint32_t rn_dec, rn_room;                        /* 4-bit blocks unpacked so far; the arena, bytes */
enum { RN_BLKS = (BRK_N + 503u) / 504u };
static volatile uint32_t rn_cpu_q8, rn_cpu_top;         /* the audio's load: 256 = all of a block's time; the most since PLAY */

/* ---- the knobs: four a page; SELECT turns the pages, HOME, FX and GLO go to one ---- */
enum { K_CHOP, K_ROLLS, K_GAPS, K_EDIT, K_TUNE, K_BITS, K_CRUNCH, K_ECHO, K_BREAK, K_SUB, K_BPM, K_HALF, K_COUNT };
#define PAGES (K_COUNT / 4u)
static const struct { const char *name; uint8_t max, def; } KN[K_COUNT] = {
    {"CHOP", 20, 0}, {"ROLL", 20, 0}, {"GAPS", 20, 0}, {"EDIT", 4, 1},
    {"TUNE", 24, 12}, {"BITS", 1, 0}, {"CRSH", 20, 0}, {"ECHO", 20, 12},
    {"BRK", 20, 16}, {"SUB", 20, 0}, {"BPM", 160, 130}, {"HALF", 1, 0}};
static const char *const PAGE_NAME[PAGES] = {"CHOP", "SOUND", "MIX"};
static const char *const EDIT_NAME[5] = {"1BAR", "2BAR", "4BAR", "8BAR", "LOCK"};
static const char *const ST_NAME[5] = {"1/8", "1/16", "16T", "1/32", "1/64"};
static uint8_t kn[K_COUNT], rn_page;                    /* (BPM: 40 + kn) */
static uint32_t rn_master = 1024u;

static void num(char *b, int32_t v) { char t[8]; uint32_t n = 0, m = (uint32_t)(v < 0 ? -v : v); if (v < 0) *b++ = '-'; do { t[n++] = (char)('0' + m % 10u); m /= 10u; } while (m); while (n) *b++ = t[--n]; *b = 0; }
static void kn_text(uint32_t k, char *b)
{
    int32_t v = kn[k];
    if (k == K_EDIT) str_cpy(b, EDIT_NAME[v], 8);
    else if (k == K_TUNE) { if (v > 12) *b++ = '+'; num(b, v - 12); }
    else if (k == K_BITS) str_cpy(b, v ? "4" : "8", 8);
    else if (k == K_BPM) num(b, RN.sync ? (int32_t)(44100u * 60u * 64u / RN.f16) : v + 40);
    else if (k == K_HALF) str_cpy(b, v ? "ON" : "OFF", 8);
    else num(b, v);
}
static void kn_apply(void)
{
    static uint32_t was;
    uint32_t plan = kn[K_CHOP] | (uint32_t)kn[K_ROLLS] << 8 | (uint32_t)kn[K_GAPS] << 16 | (RN.seed & 255u) << 24;
    RN.chop = kn[K_CHOP]; RN.rolls = kn[K_ROLLS]; RN.gaps = kn[K_GAPS]; RN.every = kn[K_EDIT];
    RN.tune = (int8_t)((int32_t)kn[K_TUNE] - 12); RN.crunch = kn[K_CRUNCH]; RN.echo = kn[K_ECHO];
    RN.brk_level = kn[K_BREAK]; RN.sub_level = kn[K_SUB]; RN.half = kn[K_HALF];
    if (!RN.sync) RN.f16 = 44100u * 60u * 64u / (kn[K_BPM] + 40u);
    if (plan != was) { uint32_t f = irq_save(); was = plan; rinse_plan(&RN); irq_restore(f); }
    RN.data = rn_ram[kn[K_BITS] && rn_dec == RN_BLKS && rn_ram[1] ? 1 : 0];
}

/* ---- the platform's hooks: boot ---- */

#define RN_BG RGB(0, 0, 0)
#define RN_INK RGB(0xDC, 0xFF, 0x46)                    /* (a working look: hi-vis on black) */
#define RN_MID RGB(0x6E, 0x80, 0x24)
#define RN_LOW RGB(0x30, 0x38, 0x14)
static void app_boot_settings(void) { ux.bg = RN_BG; ux.theme = ux.text = ux.ink = RN_INK; }
static void app_boot_clock(uint32_t mhz) { (void)mhz; }
static void app_boot_splash(void) { lcd_fill(0, 0, 240, 240, RN_BG); }
static void app_boot_state(void)
{
    uint32_t i;
    rn_room = (uint32_t)((uintptr_t)_resource_end - (uintptr_t)_resource_start);
    int16_t *echo = (int16_t *)_resource_start;
    rn_ram[0] = _resource_start + RN_ECHO * 2u;
    rn_ram[1] = rn_room >= RN_ECHO * 2u + 2u * BRK_N ? rn_ram[0] + BRK_N : 0;
    memcpy(rn_ram[0], BRK_MU, BRK_N);
    rinse_init(&RN, rn_ram[0], echo);
    for (i = 0; i < K_COUNT; i++) kn[i] = KN[i].def;
    kn_apply();
}
static void app_boot_cores(void) {}
static void app_boot_start(void) {}
static void app_boot_shown(void) {}
static void app_loop_start(uint32_t ms) { (void)ms; }
static void app_usb_retried(uint32_t ms) { (void)ms; }
#if MELODEE_USB_AUDIO
static void app_usb_audio_switched(void) {}
#endif
static void app_battery(int32_t b) { (void)b; }
static void app_power(uint8_t a, uint8_t c, uint8_t e) { (void)a; (void)c; (void)e; }
static void app_master(uint32_t k10) { rn_master = k10; pn.master = (uint16_t)k10; }
static uint32_t app_uboot_buttons(void) { return 3u; }          /* OCT- and OCT+ (their raw bits) */
static void app_uboot_countdown(uint32_t left) { (void)left; }
static void app_uboot_screen(const char *what, uint32_t wake)
{
    (void)wake;
    lcd_fill(0, 0, 240, 240, RN_BG);
    draw_text_box(0, 110, 240, &AF_M, what, RN_INK, 1);
}
static void app_service(uint32_t ms) { (void)ms; }
static void app_service_after(uint32_t ms) { (void)ms; }
static void app_quiet(void) { RN.play = 0; RN.keys = 0; }
static void app_redraw(void) { gfx_forget(); }

/* ---- the screen: the break as a ring of 16 slices, each its loudness; the head jumps as the chop reorders them.
 * Inside it, the chop: a mark a step, where its slice was taken from. Below, the page's four knobs ---- */

#define RING_X 120
#define RING_Y 100
#define RING_IN 46
#define RING_OUT 92
#define RING_BARS (BRK_SLICES * BRK_BARS_A_SLICE)
static const char *rn_said; static uint32_t rn_said_ms;
static void say(const char *s) { rn_said = s; rn_said_ms = fm1_ms ? fm1_ms : 1u; }
static float ring_sin(uint32_t a1024) { a1024 &= 1023u; float s = rn_sin[a1024 / 4u]; return s + (rn_sin[a1024 / 4u + 1u] - s) * (float)(a1024 & 3u) * 0.25f; }
static void ray(uint32_t a, int32_t r0, int32_t r1, int32_t oy, uint16_t c)     /* a: 0 at the top, 1024 round */
{
    float s = ring_sin(a), k = -ring_sin(a + 256u);
    cv_line(RING_X + (int32_t)(s * (float)r0 + 120.5f) - 120, RING_Y + (int32_t)(k * (float)r0 + 120.5f) - 120 - oy,
            RING_X + (int32_t)(s * (float)r1 + 120.5f) - 120, RING_Y + (int32_t)(k * (float)r1 + 120.5f) - 120 - oy, c);
}
static void draw_half(int32_t oy)
{
    char b[16];
    uint32_t i, j, head = RN.head, step = RN.step, play = RN.play;
    cv_begin(240, 120, RN_BG);
    for (i = 0; i < RING_BARS; i++) {
        uint32_t sl = i / BRK_BARS_A_SLICE, in = i % BRK_BARS_A_SLICE, at = RN.head_ph * BRK_BARS_A_SLICE >> 8;
        int32_t h = RING_IN + 5 + (RING_OUT - RING_IN - 5) * BRK_RING[i] / 255;
        if (RN.head_rev) at = BRK_BARS_A_SLICE - 1u - at;
        uint16_t c = sl == head ? RN_INK : RN.keys >> sl & 1u ? RN_INK : BRK_CLASS[sl] == 2u ? RN_LOW : RN_MID;
        if (sl == head && in == at && play) h = RING_OUT + 5;
        if (in == BRK_BARS_A_SLICE - 1u) continue;      /* (a gap between slices) */
        for (j = 0; j < 7u; j += 2u) ray((i * 1024u + 200u) / RING_BARS + j, RING_IN, h, oy, c);
    }
    for (i = 0; i < RN_STEPS; i++) {                    /* the chop, inside: its step's place, a tick to where the slice is from */
        const RnStep *s = &RN.plan[i];
        uint32_t a = i * 64u + 28u;
        uint16_t c = play && i == step ? RN_INK : RN_MID;
        if (s->gap) continue;
        ray(a, s->slice == i ? 38 : 32, 41, oy, c); ray(a + 3u, s->slice == i ? 38 : 32, 41, oy, c);
        if (s->rolls > 1u) ray(a + 14u, 35, 41, oy, c);
    }
    if (oy == 0) {
        cv_text(0, 0, &AF_S, PAGE_NAME[rn_page], RN_INK);
        num(b, (int32_t)(rn_cpu_q8 * 100u >> 8)); { char *e = b; while (*e) e++; *e++ = '%'; *e = 0; }
        cv_text_r(240, 0, &AF_S, b, rn_cpu_q8 > 240u ? RN_INK : RN_MID, RN_BG);
    }
    {   /* the middle: what was just done, else the slice, else the tempo */
        const char *w = rn_said && fm1_ms - rn_said_ms < 1100u ? rn_said : 0;
        if (!w) { if (head < BRK_SLICES) { num(b, (int32_t)head + 1); w = b; } else w = "-"; }
        cv_text_c(RING_X, RING_Y - 7 - oy, &AF_S, w, RN_INK, RN_BG);
    }
    if (oy) {
        for (i = 0; i < 4u; i++) {
            uint32_t k = rn_page * 4u + i;
            int32_t x = 30 + 60 * (int32_t)i;
            const char *nm = KN[k].name;
            if (RN.h_stutter && i == 0) { nm = "RATE"; str_cpy(b, ST_NAME[RN.stutter_div], 8); } else kn_text(k, b);
            cv_text_c(x, 204 - oy, &AF_S, nm, RN_MID, RN_BG);
            cv_text_c(x, 224 - oy, &AF_S, b, RN_INK, RN_BG);
        }
    }
    cv_blit(0, (uint32_t)oy);
}

/* ---- the keys: F to G, 27 of them; white = the 16 slices, black = the moves, the macros, the mutes ---- */
static int key_black(uint32_t k) { return (int)((0x54Au >> ((k + 5u) % 12u)) & 1u); }   /* key 0 is an F */
#define BTN_PLAY 12u
#define BTN_HOME 8u
#define BTN_FX 2u
#define BTN_GLO 7u
enum { MV_THROW, MV_STUTTER, MV_REVERSE, MV_DROP, MV_CRUNCH, MV_PITCH, MV_FILTER, MV_SPACE, MV_HALF, MV_MUTE_BRK, MV_MUTE_SUB };
static const char *const MV_NAME[11] = {"THROW", "STUT", "REV", "DROP", "CRSH", "PITCH", "FILT", "SPACE", "HALF", "BRK", "SUB"};
static uint32_t midi_keys;                              /* slices held over MIDI (the audio's) */
static volatile uint32_t hand_keys;

static void app_frame(uint32_t m)
{
    static uint32_t drawn, dirty, black_was;
    uint32_t press = fm1_input_edges(0), notes = fm1_in.notes, white = 0, black = 0, k, w = 0, bk = 0, i, down;
    if (rn_ram[1] && rn_dec < RN_BLKS) { uint32_t to = rn_dec + 8u > RN_BLKS ? RN_BLKS : rn_dec + 8u; rinse_decode4(BRK_AD, rn_ram[1], rn_dec, to); rn_dec = to; }
    (void)fm1_input_note_edges();
    for (k = 0; k < 27u; k++) { if (key_black(k)) black |= (notes >> k & 1u) << bk++; else white |= (notes >> k & 1u) << w++; }
    hand_keys = white;
    down = black & ~black_was; black_was = black;
    for (i = 0; i < 11u; i++) if (down >> i & 1u) say(MV_NAME[i]);
    if (down >> MV_THROW & 1u) RN.throw_next = 1;
    RN.h_stutter = black >> MV_STUTTER & 1u; RN.h_rev = black >> MV_REVERSE & 1u; RN.h_drop = black >> MV_DROP & 1u;
    RN.h_crunch = black >> MV_CRUNCH & 1u; RN.h_pitch = black >> MV_PITCH & 1u; RN.h_filter = black >> MV_FILTER & 1u;
    RN.h_space = black >> MV_SPACE & 1u; RN.h_half = black >> MV_HALF & 1u;
    if (down >> MV_MUTE_BRK & 1u) RN.mute_brk ^= 1u;
    if (down >> MV_MUTE_SUB & 1u) RN.mute_sub ^= 1u;
    if (press >> BTN_PLAY & 1u) { if (!RN.play) { RN.restart = 1; rn_cpu_top = 0; } RN.play ^= 1u; }
    if (press >> BTN_HOME & 1u) rn_page = 0;
    if (press >> BTN_FX & 1u) rn_page = 1;
    if (press >> BTN_GLO & 1u) rn_page = 2;
    {
        int32_t t = pn_take(0, fm1_enc_take(0)), p = (int32_t)rn_page + t;
        rn_page = (uint8_t)(p < 0 ? 0 : p >= (int32_t)PAGES ? (int32_t)PAGES - 1 : p);
        t = pn_take(1, fm1_enc_take(1));                /* ALGORITHM: the next chop, the one before */
        if (t) { RN.seed += (uint32_t)t; say(t > 0 ? "NEXT" : "LAST"); }
        (void)pn_take(6, fm1_enc_take(6));
        for (i = 0; i < 4u; i++) {
            t = pn_take(2u + i, fm1_enc_take(2u + i));
            if (!t) continue;
            if (i == 0 && RN.h_stutter) { int32_t v = (int32_t)RN.stutter_div + t; RN.stutter_div = (uint8_t)(v < 0 ? 0 : v > 4 ? 4 : v); continue; }
            k = rn_page * 4u + i;
            t += kn[k]; kn[k] = (uint8_t)(t < 0 ? 0 : t > KN[k].max ? KN[k].max : t);
        }
    }
    kn_apply();
    fm1_led_key(BTN_PLAY, RN.play); fm1_led_key(BTN_HOME, rn_page == 0); fm1_led_key(BTN_FX, rn_page == 1); fm1_led_key(BTN_GLO, rn_page == 2);
    for (k = 0, w = 0, bk = 0; k < 27u; k++) {          /* the slice sounding lit; a held move, a mute */
        int on;
        if (key_black(k)) { i = bk++; on = i == MV_THROW ? RN.throw_next : i == MV_MUTE_BRK ? RN.mute_brk : i == MV_MUTE_SUB ? RN.mute_sub : (int)(black >> i & 1u); }
        else { i = w++; on = RN.head == i; }
        fm1_led_key(14u + k, on);
    }
    if (!drawn || fm1_ms - drawn >= 33u) {              /* the ring's two halves, one after the other */
        drawn = fm1_ms ? fm1_ms : 1u;
        gfx_frame(1); draw_half((dirty ^= 1u) ? 0 : 120); gfx_frame(0);
    }
    while (fm1_ms - m < 15u) {}
}

/* ---- MIDI in, USB and TRS: the clock (24 a beat), Start, Stop; notes from C2 (36) up are the 16 slices ---- */
#define MF_TICKS_S (1000000u * FM1_TICKS_PER_US)
static struct { uint32_t last, src; float iv; } mf;
static void mf_pulse(uint32_t t, uint32_t src)
{
    uint32_t d = t - mf.last;
    if (RN.sync && mf.src != src && d < MF_TICKS_S / 2u) return;   /* (another source is followed) */
    if (RN.sync && mf.src == src && d < MF_TICKS_S / 2u) {
        mf.iv = mf.iv > 0.0f ? mf.iv + ((float)d - mf.iv) * 0.08f : (float)d;
        float f = 6.0f * mf.iv * (44100.0f * 256.0f / (float)MF_TICKS_S);
        RN.f16 = (uint32_t)rn_clamp(f, 44100.0f * 64.0f * 60.0f / 300.0f, 44100.0f * 64.0f * 60.0f / 40.0f);
    } else { RN.sync = 1; mf.src = src; mf.iv = 0.0f; }
    mf.last = t;
    rinse_pulse(&RN);
}
static void rn_midi(void)
{
    uint32_t left = 64u;
    if (midi_in_overflow) { mi_r = mi_w; midi_keys = 0; RING_PUBLISH(); midi_in_overflow = 0; }
    while (mi_r != mi_w && left--) {
        uint32_t at = mi_r % MQ, pkt = midi_in_q[at], st = pkt >> 8 & 0xFFu, t = midi_in_time[at], src = midi_in_source[at];
        uint32_t d1 = pkt >> 16 & 0x7Fu, d2 = pkt >> 24 & 0x7Fu;
        if (midi_render_timed && (int32_t)(t - midi_render_time) > 0) break;    /* (a later block's) */
        mi_r++;
        if (st == 0xF8u) mf_pulse(t, src);
        else if (st == 0xFAu) { RN.sync = 1; mf.src = src; mf.last = t; RN.restart = 1; RN.play = 1; }
        else if (st == 0xFBu) RN.play = 1;
        else if (st == 0xFCu) RN.play = 0;
        else if ((st & 0xE0u) == 0x80u && d1 >= 36u && d1 < 52u) {
            if (st & 0x10u && d2) midi_keys |= 1u << (d1 - 36u); else midi_keys &= ~(1u << (d1 - 36u));
        } else if ((st & 0xF0u) == 0xB0u && d1 == 123u) midi_keys = 0;
        RING_PUBLISH();
    }
    if (RN.sync && (int32_t)(midi_render_time - mf.last) > (int32_t)(MF_TICKS_S / 2u)) RN.sync = 0;   /* the clock stopped: on alone */
}

/* ---- the audio ---- */
static float rn_L[RN_BLOCK], rn_R[RN_BLOCK];
static void app_audio_half(void) {}
static RN_HOT void app_audio_block(int32_t *out, uint32_t n, uint32_t t_out)
{
    uint32_t i, j;
    float vol = (float)rn_master * (32767.0f / 1024.0f);
    (void)t_out;
    rn_midi();
    RN.keys = hand_keys | midi_keys;
    for (j = 0; j + RN_BLOCK <= n; j += RN_BLOCK) {
        rinse_block(&RN, rn_L, rn_R);
        for (i = 0; i < RN_BLOCK; i++) { out[2u * (j + i)] = (int32_t)(rn_L[i] * vol); out[2u * (j + i) + 1u] = (int32_t)(rn_R[i] * vol); }
    }
}
#if MELODEE_USB_AUDIO
static const int32_t *app_audio_stems(void) { return 0; }
static uint32_t app_audio_usb_q12(void) { return 4096u; }
#endif
static void app_audio_post(int32_t *out, uint32_t n) { (void)out; (void)n; }
static uint32_t app_audio_done(uint32_t all)
{
    uint32_t q8 = all / FM1_TICKS_PER_US * 256u / (HALF_FRAMES * 1000000u / 44100u);
    rn_cpu_q8 = q8 > rn_cpu_q8 ? q8 : rn_cpu_q8 - ((rn_cpu_q8 - q8 + 63u) >> 6);   /* the peak, falling slowly */
    if (q8 > rn_cpu_top) rn_cpu_top = q8;
    return q8;
}

#include "audio.c"
#include "fm1_flash.h"
#include "storage_hw.c"
#include "ota.c"
#include "ota_hw.c"

static void app_boot_storage(void)                      /* as Tessera: writes only on the 1 MiB parts the FM-1 ships with */
{
    uint32_t f = irq_save(), jid = FL_FAR(fl_jedec_ram)();
    flash_ok = jid == 0x856014u || jid == 0xB36014u;
    irq_restore(f);
    if (flash_ok) ota_boot_cleanup();
}
static int app_flash_ok(void) { return flash_ok; }

#include "main.c"
