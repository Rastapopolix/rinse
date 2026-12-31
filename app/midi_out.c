/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis (after Soft Wax's MIDI OUT) */
/* MIDI OUT, over USB: to the computer, or with USB HOST on to up to four devices (a USB-to-DIN cable is one). The
 * clock at Rinse's tempo, Start and Stop; the slices as notes, the bass and the pad, each to its own device and channel.
 * SLICES' MAP: OCTA = notes 12 .. 27, the Octatrack's slices 1 .. 16 (OS 1.40 on: AUDIO NOTE IN on MAP/TRACK or FOLLOW
 * TM, the track's map on SLICES); PADS = 36 .. 51, as pad controllers and most samplers. All from the audio block, as
 * the platform's midi_out_event wants; also tells crow (crow.c). */
static uint32_t mo_bits(uint32_t dev)                   /* 0 all, 1 .. 4: DEV 1 .. 4, as the host's cable bits */
{
#if MELODEE_USB_HOST
    if (uh.on && dev) return 1u << ((dev - 1u) & 3u);
#endif
    (void)dev;
    return 0u;
}
static void mo_send(uint32_t to, uint32_t st, uint32_t d1, uint32_t d2)
{
    mon_midi(&mon_mout, st, d1, d2);
    midi_out_event((st >> 4) | (to & 15u) << 4 | st << 8 | (d1 & 127u) << 16 | (d2 & 127u) << 24);
}
static void mo_rt(uint32_t b) { mon_midi(&mon_mout, b, 0, 0); midi_out_event(0x0Fu | b << 8); }
typedef struct { uint8_t n, ch, to; } MoNote;           /* a note sounding out there: + 1 (0 none), where it went */
static MoNote mo_sl, mo_bs;
static int32_t mo_bs_left;
static uint8_t mo_pn[PAD_NOTES], mo_pn_n, mo_pn_ch, mo_pn_to;
static uint32_t mo_acc, mo_n;                           /* the clock's phase; pulses since PLAY */
static uint8_t mo_run;                                  /* Start sent, no Stop since */
static uint8_t mo_was, mo_rw;
static void mo_off(MoNote *m) { if (m->n) mo_send(m->to, 0x80u | m->ch, m->n - 1u, 0); m->n = 0; }
static void mo_on(MoNote *m, uint32_t part, uint32_t ch, uint32_t note, float vel)
{
    mo_off(m);
    if (!mp_out(part) || note > 127u) return;
    m->n = (uint8_t)(note + 1u); m->ch = (uint8_t)(ch & 15u); m->to = (uint8_t)mo_bits(mp_dev(part));
    mo_send(m->to, 0x90u | m->ch, note, (uint32_t)(vel * 127.0f));
}
/* the engine's events (rinse.c) */
static void ev_slice(uint32_t slice, float vel)
{
    mo_on(&mo_sl, kn[K_MP_SLICE], kn[K_MO_SCH], kn[K_MO_MAP] ? 36u + slice : 12u + slice % BRK_SLICES, vel);   /* (PADS: B goes on from 52, C from 68; an Octatrack has the sixteen) */
    cw_slice(RN.cls[slice]);
}
static void ev_slice_off(void) { mo_off(&mo_sl); }
static void ev_bass(int note, float vel)
{
    mo_on(&mo_bs, kn[K_MP_BASS], kn[K_MP_BCH], (uint32_t)note, vel);
    mo_bs_left = (int32_t)((float)RN_SR * (kn[K_BSND] == BS_REESE ? 1.7f * RB_DECAY(kn[K_DECAY]) : 0.12f * fm_exp2f((float)kn[K_DECAY] * 0.27f)));   /* (off about when it has faded) */
    cw_bass(note, vel);
}
static void ev_bass_off(void) { mo_off(&mo_bs); }
/* the DRUMS: a lane each hit. GM n: one channel, General MIDI's notes; else a channel each, all on NOTE (AUTO: 36 plays a
 * Rytm's track as it is, 60 most others') */
static MoNote mo_kt[3];
static int32_t mo_kt_left[3];
static uint32_t mo_lane_note(void)
{
    if (kn[K_LN_NOTE] < LN_AUTO) return kn[K_LN_NOTE];
#if MELODEE_USB_HOST
    {
        const uint32_t dev = mp_dev(kn[K_MP_KIT]), s = dev ? uh_port_slot(dev - 1u) : UH_DEVS;
        uint32_t i;
        if (uh.on && s < UH_DEVS) for (i = 0; uh_d[s].name[i]; i++) if ((uh_d[s].name[i] | 32) == 'r' && (uh_d[s].name[i + 1u] | 32) == 'y' && (uh_d[s].name[i + 2u] | 32) == 't') return 36u;
    }
#endif
    return 60u;
}
static void ev_drum(uint32_t lane, float vel)
{
    static const uint8_t GM[3] = {36, 38, 42};
    const uint32_t m = kn[K_LN_MODE];
    if (!mp_out(kn[K_MP_KIT])) { mo_off(&mo_kt[lane]); return; }
    mo_on(&mo_kt[lane], kn[K_MP_KIT], m < LN_ROW ? m : m >= LN_OWN ? kn[K_LN_KCH + lane] : m - LN_ROW + lane, m < LN_ROW ? GM[lane] : mo_lane_note(), vel > 1.0f ? 1.0f : vel);
    mo_kt_left[lane] = RN_SR / 20;                      /* (50 ms) */
}
static void mo_pulse(void) { cw_pulse(mo_n); mo_n++; }  /* a pulse of the clock followed, or of Rinse's own */
static void mo_clock(void)                              /* before the engine's block: pulses due, Start, Stop */
{
    const uint32_t f = RN.f16;
    if (RN.play && !mo_was) {
        if (!RN.sync) mo_n = 0;                         /* (followed: Start did, before this block's pulses) */
        mo_acc = f;                                     /* a pulse on the first beat */
        if (kn[K_MO_CLOCK] && !RN.sync) { mo_rt(0xFAu); mo_run = 1; }
    } else if (!RN.play && mo_was) mo_off(&mo_sl);
    if (RN.play && mo_was && mo_rw && !RN.rw && !RN.sync) {      /* a REWIND is over: what follows Rinse goes from the top with it */
        mo_n = 0; mo_acc = f;
        if (kn[K_MO_CLOCK]) { mo_rt(0xFAu); mo_run = 1; }
    }
    mo_rw = RN.rw;
    if (mo_run && (!RN.play || RN.rw || !kn[K_MO_CLOCK] || RN.sync)) { mo_rt(0xFCu); mo_run = 0; }
    mo_was = RN.play;
    if (RN.sync) return;                                /* (following: none of its own goes out; mf_pulse counts) */
    while (mo_acc >= f) {
        mo_acc -= f;
        if (kn[K_MO_CLOCK]) mo_rt(0xF8u);
        if (RN.play && !RN.rw) mo_pulse();
    }
    mo_acc += RN_BLOCK * 256u * 6u;
}
static void mo_block(void)                              /* after it: the bass's end; the pad's chord held as notes */
{
    uint8_t want[PAD_NOTES];
    uint32_t n = 0, i, j, pv = kn[K_MP_PAD], ch = kn[K_MP_PCH] & 15u, to = mo_bits(mp_dev(pv));
    if (mo_bs.n && (mo_bs_left -= RN_BLOCK) <= 0) mo_off(&mo_bs);
    for (i = 0; i < 3u; i++) if (mo_kt[i].n && (mo_kt_left[i] -= RN_BLOCK) <= 0) mo_off(&mo_kt[i]);
    if (!mo_pn_n && !mp_out(pv)) return;
    if (mp_out(pv) && RN.pad.keep > 0 && !RN.dropped)
        for (i = 0; i < (uint32_t)RN.pad.nwant && i < (uint32_t)RN.pad.max && i < PAD_NOTES; i++) {
            const float at = RN.pad.want[i] + RN.pad.shift + 0.5f;
            const uint8_t x = at < 0.0f || at >= 128.0f ? 128u : (uint8_t)at;
            if (!pad_open(&RN.pad, RN.pad.want[i])) continue;
            for (j = 0; j < n && want[j] != x; j++) {}
            if (j == n && x < 128u) want[n++] = x;
        }
    if (ch != mo_pn_ch || to != mo_pn_to) { for (i = 0; i < mo_pn_n; i++) mo_send(mo_pn_to, 0x80u | mo_pn_ch, mo_pn[i], 0); mo_pn_n = 0; mo_pn_ch = (uint8_t)ch; mo_pn_to = (uint8_t)to; }
    for (i = 0; i < mo_pn_n;) {
        for (j = 0; j < n && want[j] != mo_pn[i]; j++) {}
        if (j < n) { i++; continue; }
        mo_send(mo_pn_to, 0x80u | mo_pn_ch, mo_pn[i], 0);
        mo_pn[i] = mo_pn[--mo_pn_n];
    }
    for (j = 0; j < n; j++) {
        for (i = 0; i < mo_pn_n && mo_pn[i] != want[j]; i++) {}
        if (i < mo_pn_n) continue;
        mo_send(mo_pn_to, 0x90u | mo_pn_ch, want[j], 90u);
        mo_pn[mo_pn_n++] = want[j];
    }
}
