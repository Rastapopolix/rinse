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

static void bk_byte(uint8_t b);                          /* the backup (backup.c) */
static void sb_byte(uint8_t b);                          /* a break sent from the editor (send.c) */
static void app_sysex_byte(uint8_t b) { bk_byte(b); sb_byte(b); }
static int app_sysex_short(const uint8_t *m, uint32_t n) { (void)m; (void)n; return 0; }

static void hexs(char *b, uint32_t v)                  /* v as 8 hex digits (the platform's crash screen) */
{
    uint32_t i;
    for (i = 0; i < 8u; i++)
        b[i] = "0123456789ABCDEF"[(v >> (28u - 4u * i)) & 15u];
    b[8] = 0;
}

static void scr_wake_now(void);                         /* device.c: the crash screen wakes a dark one */

/* the crash screen's line: where it happened (Tessera names its page) */
static void crash_where(char *b, uint32_t audio, uint32_t stage, uint32_t page, uint32_t ms)
{
    (void)stage; (void)page; (void)ms;
    str_cpy(b, audio ? "IN AUDIO" : "MAIN LOOP", 10);
}

/* ---- the engine and the instrument: rinse_ui.c (dsp/, the knobs, keys, screen, MIDI and the audio block), which
 * Andamento runs too. What it takes from here: the hot code in the RAM, the arena for the breaks, the lights ---- */

#define RN_HOT __attribute__((noinline, section(".audio_text"), aligned(16)))
#define RN_EVENTS 1
#define SW_DEVICE 1                                     /* (dsp.h: Soft Wax's pad, its hot parts from RAM) */
#define SW_HOT RN_HOT

extern uint8_t _resource_start[], _resource_end[];     /* the audio working arena (app.ld): the breaks */
#define RN_FM1 1                                        /* (settings.c: the FM-1's own rows) */
static void lights_glow(uint32_t on);
/* ---- the screen off after a while, the battery: the family's device.c, the same file in every panel firmware. Its lights, knobs and clock are not used here ---- */
static uint8_t rn_dark; static void rn_power(int l);
#define DEV_DARK (RN_ARMED() ? 0u : rn_dark)              /* (never while REC is on: the touch that ends it must count) */
static int RN_ARMED(void);
#define DEV_LIGHTS 2
#define DEV_POWER(l) rn_power(l)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#define dev_t dev_touch_                               /* (sys/types.h has a dev_t too: the PC tests) */
#include "device.c"
#undef dev_t
#pragma GCC diagnostic pop
static uint8_t ui_shut;                                 /* the screen is dark or waking: nothing is drawn, and the panel says nothing; all the rest goes on */
#define UI_BTNS (ui_shut ? 0u : fm1_in.buttons)
#define UI_NOTES (ui_shut ? 0u : fm1_in.notes)
#define UI_DARK() (ui_shut = (uint8_t)dev_frame())
#define UI_SHOWN() dev_shown()
#define RN_KEEP 1                                       /* breaks kept in the flash (keep.c) */
#include "rinse_ui.c"

/* ---- the platform's hooks: boot ---- */

#define RN_BG RGB(0, 0, 0)
#define RN_INK RGB(0xFF, 0xD0, 0x20)                    /* (MOSAIC's yellow: screen.c has the rest) */
static void app_boot_settings(void) { ux.bg = RN_BG; ux.theme = ux.text = ux.ink = RN_INK; }
static void app_boot_clock(uint32_t mhz) { (void)mhz; }
static void app_boot_splash(void) { lcd_fill(0, 0, 240, 240, RN_BG); }
static void app_boot_cores(void) {}
static void app_boot_start(void) {}
static void app_boot_shown(void) {}
static void app_loop_start(uint32_t ms) { (void)ms; }
static void app_usb_retried(uint32_t ms) { (void)ms; }
#if MELODEE_USB_AUDIO
static void app_usb_audio_switched(void) {}
#endif
static void app_master(uint32_t k10) { rn_master = k10; pn.master = (uint16_t)k10; }
static uint32_t app_uboot_buttons(void) { return 3u; }          /* OCT- and OCT+ (their raw bits) */
static void app_uboot_countdown(uint32_t left) { (void)left; }
static void app_uboot_screen(const char *what, uint32_t wake)
{
    (void)wake;
    lcd_fill(0, 0, 240, 240, RN_BG);
    draw_text_box(0, 110, 240, &AF_M, what, RN_INK, 1);
}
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
#if MELODEE_USB_HOST
static void app_usb_host(void)                          /* after uh_task: what the port found */
{
    if (!uh.msg) return;
    say(uh.msg == UH_MSG_ON ? "HOST ON" : uh.msg == UH_MSG_OFF ? "NO HOST" : uh.msg == UH_MSG_MIDI ? "MIDI OK" :
        uh.msg == UH_MSG_NOMIDI ? "NO MIDI" : uh.msg == UH_MSG_LOW ? "LOW SPD" : "LOST");
    uh.msg = 0;
}
#endif
static void bk_loop(void);
static void sb_loop(void);
static void app_service(uint32_t ms) { (void)ms; bk_loop(); sb_loop(); }
static void app_service_after(uint32_t ms) { (void)ms; }
static void app_quiet(void) { RN.play = 0; RN.keys = 0; }
static void app_redraw(void) { gfx_forget(); }

static void app_audio_half(void) {}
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
/* the backup of the scenes, the song and the FM-1's own: F0 7D 'R' 'N' */
#define BK_1 'R'
#define BK_2 'N'
#define BK_AT SC_AT
#define BK_LEN SC_LEN
#define BK_MAGIC SC_MAGIC
#define BK_CRC 8u
#define BK_BUSY() (RN.play != 0)
#define BK_ALIEN() (sc_there == SC_OTHERS)
static int bk_put(const uint8_t *im) { memcpy(sc_im, im, SC_LEN); return sc_put(); }   /* (refused: the FM-1 may have neither, as at any save) */
#define BK_PUT(im) bk_put(im)
#define BK_LOAD() sc_boot()
#include "backup.c"
#include "ota.c"
#include "ota_hw.c"
#include "keep.c"
#include "send.c"                                       /* (after ota.c: its CRC-16) */

static void app_boot_storage(void)                      /* as Tessera: writes only on the 1 MiB parts the FM-1 ships with */
{
    uint32_t f = irq_save(), jid = FL_FAR(fl_jedec_ram)();
    flash_ok = jid == 0x856014u || jid == 0xB36014u;
    irq_restore(f);
    if (flash_ok) ota_boot_cleanup();
}
static int app_flash_ok(void) { return flash_ok; }

#include "main.c"