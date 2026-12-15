/* TRANQUILITY BASS — small DSP toolkit.
 * No libc, no libm: everything here runs the same on the FM-1 (pi32v2 + FPU)
 * and in WebAssembly. */
#ifndef TQB_DSP_H
#define TQB_DSP_H

#include <stdint.h>

#define TQB_PI   3.14159265358979f
#define TQB_2PI  6.28318530717959f

static inline float clampf(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }
static inline float minf(float a, float b) { return a < b ? a : b; }
static inline float maxf(float a, float b) { return a > b ? a : b; }
static inline float absf(float a) { return a < 0 ? -a : a; }
static inline float lerpf(float a, float b, float t) { return a + (b - a) * t; }

/* 2^x, good to ~0.01% over the audio range */
static inline float exp2_f(float x) {
    if (x < -30.f) return 0.f;
    if (x > 30.f) x = 30.f;
    int i = (int)x; if ((float)i > x) i--;
    float f = x - (float)i;
    float p = 1.f + f * (0.6931472f + f * (0.2402265f + f * (0.0555041f + f * (0.0096181f + f * 0.0013334f))));
    union { float f; int32_t i; } u; u.f = p; u.i += i << 23; return u.f;
}
static inline float mtof(float m) { return 440.f * exp2_f((m - 69.f) / 12.f); }

/* 1/x without a divide: the FM-1's FPU divides slowly, and filters need one every sample */
static inline float rcpf(float x) {
    union { float f; int32_t i; } u; u.f = x; u.i = 0x7EF311C3 - u.i;
    float r = u.f;
    r = r * (2.f - x * r); r = r * (2.f - x * r); r = r * (2.f - x * r);
    return r;
}

/* soft clip */
static inline float tanh_f(float x) {
    if (x > 3.f) return 1.f;
    if (x < -3.f) return -1.f;
    float x2 = x * x; return x * (27.f + x2) * rcpf(27.f + 9.f * x2);
}

/* sine from a table (phase 0..1) */
#define SIN_N 2048
extern float g_sin[SIN_N + 1];
void dsp_init(void);
static inline float sin01(float ph) {
    ph -= (float)(int)ph; if (ph < 0) ph += 1.f;
    float fi = ph * SIN_N; int i = (int)fi; float fr = fi - i;
    return g_sin[i] + (g_sin[i + 1] - g_sin[i]) * fr;
}

/* noise */
typedef struct { uint32_t s; } rng_t;
static inline uint32_t rng_u(rng_t *r) { uint32_t x = r->s; x ^= x << 13; x ^= x >> 17; x ^= x << 5; return r->s = x; }
static inline float rng_f(rng_t *r) { return (rng_u(r) >> 8) * (1.f / 16777216.f); }   /* 0..1 */
static inline float rng_b(rng_t *r) { return rng_f(r) * 2.f - 1.f; }                   /* -1..1 */

/* polyBLEP saw */
static inline float blep(float t, float dt) {
    if (t < dt) { t /= dt; return t + t - t * t - 1.f; }
    if (t > 1.f - dt) { t = (t - 1.f) / dt; return t * t + t + t + 1.f; }
    return 0.f;
}
static inline float saw_blep(float ph, float dt) { return 2.f * ph - 1.f - blep(ph, dt); }

/* state-variable filter (Chamberlin/Simper style, stable) */
typedef struct { float ic1, ic2; } svf_t;
typedef struct { float lp, bp, hp; } svf_out;
static inline svf_out svf_run(svf_t *s, float x, float g, float k) {
    /* g = tan(pi*fc/sr) approx, k = 1/Q */
    float a1 = rcpf(1.f + g * (g + k));
    float v3 = x - s->ic2;
    float v1 = a1 * s->ic1 + g * a1 * v3;
    float v2 = s->ic2 + g * v1;
    s->ic1 = 2.f * v1 - s->ic1;
    s->ic2 = 2.f * v2 - s->ic2;
    svf_out o; o.lp = v2; o.bp = v1; o.hp = x - k * v1 - v2; return o;
}
/* tan(pi*f/sr) for f well below nyquist, rational approx */
static inline float svf_g(float fc, float sr) {
    float w = TQB_PI * clampf(fc, 10.f, sr * 0.45f) / sr;
    float w2 = w * w;
    return w * (1.f + w2 * (0.3333333f + w2 * 0.1333333f));
}

/* one pole */
typedef struct { float z; } op_t;
static inline float op_lp(op_t *f, float x, float a) { f->z += a * (x - f->z); return f->z; }

#endif
