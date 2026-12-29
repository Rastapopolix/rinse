/* SPDX-License-Identifier: GPL-3.0-only
 * Soft Wax: dub chords and a four-line delay for the M-VAVE FM-1.
 * dsp.h: shared constants and small helpers. Float, and no libm: the maths is Tessera's fastmath.h (the FM-1 links
 * no libm), on the PC too, so a host render computes what the device does (build it with -ffp-contract=off).
 *   SW_HOT        on the FM-1, the audio's hot functions run from RAM (.audio_text), not from flash
 *   SW_VOICES     the chord voice's voices (16 on the PC; fewer on the FM-1 for its CPU) */
#ifndef SOFTWAX_DSP_H
#define SOFTWAX_DSP_H
#include <stdint.h>
/* On the FM-1 the build optimises for size and inlines nothing by itself, so a helper left out of line stays in flash
 * and the RAM code calls out to it every sample (slow XIP). SW_INLINE forces it in; Tessera's fastmath.h is included
 * with its `inline` made always_inline too. tools/audio_calls.py lists any call from the audio's RAM code to flash */
#ifdef SW_DEVICE
#define SW_INLINE static inline __attribute__((always_inline))
#define inline inline __attribute__((always_inline))
#include "fastmath.h"           /* tessera/firmware/src/x0x */
#undef inline
#else
#define SW_INLINE static inline
#include "fastmath.h"
#endif
#ifdef SW_DEVICE                /* (the unity build has Tessera's libc.c) */
void *memset(void *d, int c, unsigned n);
void *memcpy(void *d, const void *s, unsigned n);
#else
#include <string.h>
#endif
#ifndef SW_POOL                                         /* on the FM-1, the pool (not .bss, which is full): never zeroed, so
                                                         * only for buffers written before they are read */
#define SW_POOL
#endif
#ifndef SW_HOT
#define SW_HOT
#endif

#ifndef SR                      /* (a host at another rate sets SR and DR: Andamento's 48 kHz) */
#define SR      44100.0f        /* output rate */
#define DR      22050.0f        /* the delay's rate: half, as on the FM-1 (RAM and time) */
#endif
#define BLOCK   32              /* control rate: modulation once a block */
#define PI      3.14159265f
#define TWO_PI  6.28318531f

SW_INLINE float clampf(float x, float lo, float hi) { return x < lo ? lo : x > hi ? hi : x; }
SW_INLINE float lerpf(float a, float b, float t) { return a + (b - a) * t; }

/* a soft clip: linear near 0, 1.0 at +-1.5, never above */
SW_INLINE float soft(float x)
{
    if (x > 1.5f) return 1.0f;
    if (x < -1.5f) return -1.0f;
    return x - x * x * x * (4.0f / 27.0f);
}

/* tanh's shape, cheap (Pade), for drive */
SW_INLINE float tanh_a(float x)
{
    x = clampf(x, -3.0f, 3.0f);
    float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

/* one-pole coefficient for a cutoff in Hz at rate fs */
SW_INLINE float onepole(float hz, float fs) { return 1.0f - fm_expf(-TWO_PI * hz / fs); }

/* a time constant (seconds) as a per-sample smoothing coefficient */
SW_INLINE float tc(float sec, float fs) { return sec <= 0.0f ? 1.0f : 1.0f - fm_expf(-1.0f / (sec * fs)); }

SW_INLINE float mtof(float m) { return 440.0f * fm_exp2f((m - 69.0f) / 12.0f); }

typedef struct { uint32_t s; } Rng;
SW_INLINE float rng_f(Rng *r)       /* -1..1 */
{
    r->s = r->s * 1664525u + 1013904223u;
    return (float)(int32_t)r->s * (1.0f / 2147483648.0f);
}
SW_INLINE uint32_t rng_u(Rng *r) { r->s = r->s * 1664525u + 1013904223u; return r->s; }

/* a sine LFO as a rotating phasor: no sinf per sample. s, c: sin and cos now */
typedef struct { float s, c, ks, kc; int n; } Phasor;
SW_INLINE void phasor_set(Phasor *o, float hz, float fs)
{
    o->ks = fm_sinf(TWO_PI * hz / fs); o->kc = fm_cosf(TWO_PI * hz / fs);
    if (o->s == 0.0f && o->c == 0.0f) o->c = 1.0f;
}
SW_INLINE float phasor_tick(Phasor *o)
{
    float s = o->s * o->kc + o->c * o->ks, c = o->c * o->kc - o->s * o->ks;
    if (++o->n >= 4096) { float g = 1.0f / fm_sqrtf(s * s + c * c); s *= g; c *= g; o->n = 0; }   /* keep it on the circle */
    o->s = s; o->c = c;
    return s;
}

#endif
