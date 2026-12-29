#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The three built-in breaks, A, B and C: two bars of drums each, programmed here from nothing (no recording, no
sample), so they can ship. A, at 136 BPM: a loose drummer in a small room. B, at 160: tight and bright, shuffled ghosts,
open hats, dry. C, at 90: slow and heavy, a big room, few hats. Writes dsp/break_data.h: each break twice, 8-bit mu-law
and 4-bit IMA ADPCM, at 22.05 kHz.

  python3 tools/make_break.py [--wav build]      (numpy, scipy)

16 slices of an eighth note, 4,864 samples each. ADPCM is in blocks of 256 bytes (4 of header, 504 samples) as a break
in flash would be, so that any slice can be reached. BRK_CLASS: what a slice starts with (0 kick, 1 snare, 2 hat or
ghost), which the chopper swaps like for like."""
import sys
import wave
from pathlib import Path

import numpy as np
from scipy.signal import butter, lfilter, resample_poly

SR, SL, NS = 44100, 9728, 16              # (made at 44.1 kHz: a slice is 9728, at 22.05 kHz 4864)
N = SL * NS
S16 = SL / 2
rng = out = room = None                   # (begin: each break's own)


def begin(seed):
    global rng, out, room
    rng, out, room = np.random.default_rng(seed), np.zeros(N), np.zeros(N)


def filt(x, f, kind, order=2):
    b, a = butter(order, np.array(f) / (SR / 2), kind)
    return lfilter(b, a, x)


def put(x, at16, gain, late=0.0, send=0.3):
    at = int(at16 * S16 + late * SR / 1000)
    idx = (at + np.arange(len(x))) % N        # (tails go round: it loops)
    np.add.at(out, idx, x * gain)
    np.add.at(room, idx, x * gain * send)


def kick(v):
    t = np.arange(int(.30 * SR)) / SR
    f = 58 + 95 * np.exp(-t / .016) + 24 * np.exp(-t / .07)
    x = np.sin(2 * np.pi * np.cumsum(f) / SR) * np.exp(-t / .085)
    x += .35 * filt(rng.standard_normal(len(t)), [900, 4200], "band") * np.exp(-t / .006)
    return np.tanh(1.7 * x) * (.75 + .25 * v)


def snare(v):
    t = np.arange(int(.26 * SR)) / SR
    tone = np.sin(2 * np.pi * np.cumsum(196 + 60 * np.exp(-t / .012)) / SR) * np.exp(-t / .055)
    tone += .6 * np.sin(2 * np.pi * 331 * t + .4) * np.exp(-t / .038)
    wires = filt(rng.standard_normal(len(t)), [1500, 8800], "band") * np.exp(-t / (.05 + .045 * v))
    crack = filt(rng.standard_normal(len(t)), 3000, "high") * np.exp(-t / .004)
    return np.tanh(1.5 * (.7 * tone + 1.15 * wires + .7 * v * crack))


def ride(v, long=.11):
    t = np.arange(int(min(.5, long * 5) * SR)) / SR
    x = sum(np.sin(2 * np.pi * f * t + p) for f, p in ((3170, 0), (4231, 1), (5387, 2), (6719, .5), (7993, 3), (9241, 1.4))) / 6
    x = x * .5 + .8 * filt(rng.standard_normal(len(t)), 6200, "high")
    return x * np.exp(-t / long) * (.6 + .4 * v)


def finish(decay, wet_gain, band, top, squash, drive, peak=.97):
    """a room, then the desk and the vinyl: warm, squashed, the top rolled off -> 16 bits at 22.05 kHz"""
    ir_t = np.arange(int(decay[0] * SR)) / SR
    ir = filt(rng.standard_normal(len(ir_t)), band, "band") * np.exp(-ir_t / decay[1])
    ir[:int(.007 * SR)] = 0
    wet = np.real(np.fft.ifft(np.fft.fft(room) * np.fft.fft(ir, N)))
    three = np.tile(out + wet_gain * wet, 3)  # (the filters and the compressor run round the loop, so its ends meet)
    three = filt(filt(three, 38, "high"), top, "low", 3)
    env = np.sqrt(lfilter([1 - np.exp(-1 / (.012 * SR))], [1, -np.exp(-1 / (.012 * SR))], three ** 2)) + 1e-6
    three = np.tanh(1.25 * three * np.minimum(1, (.16 / env)) ** squash * drive)
    half = resample_poly(three, 1, 2)
    x = half[L:2 * L]
    x = x / np.max(np.abs(x)) * peak
    return x, np.round(x * 32767).astype(int)


L = N // 2


# (16th, how hard, late in ms): a drummer's push and drag, the ghosts well under the backbeat
def break_a():
    begin(1994)
    for a, v, l in ((0, 1, 0), (3, .62, 4), (10, .92, 2), (16, 1, 0), (18, .7, 5), (26, .85, 1), (29, .6, 4)):
        put(kick(v), a, .95 * v, l, .12)
    for a, v, l in ((4, 1, 3), (12, .96, 4), (20, 1, 2), (28, .97, 4), (31, .5, 5)):
        put(snare(v), a, .85 * v, l, .4)
    for a, v, l in ((7, .26, 7), (9, .32, 5), (15, .22, 8), (22, .2, 6), (23, .34, 7), (25, .28, 5)):
        put(snare(v), a, .85 * v, l, .4)
    for i in range(16):
        v = (.95, .62)[i % 2] * rng.uniform(.88, 1.05)
        put(ride(v, .30 if i == 15 else .085), 2 * i, .30 * v, rng.uniform(0, 3), .35)
    return finish((.32, .075), .10, [260, 5200], 9000, .45, 1.35)


def shift(x, r):                          # a voice tuned: read r times as fast
    at = np.arange(0, len(x) - 1, r)
    return np.interp(at, np.arange(len(x)), x)


def break_b():
    begin(1995)
    for a, v, l in ((0, 1, 0), (2, .8, 1), (10, .9, 0), (16, 1, 0), (19, .75, 2), (22, .7, 1), (26, .95, 0)):
        put(shift(kick(v), 1.22), a, .9 * v, l, .05)
    for a, v, l in ((4, 1, 0), (12, 1, 1), (20, 1, 0), (28, .95, 1)):
        put(shift(snare(v), 1.32), a, .95 * v, l, .15)
    for a, v, l in ((7, .4, 3), (9, .3, 4), (14, .34, 3), (15, .45, 3), (23, .42, 3), (25, .3, 4), (30, .5, 2), (31, .62, 2)):
        put(shift(snare(v), 1.45), a, .8 * v, l, .15)
    for i in range(32):
        v = (1, .4, .75, .5)[i % 4] * rng.uniform(.9, 1.05)
        wide = i in (6, 14, 22, 30)       # (an open hat before the backbeat)
        put(shift(ride(v, .16 if wide else .028), 1.2), i, (.42 if wide else .34) * v, (6 if i % 2 else 0) + rng.uniform(0, 1.5), .1)
    return finish((.12, .03), .06, [500, 7000], 9800, .35, 1.6)


def break_c():
    begin(1996)
    for a, v, l in ((0, 1, 0), (6, .75, 6), (11, .85, 5), (16, 1, 0), (17, .55, 8), (24, .9, 4)):
        put(shift(kick(v), .84), a, 1.0 * v, l, .3)
    for a, v, l in ((4, 1, 9), (12, 1, 11), (20, 1, 9), (28, 1, 12)):
        put(shift(snare(v), .80), a, .95 * v, l, .8)
    for a, v, l in ((15, .25, 9), (27, .22, 9)):
        put(shift(snare(v), .9), a, .8 * v, l, .7)
    for i in range(8):
        v = (.7, .95)[i % 2] * rng.uniform(.9, 1.05)
        put(shift(ride(v, .20 if i == 5 else .06), .85), 4 * i + 2, .26 * v, rng.uniform(4, 9), .6)
    return finish((.55, .16), .22, [180, 4200], 7600, .55, 1.5, .72)


def mulaw(s):
    b, clip = 0x84, 32635
    sign = 0x80 if s < 0 else 0
    m = min(abs(int(s)), clip) + b
    e = m.bit_length() - 8
    return ~(sign | e << 4 | (m >> (e + 3) & 15)) & 0xFF


def unmu(u):
    u = ~u & 0xFF
    v = (((u & 15) << 3) + 0x84 << (u >> 4 & 7)) - 0x84
    return -v if u & 0x80 else v


STEP = [7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130,
        143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282,
        1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493,
        10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767]
IDX = [-1, -1, -1, -1, 2, 4, 6, 8]


def adpcm(p):
    blob, back, idx = bytearray(), [], 0
    for at in range(0, len(p), 504):
        blk = list(p[at:at + 504])
        blk += [blk[-1]] * (504 - len(blk))
        pred = int(blk[0])
        blob += int(pred & 0xFFFF).to_bytes(2, "little") + bytes([idx, 0])
        nib = []
        for s in blk:
            st = STEP[idx]
            d = int(s) - pred
            n = 8 if d < 0 else 0
            d = abs(d)
            q = st >> 3
            for bit, k in ((4, st), (2, st >> 1), (1, st >> 2)):
                if d >= k:
                    n |= bit; d -= k; q += k
            pred = max(-32768, min(32767, pred - q if n & 8 else pred + q))
            idx = max(0, min(88, idx + IDX[n & 7]))
            nib.append(n); back.append(pred)
        blob += bytes(nib[i] | nib[i + 1] << 4 for i in range(0, 504, 2))
    return blob, np.array(back[:len(p)])


def snr(pcm, y):
    return 10 * np.log10(np.mean(pcm.astype(float) ** 2) / np.mean((pcm - y.astype(float)) ** 2))


def kinds(kicks, snares):                 # (the slices a kick starts, a snare starts)
    return [0 if i in kicks else 1 if i in snares else 2 for i in range(NS)]


BACK = {2, 6, 10, 14}
BREAKS = (("RINSE_BREAK", "BUILT IN", 136, break_a, kinds({0, 5, 8, 9, 13}, BACK)),      # (A's symbol and name: tests, the site)
          ("RINSE_BREAK_B", "BUILT IN B", 160, break_b, kinds({0, 1, 5, 8, 11, 13}, BACK | {15})),
          ("RINSE_BREAK_C", "BUILT IN C", 90, break_c, kinds({0, 3, 8, 12}, BACK)))
WB = 6                                    # the ring's bars a slice


def arr(v, w=24):
    v = list(v)
    return "\n".join("    " + ", ".join(str(int(q)) for q in v[i:i + w]) + "," for i in range(0, len(v), w))


wavs, blocks = [], []
for sym, name, bpm, make, cls in BREAKS:
    x, pcm = make()
    mu = [mulaw(v) for v in pcm]
    ad, ad_back = adpcm(pcm)
    mu_back = np.array([unmu(u) for u in mu])
    ring = [np.sqrt(np.mean(x[i * L // (NS * WB):(i + 1) * L // (NS * WB)] ** 2)) for i in range(NS * WB)]
    ring = (np.array(ring) / max(ring)) ** .6
    assert (NS, L // NS, L, WB, len(ad)) == (16, 4864, 77824, 6, 155 * 256), "the block's sizes are fixed (dsp/rinse.h RinseBreak)"
    blocks.append(f"""__attribute__((used, aligned(4))) static const RinseBreak {sym} = {{
    "RINSE BREAK v1", "{name}", {bpm}, 1, {len(blocks)},
    {{{', '.join(map(str, cls))}}},
    {{
{arr(ring * 255)}
    }},
    {{
{arr(mu)}
    }},
    {{
{arr(ad)}
    }}}};
""")
    tail = sym[len("RINSE_BREAK"):].lower()
    wavs += [(f"break_8bit{tail}", mu_back), (f"break_4bit{tail}", ad_back), (f"break_src{tail}", pcm)]
    print(f"{name}: 8-bit mu-law {len(mu)} B, {snr(pcm, mu_back):.1f} dB; 4-bit ADPCM {len(ad)} B, {snr(pcm, ad_back):.1f} dB")
Path("dsp/break_data.h").write_text("""/* SPDX-License-Identifier: GPL-3.0-only
 * Made by tools/make_break.py: do not edit. Three programmed breaks (no recording in them), A, B and C: 2 bars, 22.05 kHz.
 * A block each (dsp/rinse.h RinseBreak), found by its first 16 bytes, which of the three in its byte 31: the
 * install page puts yours in their places. */
#ifndef RINSE_BREAK_DATA_H
#define RINSE_BREAK_DATA_H
#include "rinse.h"
""" + "".join(blocks) + "#endif\n")
if "--wav" in sys.argv:
    d = Path(sys.argv[sys.argv.index("--wav") + 1]); d.mkdir(exist_ok=True)
    for name, y in wavs:                  # (src: once, as encoded: web/break_test.mjs)
        with wave.open(str(d / f"{name}.wav"), "wb") as w:
            w.setnchannels(1); w.setsampwidth(2); w.setframerate(22050); w.writeframes(np.tile(y, 1 if name.startswith("break_src") else 2).astype("<i2").tobytes())
