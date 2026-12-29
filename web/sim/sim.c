/* SPDX-License-Identifier: GPL-3.0-only
 * Rinse in the browser: the whole firmware (app/app.c with the platform's files), as tests/app_host.py puts it together
 * for the PC, built to WebAssembly by web/sim/build.sh. The names of the exports are Tessera's web/sim/sim.c's. Audio
 * time drives the clock: a UI frame each 16 ms of rendered sound. One core, no USB, no CPU budget. */
#define EXPORT __attribute__((used, visibility("default")))

/* the flash chip, behind the driver's own range checks (app_host.py: sim_erase / sim_prog / sim_read) */
static uint8_t nor[0x100000];
static uint32_t nor_writes;
uint32_t sim_room = 0x40000u;
int sim_erase(uint32_t off) { if (off + 4096u > sizeof nor) return 1; memset(nor + off, 0xFF, 4096); nor_writes++; return 0; }
int sim_prog(uint32_t off, const uint8_t *p, uint32_t n)
{
    if (off + n > sizeof nor) return 1;
    while (n--) nor[off++] &= *p++;
    nor_writes++;
    return 0;
}
int sim_read(uint32_t off, uint8_t *p, uint32_t n) { if (off + n > sizeof nor) return 1; memcpy(p, nor + off, n); return 0; }

/* the screen: 240 x 240 RGB565 in the panel's byte order, as the strips are sent */
static uint16_t screen[240 * 240];
static uint32_t screen_draws;
void sim_blit(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const uint16_t *p)
{
    uint32_t r, c;
    for (r = 0; r < h && y + r < 240u; r++)
        for (c = 0; c < w && x + c < 240u; c++) screen[(y + r) * 240u + x + c] = p[r * w + c];
    screen_draws++;
}

EXPORT uint16_t *web_screen(void) { return screen; }
EXPORT uint32_t web_screen_draws(void) { return screen_draws; }
EXPORT uint32_t web_now_ms(void) { return fm1_ms; }
EXPORT uint32_t web_playing(void) { return RN.play; }
EXPORT uint32_t web_sample_rate(void) { return 44100u; }

/* the sound: whole blocks into a little store, handed out as the page asks (128 frames a render quantum) */
static float out_l[1024], out_r[1024], fifo_l[RN_BLOCK], fifo_r[RN_BLOCK];
static uint32_t fifo_n, frames_ms_q;                     /* frames_ms_q: rendered frames not yet a whole ms */
static uint32_t audio_ms;
EXPORT float *web_out_l(void) { return out_l; }
EXPORT float *web_out_r(void) { return out_r; }
static void block(void)
{
    static int32_t o[2 * RN_BLOCK];
    uint32_t i;
    while ((int32_t)(audio_ms - fm1_ms) >= 0) {         /* the UI's frames, due by now (each moves fm1_ms 16 ms) */
        uint32_t was = fm1_ms;
        app_frame(fm1_ms);
        if (fm1_ms == was) fm1_ms += 16u;
    }
    app_audio_block(o, RN_BLOCK, 0);
    for (i = 0; i < RN_BLOCK; i++) { fifo_l[i] = (float)o[2u * i] * (1.0f / 32768.0f); fifo_r[i] = (float)o[2u * i + 1u] * (1.0f / 32768.0f); }
    fifo_n = RN_BLOCK;
    frames_ms_q += RN_BLOCK * 1000u;
    audio_ms += frames_ms_q / 44100u;
    frames_ms_q %= 44100u;
}
EXPORT void web_render(uint32_t n)
{
    uint32_t i;
    if (n > 1024u) n = 1024u;
    for (i = 0; i < n; i++) {
        if (!fifo_n) block();
        out_l[i] = fifo_l[RN_BLOCK - fifo_n];
        out_r[i] = fifo_r[RN_BLOCK - fifo_n];
        fifo_n--;
    }
}

/* the break editor's: a break of your own (dsp/rinse.h RinseBreak), written into this buffer by the page, then used */
static RinseBreak web_brk, web_mine[BREAKS];
EXPORT uint8_t *web_break_buf(void) { return (uint8_t *)&web_brk; }
EXPORT uint32_t web_break_size(void) { return (uint32_t)sizeof web_brk; }
EXPORT uint32_t web_break_use(uint32_t n)               /* n: 0 A, 1 B, 2 C */
{
    if (n >= BREAKS || memcmp(web_brk.magic, "RINSE BREAK v1", 15)) return 0;
    web_mine[n] = web_brk;
    app_break_set(n, &web_mine[n]);
    return 1;
}
EXPORT void web_break_builtin(uint32_t n) { if (n < BREAKS) app_break_set(n, 0); }

EXPORT void web_boot(void)
{
    memset(nor, 0xFF, sizeof nor);
    fm1_ms = 1000u;
    audio_ms = 1000u;
    app_boot_settings();
    app_boot_storage();
    app_boot_state();
}

/* input, by the printed labels (Tessera's panel.c: FX SEL ENV LFO EDIT GLO HOME SAVE ARP SEQ PLAY REC OCT- OCT+) and
 * the matrix ids Reel reads (panel.c's PANEL_DEFAULT); keys bit k = key k (F3 .. G5); encoders by role
 * (SELECT ALGORITHM PRESETS KNOB 1..4) to their matrix encoders */
static const uint8_t BTN_ID[14] = {2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 0, 1};
static const uint8_t ENC_ID[7] = {0, 1, 6, 2, 3, 4, 5};
EXPORT void web_buttons(uint32_t labels)
{
    uint32_t b, m = 0, was = fm1_in.buttons;
    for (b = 0; b < 14u; b++) if ((labels >> b) & 1u) m |= 1u << BTN_ID[b];
    fm1_in.buttons = m;
    fm1_in.pressed |= m & ~was;
    fm1_in.released |= was & ~m;
}
EXPORT void web_keys(uint32_t mask)
{
    uint32_t was = fm1_in.notes;
    fm1_in.notes = mask;
    fm1_in.notes_pressed |= mask & ~was;
}
EXPORT void web_enc(uint32_t role, int32_t n)
{
    if (role < 7u) fm1_in.enc_steps[ENC_ID[role]] = (int16_t)(fm1_in.enc_steps[ENC_ID[role]] + n);
}
EXPORT void web_master(uint32_t v) { app_master(v > 1023u ? 1024u : v); }
/* a channel message from Web MIDI, as a USB-MIDI packet arrives: 0 = the queue was full */
EXPORT uint32_t web_midi(uint32_t status, uint32_t d1, uint32_t d2)
{
    uint32_t cin = status >= 0xF0u ? 0xFu : status >> 4;
    return (uint32_t)midi_enqueue(cin | (status & 0xFFu) << 8 | (d1 & 0x7Fu) << 16 | (d2 & 0x7Fu) << 24, 1u);
}

/* the LEDs: bit b = the button labelled b, keys bit k (Tessera's tess_core.c, from the same matrix) */
static uint32_t led_on(const uint8_t *l, uint32_t id)
{
    uint32_t c, r;
    for (c = 0; c < sizeof fm1_led; c++)
        for (r = 1; r < 5u; r++)
            if (FM1_KEYMAP[r][c] == (int8_t)id) return (l[c] >> r) & 1u;
    return 0;
}
static uint32_t led_btns(const uint8_t *l)
{
    uint32_t b, m = 0;
    for (b = 0; b < 14u; b++) m |= led_on(l, BTN_ID[b]) << b;
    return m;
}
static uint32_t led_keys(const uint8_t *l)
{
    uint32_t k, m = 0;
    for (k = 0; k < 27u; k++) m |= led_on(l, 14u + k) << k;
    return m;
}
EXPORT uint32_t web_lit_buttons(void) { return led_btns(fm1_led); }
EXPORT uint32_t web_lit_keys(void) { return led_keys(fm1_led); }
EXPORT uint32_t web_dim_buttons(void) { return fm1_led_dim_mask[0] == 255u ? 0u : led_btns(fm1_led_dim[0]) & ~led_btns(fm1_led); }   /* (LIGHTS; its levels all drawn alike) */
EXPORT uint32_t web_dim_keys(void) { return fm1_led_dim_mask[0] == 255u ? 0u : led_keys(fm1_led_dim[0]) & ~led_keys(fm1_led); }
EXPORT uint32_t web_dim_level(void) { return 0; }
