/* TRANQUILITY BASS — sound engine.
 * Drums: synthesized 808 / DMX / SP12-style kits, swing, 12-bit crunch.
 * Ambient: tonic drone (organ drawbars), generative pads, FM pulse ostinato,
 *          radio comms (static, quindar tones, telemetry blips).
 * Events: IGNITE swell, LIFTOFF endless riser.
 * Keys: 6-voice playable synth with scale lock. FX: tempo echo, FDN reverb. */
#include "tqb.h"

tqb_t T;
float g_sr = 48000.f;
float g_sin[SIN_N + 1];
static rng_t R = { 0x1234567u };      /* audio noise */
static rng_t G = { 0x5EED1969u };     /* generative choices (reseedable) */

#ifdef TQB_FREESTANDING
void *memset(void *d, int c, unsigned long n) { unsigned char *p = d; while (n--) *p++ = (unsigned char)c; return d; }
void *memcpy(void *d, const void *s, unsigned long n) { unsigned char *p = d; const unsigned char *q = s; while (n--) *p++ = *q++; return d; }
#endif

void dsp_init(void) {
    /* sine table via a rotating phasor, no libm needed */
    double c = 1.0, s = 0.0, w = 6.283185307179586 / SIN_N;
    double cw = 1.0 - w * w / 2 + w * w * w * w / 24 - w * w * w * w * w * w / 720;
    double sw = w - w * w * w / 6 + w * w * w * w * w / 120 - w * w * w * w * w * w * w / 5040;
    for (int i = 0; i <= SIN_N; i++) {
        g_sin[i] = (float)s;
        double nc = c * cw - s * sw, ns = s * cw + c * sw; c = nc; s = ns;
        if ((i & 255) == 255) { double m = c * c + s * s; m = (3.0 - m) * 0.5; c *= m; s *= m; }
    }
    g_sin[0] = 0.f; g_sin[SIN_N / 2] = 0.f; g_sin[SIN_N] = 0.f;
}

static inline float dcoef(float sec) { return exp2_f(-1.442695f / (maxf(sec, 0.0005f) * g_sr)); }
static inline float tcoef(float sec) { return 1.f - dcoef(sec); }   /* one-pole smoothing coef */

/* ====================================================================== */
/* tables                                                                 */
/* ====================================================================== */
static const char *NOTE[12] = { "C","C#","D","D#","E","F","F#","G","G#","A","A#","B" };
const char *note_name(int n) { return NOTE[((n % 12) + 12) % 12]; }

static const int SCALES[][7] = {
    {0,2,3,5,7,8,10}, {0,2,3,5,7,9,10}, {0,1,3,5,7,8,10},
    {0,2,4,6,7,9,11}, {0,2,4,5,7,9,11}, {0,2,4,5,7,9,10},
};
static const char *SCALE_NAME[] = { "MINOR", "DORIAN", "PHRYGIAN", "LYDIAN", "MAJOR", "MIXOLYD" };
int n_scales(void) { return 6; }
const char *scale_name(int s) { return SCALE_NAME[s]; }

/* semitone offset of a scale degree (degree may be >= 7 or negative) */
static int deg_semi(int d) {
    int o = 0; while (d < 0) { d += 7; o -= 12; } while (d >= 7) { d -= 7; o += 12; }
    return SCALES[T.scale][d] + o;
}
int chord_root(int deg) { return (T.key + deg_semi(deg)) % 12; }
int chord_quality(int deg) {
    int third = deg_semi(deg + 2) - deg_semi(deg), fifth = deg_semi(deg + 4) - deg_semi(deg);
    if (fifth == 6) return 2;
    return third == 3 ? 1 : 0;
}

/* where harmony likes to go next (weights). Cinematic moves: i-VI-III-VII, i-iv, VI-VII-i */
static const uint8_t NEXT[7][7] = {
    /*        0  1  2  3  4  5  6 */
    /* 0 */ { 0, 0, 1, 2, 1, 3, 2 },
    /* 1 */ { 1, 0, 0, 0, 2, 0, 1 },
    /* 2 */ { 1, 0, 0, 1, 0, 2, 3 },
    /* 3 */ { 3, 0, 0, 0, 1, 2, 0 },
    /* 4 */ { 3, 0, 0, 0, 0, 1, 0 },
    /* 5 */ { 1, 0, 2, 2, 0, 0, 3 },
    /* 6 */ { 4, 0, 1, 0, 0, 1, 0 },
};
static int pick_next(int d) {
    for (int tries = 0; tries < 8; tries++) {
        int tot = 0; for (int i = 0; i < 7; i++) tot += NEXT[d][i];
        int r = (int)(rng_f(&G) * tot), n = 0;
        for (int i = 0; i < 7; i++) { r -= NEXT[d][i]; if (r < 0) { n = i; break; } }
        if (chord_quality(n) != 2) return n;
    }
    return 0;
}

/* ---- kits ---- */
typedef struct {
    const char *name;
    float k_f0, k_f1, k_pdec, k_dec, k_drive, k_click;
    float s_tone, s_tdec, s_dec, s_noise, s_hp;
    float h_tune, h_cdec, h_odec;
    float c_dec, t_f, crunch;
} kit_t;
static const kit_t KITS[] = {
    /* name     f0   f1    pdec  dec   drive click | tone tdec  dec   noise hp   | htune cdec  odec | clap tom  crunch */
    { "808 TR",  48, 140, .045f, .95f, 1.3f, .12f,  180, .09f, .19f, .75f, 1500, 1.00f, .045f, .34f, .16f, 105, 0.00f },
    { "DMX",     56, 210, .030f, .38f, 2.2f, .45f,  200, .07f, .24f, 1.0f, 2200, 1.15f, .035f, .22f, .20f, 120, 0.15f },
    { "SP12",    52, 170, .035f, .55f, 2.8f, .30f,  170, .10f, .26f, .95f, 1200, 0.92f, .050f, .28f, .18f, 95,  0.65f },
};
int n_kits(void) { return 3; }
const char *kit_name(int k) { return KITS[k].name; }

/* ---- patterns: X accent, x on, g ghost, . off ---- */
typedef struct { const char *name; const char *v[D_N]; } pat_t;
static const pat_t PATS[] = {
    { "BOOM BAP", {
        "X.....x...X.....", "....X.......X...", "................", "x.x.x.x.x.x.x.x.",
        "................", "................", "................", "...........g...." } },
    { "ELECTRO", {
        "X.....X...X..x..", "................", "....X.......X...", "xxXxxxXxxxXxxxXx",
        "................", "...............x", "..x..x....x..x..", "................" } },
    { "ROCK BOX", {
        "X.......X.X.....", "....X.......X...", "....x.......x...", "x.x.x.x.x.x.x...",
        "..............x.", "................", "................", "................" } },
    { "SPACE BREAK", {
        "X.x.......X..x..", "....X..g.g..X..g", "................", "x.x.x.x.x.x.x.x.",
        ".......x........", "................", "................", "................" } },
    { "LUNAR", {
        "X.........x.....", "........X.......", "................", "x...x...x...x..x",
        "......x.........", "................", "................", "...x.......x...." } },
    { "SILENT RUNNING", {
        "................", "................", "................", "................",
        "................", "................", "................", "................" } },
};
int n_patterns(void) { return 6; }
const char *pattern_name(int p) { return PATS[p].name; }
void load_pattern(int p) {
    T.pattern = p;
    for (int v = 0; v < D_N; v++)
        for (int s = 0; s < NSTEP; s++) {
            char c = PATS[p].v[v][s];
            T.pat[v][s] = c == 'X' ? 2 : c == 'x' ? 1 : c == 'g' ? 3 : 0;
        }
}

/* ---- key patches ---- */
static const char *PATCH[] = { "CAPCOM", "SATURN ORGAN", "TELEMETRY BELL", "NEBULA" };
int n_patches(void) { return 4; }
const char *patch_name(int p) { return PATCH[p]; }

/* ====================================================================== */
/* voices                                                                 */
/* ====================================================================== */
typedef struct { float amp, ac, t, ph, ph2, pe, pc, cl, clc, vel; svf_t f, f2; float hph[6]; float x1; } drum_t;
static drum_t D[D_N];

typedef struct { int on; float note, f, ph, ph2, amp, tgt, ac; svf_t flt; } pad_t;
#define NPAD 8
static pad_t PAD[NPAD];

typedef struct { float f, ph, mph, amp, ac, idx, ic, ratio; } pls_t;
#define NPLS 4
static pls_t PLS[NPLS]; static int pls_rr;

typedef struct { float f, ft, ph, ph2, amp, env, gate, glide; svf_t flt; int len; } bass_t;
static bass_t B;

typedef struct { int on, gate, note; float f, ph, ph2, mph, amp, env, stage, idx; svf_t flt; } key_t;
#define NKV 6
static key_t K[NKV];

static float drone_ph[2], drone_lfo[6];
static float comms_amp, comms_tgt, comms_fc, comms_fv; static svf_t comms_f; static int comms_hold;
static float blip_f, blip_amp, blip_ac, blip_ph; static int blip_hold;
static float ign_ph[4], ign_env; static int ign_stage; static svf_t ign_f; static op_t ign_r;
static float lift_pos, lift_amt, lift_ph[8];
static float crush_hold, crush_cnt;
static float bar_sec;

/* ---- delay (ping-pong) ---- */
#define DLY_MAX 36000   /* 0.75 s at 48 kHz, int16: 141 KB */
static int16_t dlyL[DLY_MAX] TQB_POOL, dlyR[DLY_MAX] TQB_POOL; static int dly_w; static op_t dly_lpL, dly_lpR;
/* ---- reverb (4-line FDN + 2 allpass diffusers) ---- */
#define RV_MAX 6200
static float rv[4][RV_MAX] TQB_POOL; static int rv_w[4], rv_len[4]; static op_t rv_damp[4];
static float ap1[400], ap2[800]; static int ap1w, ap2w, ap1n, ap2n;
static float rv_g[4];

/* ====================================================================== */
/* triggers                                                               */
/* ====================================================================== */
static void drum_hit(int v, float vel) {
    const kit_t *k = &KITS[T.kit];
    drum_t *d = &D[v];
    d->vel = vel; d->t = 0; d->amp = 1.f;
    switch (v) {
    case D_KICK: d->ph = 0.25f; d->pe = 1; d->pc = dcoef(k->k_pdec); d->ac = dcoef(k->k_dec * (0.85f + 0.3f * vel)); d->cl = 1; d->clc = dcoef(.004f); break;
    case D_SNARE: d->ph = 0; d->ph2 = 0; d->pe = 1; d->pc = dcoef(k->s_tdec); d->ac = dcoef(k->s_dec); break;
    case D_CLAP: d->ac = dcoef(k->c_dec); break;
    case D_CH: d->ac = dcoef(k->h_cdec); D[D_OH].ac = dcoef(.012f); break;
    case D_OH: d->ac = dcoef(k->h_odec); break;
    case D_TOM: d->ph = 0; d->pe = 1; d->pc = dcoef(.06f); d->ac = dcoef(.32f); break;
    case D_BELL: d->pe = 1; d->pc = dcoef(.015f); d->ac = dcoef(.26f); break;
    case D_RIM: d->ph = 0; d->ac = dcoef(.028f); break;
    }
}

static int scale_note_from(int base_midi, int deg) { return base_midi + deg_semi(deg); }

static void pads_retarget(void) {
    /* release sounding voices, start the new chord */
    for (int i = 0; i < NPAD; i++) if (PAD[i].on) { PAD[i].tgt = 0; PAD[i].ac = tcoef(3.5f); PAD[i].on = 0; }
    int d = T.chord_deg, tones[4];
    tones[0] = d; tones[1] = d + 2; tones[2] = d + 4; tones[3] = T.evolve > 0.45f ? d + 6 : d + 7;
    if (T.evolve > 0.75f && rng_f(&G) < 0.5f) tones[2] = d + 8;   /* add9 shimmer */
    int base = 48 + T.key;
    for (int n = 0; n < 4; n++) {
        int m = scale_note_from(base, tones[n]);
        while (m > 74) m -= 12; while (m < 50) m += 12;
        /* find a free (or quietest) voice */
        int best = 0; float lo = 9;
        for (int i = 0; i < NPAD; i++) if (!PAD[i].on && PAD[i].amp < lo) { lo = PAD[i].amp; best = i; }
        pad_t *p = &PAD[best];
        p->on = 1; p->note = (float)m; p->f = mtof((float)m); p->tgt = 1; p->ac = tcoef(1.6f + 0.8f * rng_f(&G));
        if (p->amp < 0.001f) { p->ph = rng_f(&G); p->ph2 = rng_f(&G); }
    }
}

static void pulse_hit(int midi, float vel) {
    pls_t *p = &PLS[pls_rr]; pls_rr = (pls_rr + 1) % NPLS;
    p->f = mtof((float)midi); p->ph = 0; p->mph = 0; p->amp = vel; p->ac = dcoef(.55f);
    p->idx = 2.6f + 1.5f * T.evolve; p->ic = dcoef(.12f); p->ratio = T.evolve > 0.6f ? 3.0f : 2.0f;
}

static void bass_hit(int midi, float vel, int len_steps) {
    B.ft = mtof((float)midi); if (B.amp < 0.01f) B.f = B.ft;
    B.gate = 1; B.env = 1.f * vel; B.len = len_steps;
}

static void blip(float f, float sec, float vel) { blip_f = f; blip_amp = vel; blip_hold = (int)(sec * g_sr); blip_ac = dcoef(.008f); }

void engine_ignite(void) { ign_stage = 1; }

void engine_reseed(void) {
    T.seed = T.seed * 1664525u + 1013904223u; G.s = T.seed | 1u;
    T.next_deg = pick_next(T.chord_deg);
}

/* ---- keys ---- */
static int lock_note(int m) {
    if (!T.lock) return m;
    int rel = ((m - T.key) % 12 + 12) % 12, best = 0, bd = 99;
    for (int i = 0; i < 7; i++) { int d = rel - SCALES[T.scale][i]; if (d >= 0 && d < bd) { bd = d; best = SCALES[T.scale][i]; } }
    return m - rel + best;
}
void engine_note(int idx, int on) {
    int m = lock_note(53 + T.octave * 12 + idx);   /* key 0 = F3 */
    if (on) {
        int v = -1;
        for (int i = 0; i < NKV; i++) if (!K[i].gate && K[i].amp < 0.0005f) { v = i; break; }
        if (v < 0) { float lo = 9; for (int i = 0; i < NKV; i++) if (!K[i].gate && K[i].amp < lo) { lo = K[i].amp; v = i; } }
        if (v < 0) v = 0;
        key_t *k = &K[v];
        k->note = idx; k->gate = 1; k->on = 1; k->f = mtof((float)m); k->stage = 0;
        if (k->amp < 0.01f) { k->ph = 0; k->ph2 = 0.37f; k->mph = 0; }
        k->idx = 1.f;
    } else {
        for (int i = 0; i < NKV; i++) if (K[i].gate && K[i].note == idx) K[i].gate = 0;
    }
}

/* ====================================================================== */
/* clock & generative events                                              */
/* ====================================================================== */
static float step_pos, step_len; static int fired;
static int arp_i;

static void next_chord(void) {
    T.chord_deg = T.next_deg;
    T.next_deg = pick_next(T.chord_deg);
    pads_retarget();
}

static void on_step(int s) {
    int bar_in_phrase = T.bar % 8;
    if (s == 0) {
        if (T.bar % T.chord_bars == 0) next_chord();
        if (bar_in_phrase == 0 && rng_f(&G) < 0.75f) { blip(2525.f, .25f, .5f); T.last_quindar = 0; }  /* quindar intro */
    }
    if (bar_in_phrase == 7 && s == 12 && rng_f(&G) < 0.6f) { blip(2475.f, .25f, .45f); T.last_quindar = 0; } /* quindar outro */
    if (T.armed && (s % 4) == 0) { T.playing = 1; T.armed = 0; }

    /* --- drums --- */
    int kick_now = 0;
    if (T.playing) {
        int fill = T.fill_held || (bar_in_phrase == 7 && T.evolve > 0.3f && T.pattern != 5);
        for (int v = 0; v < D_N; v++) {
            int st = T.pat[v][s];
            float vel = st == 2 ? 1.f : st == 1 ? .72f : st == 3 ? .33f : 0.f;
            if (v == D_CH && st == 0 && rng_f(&G) < T.evolve * 0.18f) vel = .25f + .15f * rng_f(&G);
            if (fill && s >= 8) {
                if (v == D_SNARE && (T.fill_held || s >= 12) && (s % (T.fill_held ? 1 : 2) == 0 || s >= 14)) vel = .45f + .04f * (s - 8) * 2;
                if (v == D_TOM && s == 14 && !T.fill_held) vel = .9f;
            }
            if (v == D_OH && vel > 0 && T.pat[D_CH][s]) { /* OH wins */ }
            if (v == D_CH && vel > 0 && T.pat[D_OH][s]) vel = 0;
            if (vel > 0) { drum_hit(v, vel); if (v == D_KICK) kick_now = 1; }
        }
    }
    /* --- bass follows the kick, on the chord root --- */
    if (T.playing && kick_now && T.lvl[L_BASS] > 0) {
        int root = 36 + chord_root(T.chord_deg); if (root > 45) root -= 12;
        if (T.pat[D_KICK][s] == 2 && rng_f(&G) < 0.25f * T.evolve) root += 12;
        else if (rng_f(&G) < 0.15f * T.evolve) root += 7;
        bass_hit(root, T.pat[D_KICK][s] == 2 ? 1.f : .8f, 3);
    }
    /* --- pulse ostinato (8ths, 16ths when restless) --- */
    int sixteenth = T.evolve > 0.65f;
    if ((sixteenth || (s % 2) == 0) && T.lvl[L_PULSE] > 0) {
        float dens = 0.30f + 0.65f * T.evolve;
        if (rng_f(&G) < dens || s == 0) {
            static const int ARP[8] = { 0, 2, 4, 7, 4, 2, 9, 4 };
            int d = T.chord_deg + ARP[arp_i++ & 7];
            int m = scale_note_from(60 + T.key, d); while (m > 86) m -= 12;
            pulse_hit(m, (s % 4 == 0 ? .7f : .45f) * (.8f + .2f * rng_f(&G)));
        }
    }
    /* --- telemetry blips --- */
    if (rng_f(&G) < 0.03f + 0.06f * T.evolve) blip(1200.f + 2400.f * rng_f(&G), .03f + .03f * rng_f(&G), .2f);
}

/* ====================================================================== */
/* init                                                                   */
/* ====================================================================== */
void engine_init(void) {
    dsp_init();
    memset(D, 0, sizeof D); memset(PAD, 0, sizeof PAD); memset(PLS, 0, sizeof PLS);
    memset(&B, 0, sizeof B); memset(K, 0, sizeof K);
    float sc = g_sr / 48000.f;
    static const int L[4] = { 1931, 2477, 3083, 3727 };
    for (int i = 0; i < 4; i++) { rv_len[i] = (int)(L[i] * sc * 1.55f); if (rv_len[i] > RV_MAX) rv_len[i] = RV_MAX; rv_w[i] = 0; }
    ap1n = (int)(142 * sc); ap2n = (int)(379 * sc);
    step_pos = 0; fired = 0; comms_fc = 1200; comms_amp = 0; comms_tgt = 0.f; lift_amt = 0;
    T.next_deg = pick_next(0);
    pads_retarget();
}

/* ====================================================================== */
/* render                                                                 */
/* ====================================================================== */
static float render_drums(float *rv_send) {
    const kit_t *k = &KITS[T.kit];
    float sum = 0, sr = g_sr, inv = 1.f / sr;
    /* kick */
    { drum_t *d = &D[D_KICK]; if (d->amp > 1e-4f) {
        d->pe *= d->pc; float f = k->k_f0 + (k->k_f1 - k->k_f0) * d->pe * d->pe;
        d->ph += f * inv; if (d->ph >= 1) d->ph -= 1;
        float x = sin01(d->ph) * d->amp; d->amp *= d->ac;
        d->cl *= d->clc; x += rng_b(&R) * d->cl * k->k_click;
        sum += tanh_f(x * k->k_drive * (0.6f + 0.5f * d->vel)) * 0.95f * d->vel; } }
    /* snare */
    { drum_t *d = &D[D_SNARE]; if (d->amp > 1e-4f) {
        d->pe *= d->pc;
        d->ph += k->s_tone * inv; d->ph2 += k->s_tone * 1.78f * inv;
        if (d->ph >= 1) d->ph -= 1; if (d->ph2 >= 1) d->ph2 -= 1;
        float tone = (sin01(d->ph) + .6f * sin01(d->ph2)) * d->pe * .7f;
        svf_out o = svf_run(&d->f, rng_b(&R), svf_g(k->s_hp, sr), 1.2f);
        float x = (tone + o.hp * k->s_noise * d->amp) * d->vel; d->amp *= d->ac;
        sum += x * 0.8f; *rv_send += x * 0.10f; } }
    /* clap */
    { drum_t *d = &D[D_CLAP]; if (d->amp > 1e-4f || d->t < .035f) {
        d->t += inv; float e;
        if (d->t < .033f) { float q = d->t / .011f; e = 1.f - (q - (int)q); }
        else { e = d->amp; d->amp *= d->ac; }
        svf_out o = svf_run(&d->f, rng_b(&R), svf_g(1150, sr), .55f);
        float x = o.bp * e * d->vel * 1.6f; sum += x; *rv_send += x * 0.18f; } }
    /* hats: six detuned squares, the 808 way */
    { static const float HF[6] = { 205.3f, 304.4f, 369.6f, 522.7f, 540.f, 800.f };
      drum_t *c = &D[D_CH], *o = &D[D_OH];
      if (c->amp > 1e-4f || o->amp > 1e-4f) {
        float m = 0;
        for (int i = 0; i < 6; i++) { c->hph[i] += HF[i] * k->h_tune * 1.73f * inv; if (c->hph[i] >= 1) c->hph[i] -= 1; m += c->hph[i] < .5f ? 1.f : -1.f; }
        m *= 0.17f;
        svf_out a = svf_run(&c->f, m, svf_g(9500, sr), .9f);
        svf_out b = svf_run(&c->f2, a.bp, svf_g(7200, sr), 1.2f);
        float x = b.hp * (c->amp * c->vel + o->amp * o->vel * .8f) * 1.7f;
        c->amp *= c->ac; o->amp *= o->ac; sum += x; } }
    /* tom */
    { drum_t *d = &D[D_TOM]; if (d->amp > 1e-4f) {
        d->pe *= d->pc; d->ph += k->t_f * (1.f + .7f * d->pe) * inv; if (d->ph >= 1) d->ph -= 1;
        float x = sin01(d->ph) * d->amp * d->vel; d->amp *= d->ac; sum += x * .8f; *rv_send += x * .12f; } }
    /* cowbell */
    { drum_t *d = &D[D_BELL]; if (d->amp > 1e-4f) {
        d->ph += 540.f * inv; d->ph2 += 800.f * inv; if (d->ph >= 1) d->ph -= 1; if (d->ph2 >= 1) d->ph2 -= 1;
        float sq = (d->ph < .5f ? 1.f : -1.f) + (d->ph2 < .5f ? 1.f : -1.f);
        svf_out o = svf_run(&d->f, sq, svf_g(820, sr), .35f);
        d->pe *= d->pc; float env = d->amp * (.55f + .45f * d->pe);
        float x = o.bp * env * d->vel * .45f; d->amp *= d->ac; sum += x; } }
    /* rim */
    { drum_t *d = &D[D_RIM]; if (d->amp > 1e-4f) {
        d->ph += 1700.f * inv; if (d->ph >= 1) d->ph -= 1;
        svf_out o = svf_run(&d->f, sin01(d->ph) + rng_b(&R) * .5f, svf_g(2400, sr), .4f);
        float x = o.bp * d->amp * d->vel * 1.1f; d->amp *= d->ac; sum += x; *rv_send += x * .15f; } }
    /* crunch: sample-rate + bit reduction (SP-1200 is 26 kHz / 12 bit) */
    float cr = T.crunch;
    if (cr > 0.001f) {
        float hold = 1.f + cr * 2.6f;
        crush_cnt += 1.f; if (crush_cnt >= hold) { crush_cnt -= hold; crush_hold = sum; }
        float bits = 12.f - cr * 5.f, q = exp2_f(bits - 1.f);
        float y = (float)(int)(crush_hold * q) / q;
        sum = tanh_f(y * (1.f + cr * 1.5f));
    }
    return sum;
}

void fw_audio(float *Lo, float *Ro, int n) {
    float sr = g_sr, inv = 1.f / sr;
    step_len = sr * 60.f / T.bpm / 4.f;
    bar_sec = 16.f * step_len * inv;
    float swing_off = T.swing * 0.5f * step_len;  /* up to 75 % swing */
    float peak[L_N] = { 0 };
    /* per-block parameter smoothing */
    float lvl[L_N]; for (int i = 0; i < L_N; i++) lvl[i] = T.mute[i] ? 0 : T.lvl[i];
    const kit_t *kit = &KITS[T.kit]; (void)kit;
    float pad_g = svf_g(350.f + 2600.f * T.pad_tone * T.pad_tone, sr);
    float key_cut = 180.f + 7000.f * T.tone * T.tone;
    float dly_len = 3.f * step_len; while (dly_len > DLY_MAX - 2) dly_len *= 0.5f;   /* slow tempos: half the time */
    float rt = 2.5f + 14.f * T.space_size;
    for (int i = 0; i < 4; i++) rv_g[i] = exp2_f(-3.f * 3.321928f * (float)rv_len[i] * inv / rt);
    float pad_lfo_inc = 0.07f * inv;
    static float pad_lfo;
    float drv = 1.f + T.drive * 2.5f;
    float vol = T.master * T.master;

    for (int i = 0; i < n; i++) {
        /* ---- clock ---- */
        float trig_at = (T.step & 1) ? swing_off : 0.f;
        if (!fired && step_pos >= trig_at) { fired = 1; on_step(T.step); }
        step_pos += 1.f;
        if (step_pos >= step_len) {
            step_pos -= step_len; fired = 0;
            T.step = (T.step + 1) & 15;
            if (T.step == 0) T.bar++;
            /* bass gate length */
            if (B.len > 0 && --B.len == 0) B.gate = 0;
        }
        T.bar_phase = (T.step + step_pos / step_len) / 16.f;

        float rsend = 0, dsend = 0;

        /* ---- drums ---- */
        float dr = render_drums(&rsend) * lvl[L_DRUMS] * 0.9f;
        rsend *= lvl[L_DRUMS];

        /* ---- bass ---- */
        float bs = 0;
        if (B.env > 1e-4f || B.amp > 1e-4f) {
            B.f += (B.ft - B.f) * 0.004f;
            B.ph += B.f * inv; if (B.ph >= 1) B.ph -= 1;
            B.ph2 += B.f * 0.5f * inv; if (B.ph2 >= 1) B.ph2 -= 1;
            float tgt = B.gate ? B.env : 0;
            B.amp += (tgt - B.amp) * (B.gate ? 0.02f : 0.0012f);
            B.env *= 0.99997f;
            float s = saw_blep(B.ph, B.f * inv) * .55f + sin01(B.ph2) * .9f;
            float fc = 90.f + 1100.f * B.amp * B.amp * (0.4f + 0.6f * T.pad_tone);
            svf_out o = svf_run(&B.flt, s, svf_g(fc, sr), .8f);
            bs = tanh_f(o.lp * 1.4f) * B.amp * lvl[L_BASS] * 0.55f;
        }

        /* ---- drone: tonic pedal + fifth, organ drawbars that breathe ---- */
        float dn = 0;
        if (lvl[L_DRONE] > 0.001f) {
            static const float H[6] = { 1, 2, 3, 4, 6, 8 };
            static const float HA[6] = { 1.f, .55f, .32f, .22f, .12f, .07f };
            static const float HR[6] = { .031f, .047f, .023f, .061f, .037f, .053f };
            float f0 = mtof(36.f + T.key), f1 = f0 * 1.4983f;
            drone_ph[0] += f0 * inv; if (drone_ph[0] >= 1) drone_ph[0] -= 1;
            drone_ph[1] += f1 * inv; if (drone_ph[1] >= 1) drone_ph[1] -= 1;
            for (int h = 0; h < 6; h++) {
                drone_lfo[h] += HR[h] * inv * (0.5f + T.evolve); if (drone_lfo[h] >= 1) drone_lfo[h] -= 1;
                float a = HA[h] * (0.45f + 0.55f * (0.5f + 0.5f * sin01(drone_lfo[h])));
                dn += a * (sin01(drone_ph[0] * H[h]) + 0.6f * sin01(drone_ph[1] * H[h]));
            }
            dn *= 0.13f * lvl[L_DRONE];
        }

        /* ---- pads ---- */
        float pd = 0;
        pad_lfo += pad_lfo_inc; if (pad_lfo >= 1) pad_lfo -= 1;
        float pg = pad_g * (0.8f + 0.2f * sin01(pad_lfo));
        for (int v = 0; v < NPAD; v++) {
            pad_t *p = &PAD[v];
            p->amp += (p->tgt - p->amp) * p->ac;
            if (p->amp < 1e-4f && !p->on) continue;
            float dt = p->f * inv;
            p->ph += dt * 1.0041f; if (p->ph >= 1) p->ph -= 1;
            p->ph2 += dt * 0.9959f; if (p->ph2 >= 1) p->ph2 -= 1;
            float s = saw_blep(p->ph, dt) + saw_blep(p->ph2, dt);
            svf_out o = svf_run(&p->flt, s, pg, 1.1f);
            pd += o.lp * p->amp;
        }
        pd *= 0.11f * lvl[L_PADS];

        /* ---- pulse (2-op FM plucks) ---- */
        float pl = 0;
        for (int v = 0; v < NPLS; v++) {
            pls_t *p = &PLS[v]; if (p->amp < 1e-4f) continue;
            p->mph += p->f * p->ratio * inv; if (p->mph >= 1) p->mph -= 1;
            float mod = sin01(p->mph) * p->idx; p->idx *= p->ic;
            p->ph += p->f * inv; if (p->ph >= 1) p->ph -= 1;
            pl += sin01(p->ph + mod * 0.16f) * p->amp; p->amp *= p->ac;
        }
        pl *= 0.6f * lvl[L_PULSE];

        /* ---- comms: radio static + quindar/telemetry ---- */
        float cm = 0;
        if (lvl[L_COMMS] > 0.001f) {
            if (--comms_hold <= 0) {
                comms_hold = (int)(sr * (0.4f + 2.5f * rng_f(&R)));
                comms_tgt = rng_f(&R) < 0.55f ? 0.f : (0.3f + 0.7f * rng_f(&R));
                comms_fv = (rng_b(&R)) * 600.f;
            }
            comms_amp += (comms_tgt - comms_amp) * 0.0004f;
            comms_fc = clampf(comms_fc + comms_fv * inv, 500.f, 3200.f);
            svf_out o = svf_run(&comms_f, rng_b(&R), svf_g(comms_fc, sr), 0.25f);
            cm = o.bp * comms_amp * 0.16f;
        }
        if (blip_amp > 1e-4f) {
            blip_ph += blip_f * inv; if (blip_ph >= 1) blip_ph -= 1;
            cm += sin01(blip_ph) * blip_amp * 0.30f;
            if (blip_hold > 0) blip_hold--; else blip_amp *= blip_ac;   /* hold, then a short fall */
        }
        cm *= lvl[L_COMMS] * 1.2f;

        /* ---- ignite: rising swell ---- */
        float ig = 0;
        if (ign_stage) {
            if (ign_stage == 1) { ign_env += inv / 3.2f; if (ign_env >= 1) { ign_env = 1; ign_stage = 2; } }
            else { ign_env -= inv / 8.f; if (ign_env <= 0) { ign_env = 0; ign_stage = 0; } }
            float f = mtof(24.f + T.key + 12.f);
            static const float DT[4] = { 0.5f, 0.997f, 1.006f, 1.498f };
            float s = 0;
            for (int v = 0; v < 4; v++) { ign_ph[v] += f * DT[v] * inv; if (ign_ph[v] >= 1) ign_ph[v] -= 1; s += saw_blep(ign_ph[v], f * DT[v] * inv); }
            float e = ign_env * ign_env;
            svf_out o = svf_run(&ign_f, s + rng_b(&R) * .4f, svf_g(60.f + 2600.f * e * e, sr), .7f);
            ig = tanh_f(o.lp * 1.5f) * e * 0.38f + op_lp(&ign_r, rng_b(&R), 0.01f) * e * 0.9f;
        }
        T.ignite_env = ign_env;

        /* ---- liftoff: endless shepard riser ---- */
        float lf = 0;
        lift_amt += ((T.liftoff ? 1.f : 0.f) - lift_amt) * 0.00003f;
        if (lift_amt > 1e-3f) {
            lift_pos += inv / (bar_sec * 2.f); if (lift_pos >= 1) lift_pos -= 1;
            for (int k2 = 0; k2 < 8; k2++) {
                float oct = (float)k2 + lift_pos;
                float f = 32.f * exp2_f(oct);
                float x = (oct - 4.f) / 1.7f; float a = exp2_f(-1.4427f * x * x);
                lift_ph[k2] += f * inv; if (lift_ph[k2] >= 1) lift_ph[k2] -= 1;
                lf += sin01(lift_ph[k2]) * a;
            }
            lf *= 0.11f * lift_amt;
        }
        T.liftoff_amt = lift_amt;

        /* ---- keys ---- */
        float ks = 0;
        for (int v = 0; v < NKV; v++) {
            key_t *k = &K[v]; if (!k->gate && k->amp < 1e-5f) continue;
            float A, Dd, S, Rr;
            switch (T.patch) {
            case 0: A = .004f; Dd = .35f; S = .55f; Rr = T.release; break;
            case 1: A = .015f; Dd = .2f; S = 1.f; Rr = T.release * .6f; break;
            case 2: A = .002f; Dd = 1.4f; S = 0.f; Rr = T.release; break;
            default: A = .7f; Dd = 1.f; S = 1.f; Rr = T.release * 1.8f; break;
            }
            if (k->gate) {
                if (k->stage == 0) { k->amp += inv / A; if (k->amp >= 1) { k->amp = 1; k->stage = 1; } }
                else k->amp += (S - k->amp) * (inv / Dd) * 3.f;
            } else k->amp *= dcoef(Rr * .4f);
            float dt = k->f * inv, s = 0;
            k->ph += dt; if (k->ph >= 1) k->ph -= 1;
            switch (T.patch) {
            case 0: {
                k->ph2 += dt * 1.006f; if (k->ph2 >= 1) k->ph2 -= 1;
                float o = saw_blep(k->ph, dt) + .6f * (k->ph2 < .5f ? 1.f : -1.f);
                svf_out f = svf_run(&k->flt, o, svf_g(key_cut * (0.5f + k->amp), sr), .6f);
                s = f.lp * .5f; break; }
            case 1: {
                static const float H[5] = { 1, 2, 3, 4, 8 }, HA[5] = { 1, .7f, .45f, .3f, .2f };
                for (int h = 0; h < 5; h++) s += sin01(k->ph * H[h]) * HA[h] * (h > 1 ? T.tone + .2f : 1.f);
                s *= .3f; break; }
            case 2: {
                k->mph += dt * 3.5f; if (k->mph >= 1) k->mph -= 1;
                k->idx *= dcoef(.5f);
                s = sin01(k->ph + sin01(k->mph) * k->idx * (0.2f + 0.6f * T.tone)) * .65f; break; }
            default: {
                k->ph2 += dt * 1.007f; if (k->ph2 >= 1) k->ph2 -= 1;
                float o = saw_blep(k->ph, dt) + saw_blep(k->ph2, dt);
                svf_out f = svf_run(&k->flt, o, svf_g(key_cut * .6f, sr), 1.f);
                s = f.lp * .35f; break; }
            }
            ks += s * k->amp;
            if (!k->gate && k->amp < 1e-5f) k->on = 0;
        }
        ks *= lvl[L_KEYS] * 0.5f;

        /* ---- sends ---- */
        rsend += dn * .55f + pd * .7f + pl * .45f + cm * .5f + ks * (T.patch == 0 ? .3f : .55f) + ig * .55f + lf * .6f;
        dsend += pl * .38f + ks * T.echo + cm * .2f;

        /* echo: ping-pong, 3/16 */
        int dl = (int)dly_len, rd = dly_w - dl; if (rd < 0) rd += DLY_MAX;
        float eL = dlyL[rd] * (1.f / 16384.f), eR = dlyR[rd] * (1.f / 16384.f);
        dlyL[dly_w] = (int16_t)(clampf(op_lp(&dly_lpL, dsend + eR * .48f, .45f), -1.99f, 1.99f) * 16384.f);
        dlyR[dly_w] = (int16_t)(clampf(op_lp(&dly_lpR, eL * .48f, .45f), -1.99f, 1.99f) * 16384.f);
        if (++dly_w >= DLY_MAX) dly_w = 0;

        /* reverb: diffuse, then a 4x4 Householder feedback network */
        float x = rsend * 0.5f;
        { float d = ap1[ap1w]; float y = -0.6f * x + d; ap1[ap1w] = x + 0.6f * y; if (++ap1w >= ap1n) ap1w = 0; x = y; }
        { float d = ap2[ap2w]; float y = -0.6f * x + d; ap2[ap2w] = x + 0.6f * y; if (++ap2w >= ap2n) ap2w = 0; x = y; }
        float o[4], sum4 = 0;
        for (int j = 0; j < 4; j++) { o[j] = rv[j][rv_w[j]]; sum4 += o[j]; }
        sum4 *= 0.5f;
        for (int j = 0; j < 4; j++) {
            float fb = (o[j] - sum4) * rv_g[j];
            fb = op_lp(&rv_damp[j], fb, 0.55f - 0.2f * T.space_size);
            rv[j][rv_w[j]] = fb + x;
            if (++rv_w[j] >= rv_len[j]) rv_w[j] = 0;
        }
        float rvL = (o[0] + o[2]) * 0.5f, rvR = (o[1] + o[3]) * 0.5f;

        /* ---- mix ---- */
        float dry = dr + bs + dn + pd + pl + cm + ks + ig + lf;
        float wet = T.space * 1.3f;
        float mL = dry + rvL * wet + eL * .8f, mR = dry + rvR * wet + eR * .8f;
        /* tiny stereo spread on the ambient */
        mL += pd * .15f - pl * .1f; mR -= pd * .15f - pl * .1f;
        Lo[i] = tanh_f(mL * drv * 0.62f) * 0.9f * vol;
        Ro[i] = tanh_f(mR * drv * 0.62f) * 0.9f * vol;

        /* ---- meters & scope ---- */
        float a;
        a = absf(dr); if (a > peak[L_DRUMS]) peak[L_DRUMS] = a;
        a = absf(bs); if (a > peak[L_BASS]) peak[L_BASS] = a;
        a = absf(dn); if (a > peak[L_DRONE]) peak[L_DRONE] = a;
        a = absf(pd); if (a > peak[L_PADS]) peak[L_PADS] = a;
        a = absf(pl); if (a > peak[L_PULSE]) peak[L_PULSE] = a;
        a = absf(cm); if (a > peak[L_COMMS]) peak[L_COMMS] = a;
        a = absf(ks); if (a > peak[L_KEYS]) peak[L_KEYS] = a;
        if ((i & 3) == 0) { T.scope[T.scope_w] = (Lo[i] + Ro[i]) * 0.5f; if (++T.scope_w >= SCR) T.scope_w = 0; }
    }
    for (int l = 0; l < L_N; l++) { float p = minf(peak[l] * 2.2f, 1.f); T.meter[l] = p > T.meter[l] ? p : T.meter[l] * 0.92f; }
    T.met += n * inv;
}

/* accessors for the UI */
float drum_level(int v) { return D[v].amp * D[v].vel; }
float kit_crunch(int k) { return KITS[k].crunch; }
int   key_sounding(int idx) { for (int i = 0; i < NKV; i++) if ((K[i].gate || K[i].amp > 0.02f) && K[i].note == idx) return 1; return 0; }
int   in_scale(int semi) { int rel = ((semi - T.key) % 12 + 12) % 12; for (int i = 0; i < 7; i++) if (SCALES[T.scale][i] == rel) return 1; return 0; }
