/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Theo Dainis
 * Rinse: the REWIND, a DJ's pull-up. Held, the record spins back, faster and faster and higher, the slices going by in reverse; the bass, the
 * pad and the drums are out. Let go: a beat of nothing, then the scene again from its first step, with the chop it came in with.
 * Following a MIDI clock it is back at the top of one of that clock's bars, a beat away at the least, so nothing it plays with is left behind.
 * The pattern stands still meanwhile: play stays 1, and rn_clock comes here instead. */
#ifndef RN_COLD
#define RN_COLD __attribute__((noinline))               /* from the flash, not RAM: the RAM the audio's code takes is taken from the breaks (rinse_ui.c rn_have) */
#endif
enum { RW_KEY = 62 };                                   /* the spinning record's voice */
#define RW_LEAST 0.35f                                  /* a tap still spins this long, seconds */
enum { RW_NO, RW_SPIN, RW_SILENT };

static RN_COLD void rw_begin(Rinse *r)
{
    uint32_t i;
    r->rw = RW_SPIN; r->rw_t = 0.0f; r->rw_slice = r->head < BRK_ALL ? r->head : r->pat_now;
    r->rw_pos = r->step % 8u * rn_pulses(r) + r->pulse;  /* (where the clock followed is in its bar; halftime's has two of them) */
    for (i = 0; i < RN_VOICES; i++) if (r->v[i].on) r->v[i].denv = FADE_OUT;
    r->tn_len = r->bd_len = 0; r->hits = 0; r->hush = 1; r->dropped = 0; r->fl_left = 0; r->fl_span = 0.0f;
    ev_slice_off(); rinse_bass_off(r); pad_off(&r->pad);
    r->rw_next = 1; r->rw_going = 0;
}
static RN_COLD void rw_top(Rinse *r)                     /* from the top: the first step is the next one */
{
    if (r->rw_seed_on) { r->seed = r->rw_seed; rinse_plan(r); }
    r->rw = RW_NO; r->rw_again = 1; r->hush = 0; r->head = 255;
    r->bars = 0; r->step = RN_STEPS - 1u; r->bt_at = -1; r->bt_skip = 0; r->kit.at = -1;
}
static RN_COLD void rw_clock(Rinse *r)                   /* the clock's part of a block, while it is on */
{
    r->rw_t += (float)RN_BLOCK / (float)RN_SR;
    if (r->rw == RW_SPIN) {
        const float x = r->rw_t < 1.6f ? r->rw_t * (1.0f / 1.6f) : 1.0f, w = 0.7f + 4.3f * x * x;   /* the hand takes hold, then it flies */
        const uint32_t rate = (uint32_t)((float)rn_rate(r) * w);
        uint32_t i, on = 0;
        if (!r->h_rew && !r->rd_rew && r->rw_t >= RW_LEAST) { rn_fade(r, RW_KEY); r->rw = RW_SILENT; r->rw_t = 0.0f; r->rw_wait = 24u; r->head = 255; return; }
        for (i = 0; i < RN_VOICES; i++) {
            RnVoice *v = &r->v[i];
            if (!v->on || v->key != RW_KEY || v->denv < 0.0f) continue;
            v->rate = rate; on = 1;
            if (v->at + (int32_t)((96u + 2u * RN_BLOCK) * (rate >> 4) >> 12) >= BRK_SLICE) r->rw_next = 1;     /* (its start is as near as a fade: the slice before it) */
        }
        if (r->rw_next || !on) {
            if (r->rw_going) r->rw_slice = r->rw_slice % BRK_SLICES ? r->rw_slice - 1u : r->rw_slice + BRK_SLICES - 1u;
            r->rw_next = 0; r->rw_going = 1;
            rn_start(r, r->rw_slice, rate, 1, RW_KEY, 0, 0.8f);
        }
        r->head = (uint8_t)r->rw_slice; r->head_rev = 1; r->head_roll = 0;
    } else if (!r->sync && r->rw_t * (float)RN_SR * 256.0f >= (float)r->f16 * 4.0f) {      /* a beat of nothing, then all of it */
        const uint32_t len = rn_len(r);
        rw_top(r);
        r->q8 = len;                                    /* (the block after this one: mo_clock, before it, starts the clocks with it) */
        r->pulse = 23u;
    }
}
static RN_COLD int rw_pulse(Rinse *r)                    /* a pulse of the clock followed: 1, the bar's top, and off it goes */
{
    r->rw_pos++;
    if (r->rw != RW_SILENT) return 0;
    if (r->rw_wait) r->rw_wait--;
    if (r->rw_wait || r->rw_pos % 96u) return 0;
    rw_top(r);
    return 1;
}
