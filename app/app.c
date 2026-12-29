/* SPDX-License-Identifier: GPL-3.0-only
 * Rinse: the FM-1 firmware's unity build, on Tessera's platform (the tessera/ submodule), as Soft Wax and Reel.
 *   python3 tessera/tools/build.py --app .        (app.json: package rinse)
 * The first test build: one built-in break, 8-bit or 4-bit, played from the white keys and by the chopper; the load
 * on the screen. What it keeps in the flash: the scenes (scenes.c), one sector. */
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
#define UH_NAME8_TEST 1                     /* (usb_host.c uh_name8: the devices' names in 8 letters) */
#define UH_CDC 1                            /* (the host: a monome crow too) */
#define UH_MULTI 1                          /* (the host: up to four devices on a hub at once) */
#define MELODEE_USB_HOST 1                  /* SAVE + SEQ: the USB-C port as the host of USB MIDI devices, as Soft Wax */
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
#define RN_EVENTS 1
#define SW_DEVICE 1                                     /* (dsp.h: Soft Wax's pad, its hot parts from RAM) */
#define SW_HOT RN_HOT
#include "../dsp/pad.c"
#include "../dsp/rinse.c"

extern uint8_t _resource_start[], _resource_end[];     /* the audio working arena (app.ld): the breaks */
static Rinse RN;
static uint8_t *rn_ram;                                 /* the three breaks, as 8-bit or as 4-bit unpacked (BITS): there's room for one of the two */
static uint32_t rn_dec, rn_have;                        /* blocks of 504 samples changed over so far (rn_bits: to what); the breaks the arena holds */
static uint8_t rn_bits;
static int16_t rn_echo[RN_ECHO];                        /* (beside the arena, which the breaks fill) */
enum { RN_BLKS = (BRK_N + 503u) / 504u };
static volatile uint32_t rn_cpu_q8, rn_cpu_top;         /* the audio's load: 256 = all of a block's time; the most since PLAY */

/* ---- the knobs: four a page; HOME, FX, SEQ, ARP, ENV and GLO open their pages, where each was left, pressed again
 * the next; SELECT turns the button's pages and stops at the ends ---- */
enum { K_CHOP, K_ROLLS, K_GAPS, K_EDIT, K_BREAK, K_BASS, K_PAD, K_ECHO, K_TUNE, K_BITS, K_CRUNCH, K_RATE, K_BPM, K_HALF, K_KEY, K_MOVE,
       K_LINE, K_PHRS, K_WNDR, K_DENS, K_DECAY, K_GLIDE, K_PUNCH, K_DRIVE, K_BTONE, K_BDUCK, K_ACNT, K_BOCT, K_CHORD, K_PTONE, K_SWELL, K_PDUCK,
       K_KIT, K_KX, K_KY, K_KFOL, K_KKICK, K_KTUNE, K_KDEC, K_KHARD, K_KSNR, K_KSTONE, K_KHATS, K_KHDEC,   /* DRUMS */
       K_BEND, K_BMANY, K_BFLIP, K_SBEND,               /* ROLL */
       K_MIXA, K_MIXB, K_MIXC, K_HOLD, K_FKICK, K_FSNR, K_FHAT, K_KEYB,   /* BREAKS, BY DRUM */
       K_TURN, K_BUILD, K_BHIT, K_BGAP,                 /* TURNS */
       K_PRESO, K_PSOUND, K_PNOTES, K_POCT, K_PSPREAD, K_PPLAY, K_PRATE, K_PGATE, K_PSWEEP, K_PSBARS,   /* the PAD's (Soft Wax's PAD to PAD 4) */
       K_FILT, K_MAC1, K_MAC2, K_MAC3, K_MAC4,          /* PERFORM's filter; the MACROS */
       K_SOUNDS,                                        /* (from here on: the FM-1's, not the sound's) */
       K_MO_CLOCK = K_SOUNDS, K_MP_SLICE, K_MO_SCH, K_MO_MAP, K_MP_BASS, K_MP_BCH, K_MP_PAD, K_MP_PCH,
       K_CW_OUT1, K_CW_OUT2, K_CW_OUT3, K_CW_OUT4, K_CW_IN1, K_CW_IN2, K_CW_JF, K_CW_WS, K_CW_JFOCT, K_CW_WSOCT, K_MP_KIT, K_LN_MODE, K_LN_NOTE, K_LN_KCH, K_LN_SCH, K_LN_HCH, K_WHEN, K_CLR, K_SGROW, K_SGSCN, K_SGBAR, K_SONG, K_BLND, K_MMAT, K_MMSET, K_MMFROM, K_MMTO, K_FDAT, K_FDCC, K_FDSET, K_FDIN, K_X1, K_X2, K_BT, K_COUNT = K_BT + 4 };
enum { PG_CHOP, PG_MIX, PG_ROLL, PG_BRKS, PG_BYDR, PG_SCENE, PG_SONG, PG_TURN, PG_SOUND, PG_PERF, PG_MACRO, PG_MMAP, PG_TIME, PG_BASS, PG_BASS2, PG_BASS3, PG_BSTEP, PG_KIT, PG_KICK, PG_TOPS, PG_PAD, PG_PAD2, PG_PAD3, PG_PAD4, PG_MIDI, PG_PARTS, PG_LANES, PG_LANE2, PG_FADERS, PG_CROW, PG_CROW2, PG_CROW3, PG_ABOUT, PAGES };
enum { MV_THROW, MV_STUTTER, MV_REVERSE, MV_DROP, MV_CRUNCH, MV_PITCH, MV_FILTER, MV_SPACE, MV_HALF, MV_MUTE_BRK, MV_MUTE_BASS };
static const char *const MV_NAME[11] = {"THROW", "STUT", "REV", "DROP", "CRSH", "PITCH", "FILT", "SPACE", "HALF", "BRK", "BASS"};
/* a part's place: Rinse's own sound (LOCAL); MIDI alone, to ALL or DEV 1-4; or both (+) */
enum { MP_SW, MP_MIDI, MP_BOTH = 6, MP_N = 11 };
static uint32_t mp_dev(uint32_t v) { return v == MP_SW ? 0u : (v - 1u) % 5u; }
static int mp_out(uint32_t v) { return v != MP_SW; }
static int mp_own(uint32_t v) { return v == MP_SW || v >= MP_BOTH; }
enum { CW_OFF, CW_CLOCK, CW_BEAT, CW_BAR, CW_KICK, CW_SNARE, CW_HATS, CW_SLICE, CW_BTRIG, CW_ROOT, CW_BASS, CW_N };
enum { CI_OFF, CI_BASS, CI_PAD, CI_N };
/* the DRUMS' lanes (LANES, as Soft Wax's): GM n, all on channel n with General MIDI's notes; n-n+2, a channel each in a row; OWN, LANE 2's */
enum { LN_ROW = 16, LN_OWN = 30, LN_N = 31, LN_AUTO = 128 };
#define CTL_N (K_SOUNDS + 9u)                           /* what a crow input or a CC can move: a sound's knob, or a move held */
static const struct { const char *name; uint8_t max, def; } KN[K_COUNT] = {
    {"CHOP", 20, 0}, {"ROLL", 20, 0}, {"GAPS", 20, 0}, {"EDIT", 4, 1},
    {"BRK", 20, 16}, {"BASS", 20, 12}, {"PAD", 20, 0}, {"ECHO", 20, 12},
    {"TUNE", 24, 12}, {"BITS", 1, 0}, {"CRSH", 20, 0}, {"STUT", 4, 1},
    {"BPM", 160, 130}, {"HALF", 1, 0}, {"KEY", 11, 5}, {"MOVE", 3, 0},
    {"LINE", LINE_N - 1, LINE_LONG}, {"PHRS", 2, 0}, {"WNDR", 20, 10}, {"DENS", 20, 10},
    {"DEC", 20, 13}, {"SLID", 20, 8}, {"PNCH", 20, 8}, {"DRIV", 20, 6},
    {"TONE", 20, 8}, {"DUCK", 20, 10}, {"ACNT", 20, 8}, {"OCT", 2, 1},
    {"CHRD", 4, 2}, {"CUT", 25, 7}, {"SWEL", 20, 8}, {"PDCK", 20, 10},
    {"DRUM", 20, 12}, {"FILL", 20, 8}, {"FEEL", 20, 4}, {"FOLO", 2, 0}, {"KICK", 20, 16}, {"KTUN", 20, 8}, {"KDEC", 20, 9}, {"HARD", 20, 9}, {"SNAR", 20, 8}, {"STON", 20, 10}, {"HATS", 20, 7}, {"HDEC", 20, 5},
    {"BEND", 24, 18}, {"MANY", 20, 8}, {"FLIP", 20, 0}, {"SBND", 24, 12},
    {"BRKA", 20, 20}, {"BRKB", 20, 0}, {"BRKC", 20, 0}, {"HOLD", 4, 1}, {"KFRM", 3, 0}, {"SFRM", 3, 0}, {"HFRM", 3, 0}, {"KEYS", 2, 0},
    {"TURN", 20, 0}, {"BILD", 3, 0}, {"HIT", 2, 0}, {"GAP", 3, 2},
    {"RESO", 20, 0}, {"SND", PS_SOUNDS - 1, 0}, {"NOTE", 3, 3}, {"OCT", 4, 2}, {"SPRD", 20, 14}, {"PLAY", PP_N - 1, 0}, {"RATE", 5, 1}, {"GATE", 20, 10}, {"SWEP", 20, 0}, {"SBAR", 3, 1},
    {"FILT", 40, 20}, {"MAC1", 40, 0}, {"MAC2", 40, 0}, {"MAC3", 40, 0}, {"MAC4", 40, 0},
    {"CLK", 1, 0}, {"SLCE", MP_N - 1, 0}, {"CH", 15, 0}, {"MAP", 1, 0},
    {"BASS", MP_N - 1, 0}, {"CH", 15, 1}, {"PAD", MP_N - 1, 0}, {"CH", 15, 2},
    {"OUT1", CW_N - 1, 0}, {"OUT2", CW_N - 1, 0}, {"OUT3", CW_N - 1, 0}, {"OUT4", CW_N - 1, 0},
    {"IN1", CTL_N, 0}, {"IN2", CTL_N, 0}, {"JF", CI_N - 1, 0}, {"W/", CI_N - 1, 0},
    {"JF", 4, 2}, {"W/", 4, 2}, {"DRUM", MP_N - 1, 0}, {"LANE", LN_N - 1, 9}, {"NOTE", LN_AUTO, LN_AUTO}, {"KICK", 15, 9}, {"SNAR", 15, 10}, {"HATS", 15, 11}, {"WHEN", 3, 1}, {"CLR", 0, 0}, {"ROW", 0, 0}, {"SCN", 0, 0}, {"BARS", 0, 0}, {"SONG", 2, 1}, {"BLND", 0, 0}, {"SLOT", 0, 0}, {"SET", 0, 0}, {"FROM", 0, 0}, {"TO", 0, 0}, {"FADR", 0, 0}, {"CC", 0, 0}, {"SET", 0, 0}, {"IN", 0, 0}, {"", 0, 0}, {"", 0, 0},
    {"STEP", 0, 0}, {"NOTE", 0, 0}, {"LEN", 0, 0}, {"FEEL", 0, 0}};
static const uint8_t PG_K[PAGES] = {K_CHOP, K_BREAK, K_BEND, K_MIXA, K_FKICK, K_WHEN, K_SGROW, K_TURN, K_TUNE, K_BLND, K_MAC1, K_MMAT, K_BPM, K_LINE, K_DECAY, K_BTONE, K_BT, K_KIT, K_KKICK, K_KSNR, K_CHORD, K_PSOUND, K_PPLAY, K_PSWEEP, K_MO_CLOCK, K_MP_BASS, K_MP_KIT, K_LN_KCH, K_FDAT, K_CW_OUT1, K_CW_IN1, K_CW_JFOCT, K_X1};
static const char *const PAGE_NAME[PAGES] = {"CHOP", "MIX", "ROLL", "BREAKS", "BY DRUM", "SCENES", "SONG", "TURNS", "SOUND", "PERFORM", "MACROS", "MAP", "TIME", "BASS", "808", "TONE", "BSTEP", "DRUMS", "KICK", "TOPS", "PAD", "VOICE", "PULSE", "SWEEP", "MIDI", "PARTS", "LANES", "LANE 2", "FADERS", "CROW", "CROW 2", "CROW 3", "ABOUT"};
static const char *const TAB_NAME[PAGES] = {"CHOP", "MIX", "ROLL", "BREAKS", "BY DRUM", "SCENES", "SONG", "TURNS", "SOUND", "PERF", "MACRO", "MAP", "TIME", "BASS", "808", "TONE", "STEP", "DRUMS", "KICK", "TOPS", "PAD", "VOICE", "PULSE", "SWEEP", "MIDI", "PART", "LANE", "LN2", "FADR", "CR1", "CR2", "CR3", "ABOUT"};
static const uint8_t PHR[3] = {1, 2, 4};
static const char *const EDIT_NAME[5] = {"1BAR", "2BAR", "4BAR", "8BAR", "LOCK"};
static const char *const ST_NAME[5] = {"1/8", "1/16", "16T", "1/32", "1/64"};
static const char *const KEY_NAME[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
static const char *const MOVE_NAME[4] = {"OFF", "2BAR", "4BAR", "8BAR"}, *const LINE_NAME[LINE_N] = {"KICK", "LONG", "RIFF", "STEPS"};
static const char *const CHORD_NAME[5] = {"MIN", "7TH", "9TH", "SUS", "5TH"}, *const CLS_NAME[3] = {"KICK", "SNARE", "HAT"};
static const char *const HOLD_NAME[5] = {"1/8", "1/4", "1/2", "1BAR", "2BAR"}, *const FROM_NAME[4] = {"MIX", "A", "B", "C"};
static const char *const PSND_NAME[3] = {"SAW", "STRNG", "GLASS"}, *const PPLAY_NAME[5] = {"HOLD", "PULSE", "UP", "DOWN", "RND"}, *const PRATE_NAME[6] = {"1/16", "1/8", "3/16", "1/4", "1/2", "1BAR"};
static const char *const BUILD_NAME[4] = {"OFF", "1BAR", "2BAR", "4BAR"}, *const BHIT_NAME[3] = {"SNARE", "KICK", "BOTH"}, *const BGAP_NAME[4] = {"OFF", "1/8", "1/4", "1/2"};
static const char *const FEEL_NAME[KIT_FEELS] = {"HALF", "2STEP", "GHOST", "ROLL", "JUNGL", "STEP"}, *const FOL_NAME[3] = {"MAP", "KICK", "ALL"};
static const char *const CW_NAME[CW_N] = {"OFF", "CLOCK", "BEAT", "BAR", "KICK", "SNARE", "HATS", "SLICE", "BTRIG", "ROOT", "BASS"}, *const CI_NAME[CI_N] = {"OFF", "BASS", "PAD"};
static uint32_t page_knob(uint32_t i);
static void bt_text(uint32_t i, char *b);
static void sg_text(uint32_t k, char *b);
static const char *kn_name(uint32_t k) { return KN[k].name; }
static int is_pad(uint32_t p) { return p >= PG_PAD && p <= PG_PAD4; }
static uint8_t kn[K_COUNT], rn_page;                    /* (BPM: 40 + kn) */
static volatile uint8_t ctl_knob[K_SOUNDS];             /* a knob asked for from the audio (crow's inputs, a CC): value + 1 */
static volatile uint32_t ctl_moves, ctl_downs;          /* the moves held from there, and those just pressed */
static uint32_t rn_master = 1024u;
static void ctl_set(uint32_t t, uint32_t v)             /* t 1 ..: a knob, then the moves; v 0 .. 127 */
{
    if (!t || t > CTL_N) return;
    t--;
    if (t < K_SOUNDS) ctl_knob[t] = (uint8_t)(v + 1u);
    else {
        const uint32_t b = 1u << (t - K_SOUNDS);
        if (v < 64u) ctl_moves &= ~b; else if (!(ctl_moves & b)) { ctl_moves |= b; ctl_downs |= b; }
    }
}

static void num(char *b, int32_t v) { char t[8]; uint32_t n = 0, m = (uint32_t)(v < 0 ? -v : v); if (v < 0) *b++ = '-'; do { t[n++] = (char)('0' + m % 10u); m /= 10u; } while (m); while (n) *b++ = t[--n]; *b = 0; }
static void dev_text(char *b, uint32_t v)               /* LOCAL, ALL, a device by its name (RYTM), DEV n while none is there; + both */
{
    uint32_t dev = mp_dev(v);
    if (v == MP_SW) { str_cpy(b, "LOCAL", 8); return; }
    if (v >= MP_BOTH) *b++ = '+';
    if (!dev) { str_cpy(b, "ALL", 4); return; }
#if MELODEE_USB_HOST
    {
        uint32_t s = uh_port_slot(dev - 1u);
        if (uh.on && s < UH_DEVS && uh_d[s].name[0]) { char n[9]; uh_name8(n, uh_d[s].name); if (n[0]) { str_cpy(b, n, 9); return; } }
    }
#endif
    str_cpy(b, "DEV", 4); b[3] = (char)('0' + dev); b[4] = 0;
}
static void pf_text(uint32_t k, char *b);
static uint32_t mc_as(uint32_t k, int32_t *v);
static void kn_say(uint32_t k, int32_t v, char *b)      /* a knob's value v in words (b: 16) */
{
    k = mc_as(k, &v);                                   /* (MAP's FROM and TO: as the setting they are for says it) */
    if (k == K_EDIT) str_cpy(b, EDIT_NAME[v], 8);
    else if (k == K_TUNE || k == K_BEND || k == K_SBEND) { if (v > 12) *b++ = '+'; num(b, v - 12); }
    else if (k == K_BITS) str_cpy(b, v ? "4" : "8", 8);
    else if (k == K_RATE) str_cpy(b, ST_NAME[v], 8);
    else if (k >= K_BLND && k <= K_FDIN) pf_text(k, b);
    else if (k == K_FILT) { if (v == 20) str_cpy(b, "OFF", 4); else { str_cpy(b, v < 20 ? "LP" : "HP", 3); num(b + 2, v < 20 ? 20 - v : v - 20); } }
    else if (k == K_BPM) num(b, RN.sync ? (int32_t)((44100u * 60u * 64u + RN.f16 / 2u) / RN.f16) : v + 40);
    else if (k == K_HALF || k == K_MO_CLOCK) str_cpy(b, v ? "ON" : "OFF", 8);
    else if (k == K_KEY) { str_cpy(b, KEY_NAME[v], 4); str_cpy(b + str_len(b), "M", 2); }
    else if (k == K_MOVE) str_cpy(b, MOVE_NAME[v], 8);
    else if (k == K_LINE) str_cpy(b, LINE_NAME[v], 8);
    else if (k == K_CHORD) str_cpy(b, CHORD_NAME[v], 8);
    else if (k == K_KY) { str_cpy(b, FEEL_NAME[v / 4], 6); if (v % 4) { b[3] = 0; str_cpy(b + str_len(b), "+", 2); num(b + str_len(b), v % 4); } }   /* (between two feels: ROL+2) */
    else if (k == K_KTUNE) num(b, (int32_t)(43.0f * fm_exp2f((float)v * (1.0f / 16.0f)) + 0.5f));   /* Hz */
    else if (k == K_WHEN) str_cpy(b, EDIT_NAME[v], 8);
    else if (k == K_CLR) str_cpy(b, "TURN", 8);
    else if (k >= K_SGROW && k <= K_SONG) sg_text(k, b);
    else if (k == K_HOLD) str_cpy(b, HOLD_NAME[v], 8);
    else if (k >= K_FKICK && k <= K_FHAT) str_cpy(b, FROM_NAME[v], 8);
    else if (k == K_KEYB) str_cpy(b, FROM_NAME[v + 1u], 8);
    else if (k == K_PSOUND) str_cpy(b, PSND_NAME[v], 8);
    else if (k == K_PNOTES) num(b, v + 1);
    else if (k == K_POCT) { if (v > 2) *b++ = '+'; num(b, v - 2); }
    else if (k == K_PPLAY) str_cpy(b, PPLAY_NAME[v], 8);
    else if (k == K_PRATE) str_cpy(b, PRATE_NAME[v], 8);
    else if (k == K_PSBARS) str_cpy(b, EDIT_NAME[v], 8);
    else if (k == K_LN_MODE) { if (v >= LN_OWN) str_cpy(b, "OWN", 4); else if (v < LN_ROW) { str_cpy(b, "GM", 4); num(b + 2, v + 1); } else { num(b, v - LN_ROW + 1); str_cpy(b + str_len(b), "-", 2); num(b + str_len(b), v - LN_ROW + 3); } }
    else if (k == K_LN_NOTE) { if (v >= LN_AUTO) str_cpy(b, "AUTO", 8); else num(b, v); }
    else if (k >= K_LN_KCH && k <= K_LN_HCH) num(b, v + 1);
    else if (k == K_BUILD) str_cpy(b, BUILD_NAME[v], 8);
    else if (k == K_BHIT) str_cpy(b, BHIT_NAME[v], 8);
    else if (k == K_BGAP) str_cpy(b, BGAP_NAME[v], 8);
    else if (k == K_KFOL) str_cpy(b, FOL_NAME[v], 8);
    else if (k == K_BOCT) { if (v > 1) *b++ = '+'; num(b, v - 1); }
    else if (k == K_CW_JFOCT || k == K_CW_WSOCT) { if (v > 2) *b++ = '+'; num(b, v - 2); }
    else if (k == K_MP_SLICE || k == K_MP_BASS || k == K_MP_PAD || k == K_MP_KIT) dev_text(b, (uint32_t)v);
    else if (k == K_MO_SCH || k == K_MP_BCH || k == K_MP_PCH) num(b, v + 1);
    else if (k == K_MO_MAP) str_cpy(b, v ? "PADS" : "OCTA", 8);
    else if (k >= K_CW_OUT1 && k <= K_CW_OUT4) str_cpy(b, CW_NAME[v], 8);
    else if (k == K_CW_IN1 || k == K_CW_IN2) str_cpy(b, !v ? "OFF" : v <= K_SOUNDS ? KN[v - 1].name : MV_NAME[v - 1 - K_SOUNDS], 8);
    else if (k == K_CW_JF || k == K_CW_WS) str_cpy(b, CI_NAME[v], 8);
    else if (k == K_PHRS) { num(b, PHR[v]); str_cpy(b + str_len(b), "BAR", 4); }
    else if (k >= K_BT) bt_text(k - K_BT, b);
    else if (k >= K_X1) *b = 0;
    else num(b, v);
}
static void kn_text(uint32_t k, char *b) { kn_say(k, kn[k], b); }
static int cw_pad_on(void);
static void kn_apply(void)
{
    static uint32_t was, was2;
    static uint8_t harm;
    uint32_t plan = kn[K_CHOP] | (uint32_t)kn[K_ROLLS] << 5 | (uint32_t)kn[K_GAPS] << 10 | (uint32_t)kn[K_LINE] << 15 | (RN.seed & 0x7Fu) << 17 | (uint32_t)(kn[K_WNDR] * 7u + kn[K_DENS] * 151u & 0xFFu) << 24, f;
    const uint32_t brks = kn[K_MIXA] | (uint32_t)kn[K_MIXB] << 5 | (uint32_t)kn[K_MIXC] << 10 | (uint32_t)kn[K_HOLD] << 15 | (uint32_t)kn[K_FKICK] << 18 | (uint32_t)kn[K_FSNR] << 20 | (uint32_t)kn[K_FHAT] << 22;
    for (f = 0; f < BREAKS; f++) { RN.mix[f] = f < rn_have ? kn[K_MIXA + f] : 0u; RN.from[f] = kn[K_FKICK + f] <= rn_have ? kn[K_FKICK + f] : 0u; }
    RN.hold = kn[K_HOLD]; RN.key_brk = kn[K_KEYB] < rn_have ? kn[K_KEYB] : 0u;
    RN.chop = kn[K_CHOP]; RN.rolls = kn[K_ROLLS]; RN.gaps = kn[K_GAPS]; RN.every = kn[K_EDIT];
    RN.tune = (int8_t)((int32_t)kn[K_TUNE] - 12); RN.crunch = kn[K_CRUNCH]; RN.echo = kn[K_ECHO];
    RN.brk_level = kn[K_BREAK]; RN.bass_level = kn[K_BASS]; RN.pad_level = kn[K_PAD]; RN.half = kn[K_HALF]; RN.stutter_div = kn[K_RATE];
    RN.key = kn[K_KEY]; RN.move = kn[K_MOVE]; RN.line = kn[K_LINE]; RN.phrase = PHR[kn[K_PHRS]]; RN.wander = kn[K_WNDR]; RN.density = kn[K_DENS]; RN.accent = kn[K_ACNT]; RN.decay = kn[K_DECAY]; RN.slide = kn[K_GLIDE]; RN.boct = (int8_t)((int32_t)kn[K_BOCT] - 1);
    RN.punch = kn[K_PUNCH]; RN.drive = kn[K_DRIVE]; RN.btone = kn[K_BTONE]; RN.bduck = kn[K_BDUCK];
    RN.chord = kn[K_CHORD]; RN.ptone = kn[K_PTONE]; RN.swell = kn[K_SWELL]; RN.pduck = kn[K_PDUCK];
    RN.bend = (int8_t)((int32_t)kn[K_BEND] - 12); RN.st_bend = (int8_t)((int32_t)kn[K_SBEND] - 12); RN.bend_many = kn[K_BMANY]; RN.bend_flip = kn[K_BFLIP];
    RN.kit_level = kn[K_KIT]; RN.kit_x = kn[K_KX]; RN.kit_y = kn[K_KY]; RN.kit_fol = kn[K_KFOL]; RN.k_kick = kn[K_KKICK]; RN.k_tune = kn[K_KTUNE]; RN.k_dec = kn[K_KDEC]; RN.k_hard = kn[K_KHARD];
    RN.k_snare = kn[K_KSNR]; RN.k_stone = kn[K_KSTONE]; RN.k_hats = kn[K_KHATS]; RN.k_hdec = kn[K_KHDEC];
    RN.preso = kn[K_PRESO]; RN.psound = kn[K_PSOUND]; RN.pnotes = kn[K_PNOTES]; RN.poct = kn[K_POCT]; RN.pspread = kn[K_PSPREAD]; RN.pplay = kn[K_PPLAY]; RN.prate = kn[K_PRATE]; RN.pgate = kn[K_PGATE]; RN.psweep = kn[K_PSWEEP]; RN.psbars = kn[K_PSBARS];
    RN.kit_own = (uint8_t)mp_own(kn[K_MP_KIT]);
    RN.filt = kn[K_FILT];
    RN.turn = kn[K_TURN]; RN.build = kn[K_BUILD]; RN.bd_hit = kn[K_BHIT]; RN.bd_gap = kn[K_BGAP];
    RN.brk_own = (uint8_t)mp_own(kn[K_MP_SLICE]); RN.bass_own = (uint8_t)mp_own(kn[K_MP_BASS]); RN.pad_own = (uint8_t)mp_own(kn[K_MP_PAD]);
    RN.pad.track = mp_out(kn[K_MP_PAD]) || cw_pad_on();
    if (!RN.sync) RN.f16 = 44100u * 60u * 64u / (kn[K_BPM] + 40u);
    if (plan != was || brks != was2) { f = irq_save(); was = plan; was2 = brks; rinse_plan(&RN); irq_restore(f); }
    f = ((uint32_t)kn[K_PNOTES] * 5u + kn[K_CHORD]) * 12u + kn[K_KEY];        /* KEY, CHRD or NOTE turned while the pad sounds: it moves there */
    if (f != harm) { harm = (uint8_t)f; if (RN.play) { f = irq_save(); rinse_chord(&RN); irq_restore(f); } }
    { static uint8_t on; if ((kn[K_PAD] != 0) != on) { on = kn[K_PAD] != 0; if (on && RN.play) { f = irq_save(); rinse_chord(&RN); irq_restore(f); } } }
}

/* ---- the platform's hooks: boot ---- */

#define RN_BG RGB(0, 0, 0)
#define RN_INK RGB(0xFF, 0xD0, 0x20)                    /* (MOSAIC's yellow: screen.c has the rest) */
static void app_boot_settings(void) { ux.bg = RN_BG; ux.theme = ux.text = ux.ink = RN_INK; }
static void app_boot_clock(uint32_t mhz) { (void)mhz; }
static void app_boot_splash(void) { lcd_fill(0, 0, 240, 240, RN_BG); }
static void cw_boot(void);
static void cx_boot(void);
static void look_set(void);
static void sc_boot(void);
static void mc_seen(void);
static void app_boot_state(void)
{
    cw_boot(); cx_boot(); look_set();
    uint32_t i;
    rn_ram = _resource_start;
    rn_have = (uint32_t)((uintptr_t)_resource_end - (uintptr_t)_resource_start) / BRK_N;   /* (three, unless the firmware grows into the arena) */
    if (rn_have > BREAKS) rn_have = BREAKS;
    for (i = 0; i < rn_have; i++) memcpy(rn_ram + i * BRK_N, rinse_break(i)->mu, BRK_N);
    rn_dec = rn_have * RN_BLKS;
    rinse_init(&RN, rn_ram, rn_echo);
    for (i = 0; i < K_COUNT; i++) kn[i] = KN[i].def;
    kn_apply();
    sc_boot(); mc_seen();
}
__attribute__((unused)) static void app_break_set(uint32_t n, const RinseBreak *b)   /* another break (the browser's editor, in the simulator): its slices now */
{
    if (n >= rn_have) return;
    uint32_t f = irq_save();
    rinse_use_break(&RN, n, b);
    memcpy(rn_ram + n * BRK_N, rinse_break(n)->mu, BRK_N);
    rinse_plan(&RN);
    irq_restore(f);
    rn_bits = 0;                                        /* (its 4-bit unpacked again if BITS is 4) */
    kn_apply();
}
static void brk_bits(void)                              /* BITS turned: the breaks change over where they are, a few blocks a frame, playing or not */
{
    uint32_t n;
    if (rn_bits != kn[K_BITS]) { rn_bits = kn[K_BITS]; rn_dec = 0; }
    for (n = 0; n < 12u && rn_dec < rn_have * RN_BLKS; n++, rn_dec++) {
        const uint32_t k = rn_dec / RN_BLKS, b = rn_dec % RN_BLKS, at = b * 504u;
        uint8_t *to = rn_ram + k * BRK_N;
        if (rn_bits) rinse_decode4(rinse_break(k)->ad, to, b, b + 1u);
        else memcpy(to + at, rinse_break(k)->mu + at, at + 504u > BRK_N ? BRK_N - at : 504u);
    }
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
static const char *rn_said; static uint32_t rn_said_ms;
/* LIGHTS: how bright the 14 buttons are that aren't lit (hal/fm1_input.h's first dim plane): dark, 1/64, 1/16, 1/4, as in the family's other firmware. SAVE + LFO.
 * From 4 on the 27 keys glow with them (Theo 2026-12-29: "as an option") */
#define LIGHTS_N 7u
static const char *const LIGHT_SAID[LIGHTS_N] = {"LIGHTS OFF", "LIGHTS LOW", "LIGHTS MID", "LIGHTS HIGH", "KEYS TOO, LOW", "KEYS TOO, MID", "KEYS TOO, HIGH"};
static uint8_t rn_lights = 2u;
static void lights_glow(uint32_t on)                    /* every frame; on 0: the simulator has the panel, all dark */
{
    static const uint8_t MASK[LIGHTS_N] = {255, 63, 15, 3, 63, 15, 3};
    const int n = rn_lights > 3u ? 41 : 14;
    uint32_t p, r;
    for (p = 0; p < FM1_NCOL; p++) {
        uint32_t m = 0;                                 /* (whole at once: the scan reads it from an interrupt) */
        for (r = 1; r < 5u; r++) if (FM1_KEYMAP[r][p] >= 0 && FM1_KEYMAP[r][p] < n) m |= 1u << r;
        fm1_led_dim[0][p] = (uint8_t)m;
    }
    fm1_led_dim_mask[0] = on ? MASK[rn_lights % LIGHTS_N] : 255u;
}
static void say(const char *s) { rn_said = s; rn_said_ms = fm1_ms ? fm1_ms : 1u; }
#if MELODEE_USB_HOST
static void app_usb_host(void)                          /* after uh_task: what the port found */
{
    if (!uh.msg) return;
    say(uh.msg == UH_MSG_ON ? "HOST ON" : uh.msg == UH_MSG_OFF ? "NO HOST" : uh.msg == UH_MSG_MIDI ? "MIDI OK" :
        uh.msg == UH_MSG_NOMIDI ? "NO MIDI" : uh.msg == UH_MSG_LOW ? "LOW SPD" : "LOST");
    uh.msg = 0;
}
#endif
static void app_service(uint32_t ms) { (void)ms; }
static void app_service_after(uint32_t ms) { (void)ms; }
static void app_quiet(void) { RN.play = 0; RN.keys = 0; }
static void app_redraw(void) { gfx_forget(); }

/* ---- the keys: F to G, 27 of them; white = the 16 slices, black = the moves, the macros, the mutes ---- */
static int key_black(uint32_t k) { return (int)((0x54Au >> ((k + 5u) % 12u)) & 1u); }   /* key 0 is an F */
#define BTN_PLAY 12u
#define BTN_HOME 8u
#define BTN_FX 2u
#define BTN_SEL 3u
#define BTN_GLO 7u
#define BTN_EDIT 6u
#define BTN_ENV 4u
#define BTN_LFO 5u
#define BTN_ARP 10u                                     /* BASS, beside SEQ, PLAY and the REC that records it, as in Soft Wax 1.3 (LFO before) */
#define BTN_SAVE 9u
#define BTN_SEQ 11u
#define BTN_REC 13u
static uint32_t midi_keys;                              /* slices held over MIDI (the audio's) */
static volatile uint32_t hand_keys;
static const struct { uint8_t btn, first, n; } PGB[9] = {   /* each page button, its pages */
    {BTN_HOME, PG_CHOP, 3}, {BTN_SEL, PG_BRKS, 2}, {BTN_EDIT, PG_SCENE, 3}, {BTN_FX, PG_SOUND, 4}, {BTN_SEQ, PG_TIME, 1}, {BTN_ARP, PG_BASS, 4}, {BTN_LFO, PG_KIT, 3}, {BTN_ENV, PG_PAD, 4}, {BTN_GLO, PG_MIDI, 9}};
static uint8_t pg_last[9];                              /* each button's page, as it was left (HOME always opens CHOP, GLO never ABOUT) */
static uint32_t page_group(void) { uint32_t g = 0; while (g < 8u && !(rn_page >= PGB[g].first && rn_page < (uint32_t)PGB[g].first + PGB[g].n)) g++; return g; }
static uint8_t ab_words;                                /* ABOUT's screen (screen.c) */
static void page_to(uint32_t p)
{
    uint32_t g;
    if (p == PG_ABOUT && rn_page != PG_ABOUT) ab_words = 0;   /* (it opens on the build and the credits) */
    rn_page = (uint8_t)p; g = page_group();
    if (g && p != PG_ABOUT) pg_last[g] = (uint8_t)(p - PGB[g].first);
}
static uint8_t h_on, h_id; static uint32_t h_ms;        /* OCT+ held (help.c): down; the card, 0 the page's; since when */
#define H_WAIT 400u
static int h_show(void) { return h_on && (h_id || fm1_ms - h_ms >= H_WAIT); }

static uint32_t page_knob(uint32_t i)                   /* PG_K's four in a row, but for these */
{
    static const struct { uint8_t page, at, k; } OWN[] = {{PG_SCENE, 2, K_BPM}, {PG_SCENE, 3, K_KEY}, {PG_MIX, 3, K_KIT}, {PG_SOUND, 3, K_ECHO}, {PG_PAD, 2, K_PRESO}, {PG_PAD, 3, K_SWELL},
        {PG_PAD3, 3, K_PDUCK}, {PG_PAD4, 2, K_X1}, {PG_PAD4, 3, K_X1}, {PG_LANES, 3, K_X1}, {PG_LANE2, 3, K_X1}, {PG_PERF, 1, K_KEYB}, {PG_PERF, 2, K_FILT}, {PG_PERF, 3, K_ECHO}};
    uint32_t n;
    if (!i && RN.h_stutter) return K_RATE;
    for (n = 0; n < sizeof OWN / sizeof *OWN; n++) if (OWN[n].page == rn_page && OWN[n].at == i) return OWN[n].k;
    return PG_K[rn_page] + i;
}
/* (STUTTER held: KNOB 1 its rate, its one place. MIX's fourth is the DRUMS' level, and the ECHO is on SOUND (Theo 2026-12-29): the knobs' order is the scenes', so only the pages move) */
enum { LOOKS = 10 };
static uint8_t rn_day, rn_look;                         /* the look (screen.c) */
#include "bstep.c"
#include "perform.c"
#include "scenes.c"
#include "faders.c"
#include "screen.c"

static void app_frame(uint32_t m)
{
    static uint32_t drawn, dirty, black_was, white_was, latched, latched_b, fine, oct_used;
    const uint32_t save = fm1_in.buttons >> BTN_SAVE & 1u;
    uint32_t press = fm1_input_edges(0), notes = fm1_in.notes, white = 0, black = 0, k, w = 0, bk = 0, i, down, hand = press | notes;   /* (hand: something touched: the power-on ends) */
    if (!boot_ms) boot_ms = fm1_ms ? fm1_ms : 1u;
    brk_bits();
    sc_frame();
    (void)fm1_input_note_edges();
    for (k = 0; k < 27u; k++) { if (key_black(k)) black |= (notes >> k & 1u) << bk++; else white |= (notes >> k & 1u) << w++; }
    if (!save && (fm1_in.buttons & 3u) == 2u) {         /* OCT+ held: help. What is touched meanwhile is explained and does nothing */
        const uint32_t w1 = white & ~white_was, b1 = black & ~black_was & ~latched_b, b = press & ~3u;
        if (!h_on) { h_on = 1; h_id = 0; h_ms = fm1_ms; }
        for (i = 0; i < 14u; i++) if (b >> i & 1u) h_id = (uint8_t)(H_OF_BTN + i);
        for (i = 0; i < 11u; i++) if (b1 >> i & 1u) h_id = (uint8_t)(H_OF_MOVE + i);
        if (w1) h_id = H_OF_KEY;
        for (i = 0; i < 7u; i++) { const int32_t t = pn_take(i, fm1_enc_take(i)); if (t) h_id = (uint8_t)(1u + i); hand |= (uint32_t)t; }
        latched |= w1; latched_b |= b1; press &= 3u;
        if (h_show()) oct_used = 1;                     /* (then letting go isn't a tap) */
    } else h_on = 0;
    latched_b &= black; black &= ~latched_b;
    const uint32_t bass = rn_page >= PG_BASS && rn_page <= PG_BSTEP;
    down = white & ~white_was; white_was = white;
    if (save) {                                         /* SAVE + a white key: what that slice starts with (your own break on a sampler) */
        if (rn_page == PG_SCENE) { for (i = 0; i < SC_N; i++) if (down >> i & 1u) sc_keep(i); }   /* (on SCENES: kept there) */
        else if (rn_page == PG_PERF) { for (i = 0; i < SC_N; i++) if (down >> (8u + i) & 1u) sc_keep(i); }   /* (its scenes, too) */
        else if (rn_page == PG_SONG) {}
        else for (i = 0; i < BRK_SLICES; i++) if (down >> i & 1u) { uint8_t *c = &RN.cls[RN.key_brk * BRK_SLICES + i]; *c = (uint8_t)((*c + 1u) % 3u); say(CLS_NAME[*c]); k = irq_save(); rinse_plan(&RN); irq_restore(k); }
        latched |= white;
    }
    latched &= white;                                   /* (held since SAVE: it doesn't sound when SAVE is let go) */
    white &= ~latched;
    if (rn_page == PG_SCENE) for (i = 0; i < SC_N; i++) if (down & white & 1u << i) sc_go(i);
    pf_keys(rn_page == PG_PERF ? white : 0u, rn_page == PG_PERF ? down & white : 0u);
    if (rn_page == PG_SONG) {
        for (i = 0; i < SC_N; i++) if (down & white & 1u << i) sg_key(i);
        if (press >> BTN_REC & 1u) sg_row_more(save);
    }
    hand_keys = bass || is_pad(rn_page) || rn_page == PG_SCENE || rn_page == PG_SONG || rn_page == PG_PERF ? 0u : white;
    if (bass && press >> BTN_REC & 1u) {                /* REC: the keys into the steps, from PLAY */
        if (bt_arm) { bt_arm = 0; bt_key_up(); say("REC OFF"); }
        else { bt_keep(); bt_arm = 1; say("REC"); bt_steps_on(); if (!RN.play) { RN.restart = 1; RN.play = 1; } }
    }
    if (!RN.play) bt_arm = 0;
    if (bass && (rn_page == PG_BSTEP || bt_arm))
        for (i = 0; i < 16u; i++) if (down & white & 1u << i) bt_key(i);
    if (!white) bt_key_up();
    bt_rest();
    RN.bk_shift = bk_oct;
    RN.bkeys = bass && (rn_page != PG_BSTEP || bt_arm) ? white : 0u;
    RN.pkeys = is_pad(rn_page) ? white : 0u;
    { uint32_t f = irq_save(); k = ctl_downs; ctl_downs = 0; irq_restore(f); }
    down = (black & ~black_was) | k; black_was = black; black |= ctl_moves;
    for (i = 0; i < 11u; i++) if (down >> i & 1u) say(MV_NAME[i]);
    if (down >> MV_THROW & 1u) RN.throw_next = 1;
    RN.h_stutter = black >> MV_STUTTER & 1u; RN.h_rev = black >> MV_REVERSE & 1u; RN.h_drop = black >> MV_DROP & 1u;
    RN.h_crunch = black >> MV_CRUNCH & 1u; RN.h_pitch = black >> MV_PITCH & 1u; RN.h_filter = black >> MV_FILTER & 1u;
    RN.h_space = black >> MV_SPACE & 1u; RN.h_half = black >> MV_HALF & 1u;
    if (down >> MV_MUTE_BRK & 1u) RN.mute_brk ^= 1u;
    if (down >> MV_MUTE_BASS & 1u) RN.mute_bass ^= 1u;
    {   /* OCT- held: FINE (a 32nd a click on STEP); tapped, or OCT+: the bass's keys an octave down, up. SAVE + OCT-: UNDO */
        static uint32_t was;
        const uint32_t now = fm1_in.buttons & 3u, up = was & ~now;
        fine = now & 1u;
        if (save && press & 1u) { if (rn_page == PG_SCENE) sc_undo(); else if (rn_page == PG_SONG) sg_undo(); else bt_undo(); oct_used = 1; }
        else if (save && press & 2u) { rn_look = (uint8_t)((rn_look + 1u) % (uint32_t)LOOKS); look_set(); say(LOOK_NAME[rn_day][rn_look]); }   /* SAVE + OCT+: the inks */
        else if (bass && was != 3u && !save) {
            if (up & 1u && !oct_used && bk_oct > -1) { bk_oct--; say(bk_oct ? "OCT -1" : "OCT 0"); }
            if (up & 2u && !oct_used && bk_oct < 1) { bk_oct++; say(bk_oct ? "OCT +1" : "OCT 0"); }
        }
        if (!now) oct_used = 0;
        was = now;
    }
    if (press >> BTN_PLAY & 1u) { if (!RN.play) { sg_from = rn_page == PG_SONG ? (uint8_t)sg_at : 0u; RN.restart = 1; rn_cpu_top = 0; } RN.play ^= 1u; }
#if MELODEE_USB_HOST
    if (save && press >> BTN_SEQ & 1u) { uh.want = !uh.want; press &= ~(1u << BTN_SEQ); }   /* SAVE + SEQ: USB HOST on or off */
#endif
    if (save && press >> BTN_GLO & 1u) { rn_day ^= 1u; look_set(); say(rn_day ? "DAY" : "NIGHT"); }   /* SAVE + GLO */
    if (save && press >> BTN_LFO & 1u) { rn_lights = (uint8_t)((rn_lights + 1u) % LIGHTS_N); say(LIGHT_SAID[rn_lights]); }   /* SAVE + LFO: LIGHTS  */
    for (i = 0; i < 9u && !save; i++)
        if (press >> PGB[i].btn & 1u) page_to(page_group() == i ? PGB[i].first + (rn_page - PGB[i].first + 1u) % PGB[i].n : (uint32_t)PGB[i].first + pg_last[i]);
    {
        const uint32_t g = page_group();
        int32_t t = pn_take(0, fm1_enc_take(0)), p = (int32_t)rn_page + t, a = PGB[g].first, z = a + PGB[g].n - 1;
        if (t) page_to((uint32_t)(p < a ? a : p > z ? z : p));   /* SELECT: this button's pages, no further */
        hand |= (uint32_t)t;
        t = pn_take(1, fm1_enc_take(1));                /* ALGORITHM: the next chop, the one before */
        hand |= (uint32_t)t;
        if (t) { RN.seed += (uint32_t)t; say(t > 0 ? "NEXT" : "LAST"); }
        t = pn_take(6, fm1_enc_take(6));                /* PRESETS: the scenes */
        hand |= (uint32_t)t;
        if (t) { if (sg_going()) sg_step(t); else sc_step(t); }
        for (i = 0; i < 4u; i++) {
            t = pn_take(2u + i, fm1_enc_take(2u + i));
            if (!t) continue;
            hand = 1;
            if (rn_page == PG_ABOUT) { ab_turn(i, t); continue; }   /* KNOB 1: the mark, the words, the manual's code */
            k = page_knob(i);
            c_mark = (uint8_t)(i + 1u); c_mark_ms = fm1_ms;
            if (k >= K_BT) { oct_used |= fine; bt_turn(k - K_BT, t, fine); continue; }
            if (k >= K_BLND && k <= K_FDIN) { if (k == K_BLND) pf_blend(t); else if (k < K_FDAT) mc_turn(k, t); else fd_turn(k, t); continue; }
            if (k >= K_SGROW && k < K_SONG) { sg_turn(k, t); continue; }
            if (k == K_CLR) { sc_clear_turn(t); continue; }
            if (k == K_LINE) { bt_line_turn(t); continue; }
            if (k == K_PHRS) { int32_t v = kn[k] + t; v = v < 0 ? 0 : v > 2 ? 2 : v; if (v > kn[k]) bt_phrase(PHR[kn[k]], PHR[v]); else if (bt_pos >= PHR[v] * BT_BAR) bt_pos = 0; kn[k] = (uint8_t)v; continue; }
            t += kn[k]; kn[k] = (uint8_t)(t < 0 ? 0 : t > KN[k].max ? KN[k].max : t);
        }
    }
    for (k = 0; k < K_SOUNDS; k++) if (ctl_knob[k]) { uint32_t v = ctl_knob[k] - 1u; ctl_knob[k] = 0; kn[k] = (uint8_t)((v * KN[k].max + 63u) / 127u); }
    mc_run(); fd_learn(save);
    kn_apply();
    fm1_led_key(BTN_PLAY, RN.play); fm1_led_key(BTN_REC, bt_arm); lights_glow(1);
    for (i = 0; i < 9u; i++) fm1_led_key(PGB[i].btn, rn_page >= PGB[i].first && rn_page < (uint32_t)PGB[i].first + PGB[i].n);
    for (k = 0, w = 0, bk = 0; k < 27u; k++) {          /* the slice sounding lit; a held move, a mute */
        int on;
        if (key_black(k)) { i = bk++; on = i == MV_THROW ? RN.throw_next : i == MV_MUTE_BRK ? RN.mute_brk : i == MV_MUTE_BASS ? RN.mute_bass : (int)(black >> i & 1u); }
        else if (rn_page == PG_SCENE || rn_page == PG_SONG) { i = w++; on = i < SC_N && (sc_q == i + 1u ? (int)(fm1_ms >> 7 & 1u) : sc_now == i + 1u); }   /* the scene playing; the one to come blinks */
        else if (rn_page == PG_PERF) { i = w++; on = i < 4u ? RN.solo == i + 1u : i < 8u ? (int)(RN.mute3 >> (i - 4u) & 1u) : sc_q == i - 7u ? (int)(fm1_ms >> 7 & 1u) : sc_now == i - 7u; }
        else { i = w++; on = RN.bkeys >> i & 1u || RN.pkeys >> i & 1u || (!bass && !is_pad(rn_page) && RN.head < BRK_ALL && RN.head % BRK_SLICES == i) || (rn_page == PG_BSTEP && RN.bt_note[bt_pos] && bt_key_note(i) == RN.bt_note[bt_pos]); }
        fm1_led_key(14u + k, on);
    }
    if (!boot_done && (hand || RN.play)) { boot_done = 1; dirty = drawn = 0; }
    if (dirty || !drawn || fm1_ms - drawn >= (boot_done ? 50u : 33u)) {     /* the top half, and the lower one the frame after: a moving line hardly breaks */
        if (!dirty) drawn = fm1_ms ? fm1_ms : 1u;
        gfx_frame(1); draw_half(dirty ? 120 : 0); gfx_frame(0);
        dirty ^= 1u;
    }
    while (fm1_ms - m < 15u) {}
}

#include "crow.c"
#include "midi_out.c"

/* ---- MIDI in, USB and TRS: the clock (24 a beat), Start, Stop. Notes on the bass's channel play the bass, on the pad's
 * hold its chord, on any other the slices (12 .. 27 or 36 .. 51). CC 20 up: the sound's knobs in the pages' order (CHOP
 * 20, ROLL 21 .. PDCK 47); CC 102 .. 110: the moves (THROW .. HALF), held from 64 up ---- */
static uint8_t in_pad[8], in_pad_n, in_bass;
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
    if (RN.play) mo_pulse();
    rinse_pulse(&RN);
}
static void in_note(uint32_t ch, uint32_t n, uint32_t v)
{
    uint32_t i;
    if (ch == kn[K_MP_BCH]) {
        if (v) { rinse_bass(&RN, (int)n, in_bass != 0); in_bass = (uint8_t)(n + 1u); }
        else if (in_bass == n + 1u) { in_bass = 0; rinse_bass_off(&RN); }
    } else if (ch == kn[K_MP_PCH]) {
        float f[8];
        for (i = 0; i < in_pad_n && in_pad[i] != n; i++) {}
        if (v && i == in_pad_n && in_pad_n < 8u) in_pad[in_pad_n++] = (uint8_t)n;
        else if (!v && i < in_pad_n) in_pad[i] = in_pad[--in_pad_n];
        for (i = 0; i < in_pad_n; i++) f[i] = (float)in_pad[i];
        if (in_pad_n) pad_chord(&RN.pad, f, (int)in_pad_n); else pad_off(&RN.pad);
    } else {
        i = n >= 36u ? n - 36u : n - 12u;               /* (below 12: past 15) */
        if (i < 16u) { if (v) midi_keys |= 1u << i; else midi_keys &= ~(1u << i); }
    }
}
static void rn_midi(void)
{
    uint32_t left = 64u;
    if (midi_in_overflow) { mi_r = mi_w; midi_keys = 0; in_bass = in_pad_n = 0; rinse_bass_off(&RN); RING_PUBLISH(); midi_in_overflow = 0; }
    while (mi_r != mi_w && left--) {
        uint32_t at = mi_r % MQ, pkt = midi_in_q[at], st = pkt >> 8 & 0xFFu, t = midi_in_time[at], src = midi_in_source[at];
        uint32_t d1 = pkt >> 16 & 0x7Fu, d2 = pkt >> 24 & 0x7Fu;
        if (midi_render_timed && (int32_t)(t - midi_render_time) > 0) break;    /* (a later block's) */
        mi_r++;
        if (st == 0xF8u) mf_pulse(t, src);
        else if (st == 0xFAu) { RN.sync = 1; mf.src = src; mf.last = t; RN.restart = 1; RN.play = 1; mo_n = 0; }
        else if (st == 0xFBu) RN.play = 1;
        else if (st == 0xFCu) RN.play = 0;
        else if ((st & 0xF0u) == 0xC0u) { if (d1 < SC_N) sc_pc = (uint8_t)(d1 + 1u); }   /* a program change: scenes 1 .. 8 */
        else if ((st & 0xE0u) == 0x80u) in_note(st & 15u, d1, st & 0x10u ? d2 : 0u);
        else if ((st & 0xF0u) == 0xB0u) {
            if (d1 == 123u || d1 == 120u) { midi_keys = 0; in_bass = in_pad_n = 0; rinse_bass_off(&RN); if (!RN.play) pad_off(&RN.pad); }
            else if (fd_cc(d1, d2)) {}                  /* (a FADERS link comes first) */
            else if (d1 >= 20u && d1 < 64u) ctl_set(d1 - 19u, d2);              /* (64 is a sustain pedal: the knobs past it go on from 70) */
            else if (d1 >= 70u && d1 < 26u + K_SOUNDS) ctl_set(d1 - 25u, d2);
            else if (d1 >= 102u && d1 < 111u) ctl_set(K_SOUNDS + 1u + d1 - 102u, d2);
        }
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
        mo_clock();
        cx.root = (int16_t)(rinse_note(&RN, RN.root, 0) + 1);
        rinse_block(&RN, rn_L, rn_R);
        mo_block();
        cw_tick();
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
static int sc_erase(uint32_t off)                       /* as Tessera's st_erase: the sound stops for the erase (0.05 - 0.3 s) */
{
    uint32_t took, f;
    int rc;
    if (off != SC_AT) return -8;
    f = irq_save();
    audio_silence();
    fm1__led_lines(0);
    rc = FL_FAR(fl_erase4k_ram)(off, &took);
    irq_restore(f);
    return rc;
}
static int sc_prog(uint32_t off, const void *src, uint32_t n) { return FL_IN(off, n, SC_AT, SC_AT + SC_LEN) ? fl_write(off, src, n) : -8; }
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
