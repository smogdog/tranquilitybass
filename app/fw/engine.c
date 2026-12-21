/* TRANQUILITY BASS — sound engine.
 * Drums: synthesized 808 / DMX / SP12-style kits, swing, 12-bit crunch.
 * Ambient: tonic drone (organ drawbars), generative pads, FM pulse ostinato,
 *          radio comms (static, quindar tones, telemetry blips).
 * Events: IGNITE swell, LIFTOFF endless riser.
 * Keys: 6-voice playable synth with scale lock. FX: tempo echo, FDN reverb. */
#include "tqb.h"
#include "clips.h"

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
    /* sine table via a rotating phasor, renormalised: no libm, no double maths on the device */
    float w = TQB_2PI / SIN_N, w2 = w * w;
    float cw = 1.f - w2 / 2.f + w2 * w2 / 24.f, sw = w - w * w2 / 6.f + w * w2 * w2 / 120.f;
    float c = 1.f, s = 0.f;
    for (int i = 0; i <= SIN_N; i++) {
        g_sin[i] = s;
        float nc = c * cw - s * sw, ns = s * cw + c * sw; c = nc; s = ns;
        float m = (3.f - (c * c + s * s)) * 0.5f; c *= m; s *= m;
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
    float human;   /* timing and velocity looseness: 0 machine, 1 a drummer */
    int brk;       /* 1: the acoustic break kit (bongos, tambourine instead of tom, bell, rim) */
    float duck;    /* how far the kick pushes the bass, drone and pads down (a sidechain pump) */
} kit_t;
static const kit_t KITS[] = {
    /* name     f0   f1    pdec  dec   drive click | tone tdec  dec   noise hp   | htune cdec  odec | clap tom  crunch */
    { "BREAKS",  54, 118, .020f, .30f, 1.6f, .60f,  195, .05f, .24f, 1.0f, 1700, 0.86f, .045f, .42f, .20f, 270, 0.30f, 1.0f, 1 },
    { "808 TR",  48, 140, .045f, .95f, 1.3f, .12f,  180, .09f, .19f, .75f, 1500, 1.00f, .045f, .34f, .16f, 105, 0.00f, .12f, 0 },
    { "DMX",     56, 210, .030f, .38f, 2.2f, .45f,  200, .07f, .24f, 1.0f, 2200, 1.15f, .035f, .22f, .20f, 120, 0.15f, .10f, 0 },
    { "SP12",    52, 170, .035f, .55f, 2.8f, .30f,  170, .10f, .26f, .95f, 1200, 0.92f, .050f, .28f, .18f, 95,  0.65f, .35f, 0 },
    { "LINN",    60, 190, .028f, .42f, 1.9f, .35f,  210, .06f, .21f, .90f, 1800, 1.08f, .040f, .26f, .19f, 130, 0.08f, .20f, 0 },
    /* HEAVY: a long, saturated sub kick that drops a long way, a fat low snare, dark hats, deep toms */
    { "HEAVY",   38, 165, .060f, 1.5f, 2.0f, .22f,  150, .12f, .30f, .85f, 850,  0.78f, .060f, .40f, .24f, 68,  0.10f, .10f, 0, .62f },
};
int n_kits(void) { return (int)(sizeof KITS / sizeof KITS[0]); }
int kit_is_break(int k) { return KITS[k].brk; }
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
    { "GOLDEN ERA", {
        "X......x.xX.....", "....X.......X...", "................", "x.x.x.x.x.x.x.x.",
        "..............x.", "................", "................", ".g.....g........" } },
    { "PLANET FUNK", {
        "X.....X...X.....", "................", "....X.......X...", "xxxxXxxxxxxxXxxx",
        "................", "..........x..x..", "x..x..x...x..x..", "................" } },
    { "SLOW JAM", {
        "X.......x.X.....", "........X.......", "................", "x...x...x...x...",
        "..x.......x.....", "................", "................", "....x.......x..." } },
    { "BRONX BREAK", {
        "X.X.....X.x.....", "....X..g....X.gx", "................", "x.x.x.x.x.x.x.x.",
        "........x.......", "................", "................", "................" } },
    /* in the spirit of the great breaks: BD SD CP CH OH, then LT/CB/RS = low bongo, high bongo, tambourine (BREAKS) */
    { "LAUNCH WINDOW", {      /* energetic, playful: a Think-style break */
        "X.....x...X.x...", "....X..g.g..X..g", "................", "x.xXx.x.x.xXx...",
        "......x.......x.", "................", "................", "....x.......x..." } },
    { "BONGO MOON", {         /* bongos up front, built to dance: Apache-style */
        "X.......X.x.....", "....X.......X...", "................", "x.x.x.x.x.x.x.x.",
        "................", "..x...x...x..x.x", "x..xx...x..xx...", "x.x.x.x.x.x.x.x." } },
    { "FUNKY CAPCOM", {       /* pure groove, ghost notes everywhere: Funky Drummer-style */
        "X.x...x...x..x..", "....X..g.g.gX..g", "................", "xXxXxXx.xXxXxXxX",
        ".......x........", "................", "................", "................" } },
    { "HOT RE-ENTRY", {       /* bounce and swing: Hot Pants-style */
        "X..x..X...X..x..", "....X.g...g.X.g.", "................", "x.xxx.xxx.xxx.xx",
        "..............x.", "................", "................", "................" } },
    { "SEA OF FUNK", {        /* raw, organic: congas and tambourine, Hihache-style */
        "X.....X.X.....x.", "....X..g....X.g.", "................", "x.x.x.x.x.x.x.x.",
        "...x.......x....", "..x..x....x..x..", "x......x..x.....", "....x.......x..." } },
    { "ZERO G SHUFFLE", {
        "X..x......X..x..", "....X..g....X...", "................", "x.xx.xx.xx.xx.x.",
        "................", "................", "...........x....", "................" } },
    { "MOONWALK", {
        "X......x..X.....", "....X.......X.g.", "................", "x.x.x.x.x.x.x.x.",
        "..x.............", "................", ".......x........", "....g.......g..." } },
    { "COUNTDOWN FUNK", {
        "X.X...x...X.x...", "....X..x.g..X..g", "................", "xxXxxxXxxxXxxxXx",
        "..........x.....", "..............xx", "................", "................" } },
    { "SILENT RUNNING", {
        "................", "................", "................", "................",
        "................", "................", "................", "................" } },
    /* the deep end: half-time, sub booms and rolls, made for the HEAVY kit (after SILENT RUNNING, so saved banks still line up) */
    { "EVENT HORIZON", {      /* half-time: the snare lands on 3 */
        "X.........x.....", "........X.......", "........x.......", "x.x.x.x.x.x.x.x.",
        "..............x.", "......x.........", "................", "................" } },
    { "BLACK HOLE", {         /* few hits, all of them heavy */
        "X......X..X.....", "....X.......X...", "................", "x...x...x...x...",
        "................", "...........x..x.", "................", "..g.......g....." } },
    { "GRAVITY WELL", {       /* sub kick with hat rolls */
        "X.....X.X......x", "........X.......", "........X.......", "x.x.xxx.x.x.xxxx",
        "................", "................", "................", "................" } },
    { "DARK SIDE", {          /* heavy boom bap, the kick doubles up */
        "X..X......X..X..", "....X.......X...", "....x.......x...", "x.x.x.x.x.x.x.x.",
        "......x.........", "................", "................", ".g.......g......" } },
    { "METEOR STRIKE", {      /* hits like a falling rock */
        "X.X.......XX....", "....X.......X..g", "....X.......X...", "xxxxxxxxxxxxxxxx",
        "................", "..............xx", "................", "................" } },
};
#define PAT_SILENT 17
int n_patterns(void) { return (int)(sizeof PATS / sizeof PATS[0]); }
const char *pattern_name(int p) { return PATS[p].name; }
/* the pattern bank: every pattern can be edited, and SAVE keeps the edits (fw_save_blob) */
#define NPAT ((int)(sizeof PATS / sizeof PATS[0]))
static uint8_t BANK[sizeof PATS / sizeof PATS[0]][D_N][NSTEP];
static int bank_ready;
static void factory(int p, uint8_t (*dst)[NSTEP]) {
    for (int v = 0; v < D_N; v++)
        for (int s = 0; s < NSTEP; s++) {
            char c = PATS[p].v[v][s];
            dst[v][s] = c == 'X' ? 2 : c == 'x' ? 1 : c == 'g' ? 3 : 0;
        }
}
static void bank_init(void) { if (!bank_ready) { for (int p = 0; p < NPAT; p++) factory(p, BANK[p]); bank_ready = 1; } }
void bank_sync(void) { bank_init(); memcpy(BANK[T.pattern], T.pat, sizeof T.pat); }
void load_pattern(int p) {
    if (bank_ready) bank_sync(); else bank_init();       /* keep what was edited in the one we leave */
    T.pattern = p;
    memcpy(T.pat, BANK[p], sizeof T.pat);
}
void revert_pattern(void) { factory(T.pattern, BANK[T.pattern]); memcpy(T.pat, BANK[T.pattern], sizeof T.pat); }
/* pack: 2 bits a step */
int bank_pack(uint8_t *dst, int max) {
    bank_sync();
    int n = NPAT * D_N * 4; if (n > max) return 0;
    for (int p = 0; p < NPAT; p++) for (int v = 0; v < D_N; v++) for (int b = 0; b < 4; b++) {
        uint8_t x = 0; for (int k = 0; k < 4; k++) x |= (uint8_t)(BANK[p][v][b * 4 + k] & 3) << (k * 2);
        *dst++ = x;
    }
    return n;
}
void bank_unpack(const uint8_t *src, int npat) {
    bank_init();
    if (npat > NPAT) npat = NPAT;
    for (int p = 0; p < npat; p++) for (int v = 0; v < D_N; v++) for (int b = 0; b < 4; b++) {
        uint8_t x = *src++; for (int k = 0; k < 4; k++) BANK[p][v][b * 4 + k] = (x >> (k * 2)) & 3;
    }
    memcpy(T.pat, BANK[T.pattern], sizeof T.pat);
}

/* ---- key patches ---- */
static const char *PATCH[] = { "SATURN ORGAN", "VOYAGER CHOIR", "GOLDEN RECORD", "NEBULA STRINGS", "VAN-ALLEN CHORUS", "CAPCOM VOX" };
#define PATCH_PAD 4
#define PATCH_VOX 5
int n_patches(void) { return 6; }
const char *patch_name(int p) { return PATCH[p]; }

/* ====================================================================== */
/* voices                                                                 */
/* ====================================================================== */
typedef struct { float amp, ac, t, ph, ph2, pe, pc, cl, clc, vel; svf_t f, f2; float hph[6]; float x1; int pend; float pvel; } drum_t;
static drum_t D[D_N];

typedef struct { int on; float note, f, ph, ph2, amp, tgt, ac; svf_t flt; } pad_t;
#define NPAD 8
static pad_t PAD[NPAD];

typedef struct { float f, ph, mph, amp, ac, idx, ic, ratio; } pls_t;
#define NPLS 4
static pls_t PLS[NPLS]; static int pls_rr;

typedef struct { float f, ft, ph, ph2, amp, env, gate, glide; svf_t flt; int len; } bass_t;
static bass_t B;

typedef struct { int on, gate, note; float f, ph, ph2, ph3, mph, amp, env, stage, idx, pan; svf_t flt, f2, f3;
                 uint32_t si; int spred, sidx; float sfrac, s0, s1; } key_t;   /* s*: the looping pad */
#define NKV 4   /* 4 voices: 6 was more than the FM-1 could carry with the heavier sounds */
static key_t K[NKV];
static float kv_lfo, kenv_att, kenv_dec, kenv_rel, kenv_bell, cv_rel;
static int voice_cap = NKV;   /* the CPU guard lowers it */
/* the CPU guard: the board reports the audio load; above 85 % a key voice goes, below 65 % one comes back */
void fw_set_load(int pct) {
    static int hold;
    T.load = pct;
    if (hold > 0) { hold--; return; }
    if (pct > 85 && voice_cap > 2) { voice_cap--; hold = 15; }
    else if (pct < 65 && voice_cap < NKV) { voice_cap++; hold = 30; }
    T.voices = voice_cap;
}

/* ---- sound bites: 8 kHz IMA ADPCM, decoded on the fly ---- */
typedef struct { int on, gate, radio, wait, note, drift; const tqb_clip_t *c; uint32_t i; int pred, idx;
                 float frac, rate, gain, amp, rc, s0, s1; } cv_t;
#define NCV 3
static cv_t CV[NCV]; static int cv_rr;
static svf_t rad_hp, rad_lp, cln_lp;
static const int16_t ADPCM_STEP[89] = { 7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,97,
    107,118,130,143,157,173,190,209,230,253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,
    1552,1707,1878,2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,10442,11487,12635,
    13899,15289,16818,18500,20350,22385,24623,27086,29794,32767 };
static const int8_t ADPCM_IDX[8] = { -1, -1, -1, -1, 2, 4, 6, 8 };
static float cv_decode(cv_t *v) {
    if (v->i >= v->c->n) return 0.f;
    uint8_t b = v->c->data[v->i >> 1]; int code = (v->i & 1) ? b >> 4 : b & 15; v->i++;
    int step = ADPCM_STEP[v->idx], d = step >> 3;
    if (code & 4) d += step; if (code & 2) d += step >> 1; if (code & 1) d += step >> 2;
    v->pred += (code & 8) ? -d : d;
    if (v->pred > 32767) v->pred = 32767; if (v->pred < -32768) v->pred = -32768;
    v->idx += ADPCM_IDX[code & 7]; if (v->idx < 0) v->idx = 0; if (v->idx > 88) v->idx = 88;
    return v->pred * (1.f / 32768.f);
}
/* one step of the pad's loop: at its end the decoder goes back to the state stored for sample 0 */
static float pad_decode(key_t *k) {
    const tqb_clip_t *c = &TQB_PAD;
    if (k->si >= c->n) { k->si = 0; k->spred = c->pred0; k->sidx = c->idx0; }
    uint8_t b = c->data[k->si >> 1]; int code = (k->si & 1) ? b >> 4 : b & 15; k->si++;
    int step = ADPCM_STEP[k->sidx], d = step >> 3;
    if (code & 4) d += step; if (code & 2) d += step >> 1; if (code & 1) d += step >> 2;
    k->spred += (code & 8) ? -d : d;
    if (k->spred > 32767) k->spred = 32767; if (k->spred < -32768) k->spred = -32768;
    k->sidx += ADPCM_IDX[code & 7]; if (k->sidx < 0) k->sidx = 0; if (k->sidx > 88) k->sidx = 88;
    return k->spred * (1.f / 32768.f);
}
static cv_t *cv_start(int clip, float rate, float gain, int radio, int wait) {
    if (TQB_NCLIPS <= 0) return 0;
    cv_t *v = &CV[cv_rr]; cv_rr = (cv_rr + 1) % NCV;
    v->c = &TQB_CLIPS[((clip % TQB_NCLIPS) + TQB_NCLIPS) % TQB_NCLIPS];
    v->i = 0; v->pred = v->c->pred0; v->idx = v->c->idx0; v->frac = 0; v->s0 = 0; v->s1 = 0;
    v->rate = rate; v->gain = gain; v->radio = radio; v->wait = wait; v->amp = 1.f; v->gate = 1; v->note = -1;
    v->drift = 0; v->rc = 1.f; v->on = 1;
    return v;
}

static float drone_ph[2], drone_lfo[6];
static float comms_amp, comms_tgt, comms_fc, comms_fv; static svf_t comms_f; static int comms_hold;
static float blip_f, blip_amp, blip_ac, blip_ph; static int blip_hold;
static float ign_ph[4], ign_env; static int ign_stage; static svf_t ign_f; static op_t ign_r;
static float lift_pos, lift_amt, lift_ph[8], lift_inc[8], lift_a[8];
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
    if (k->brk && (v == D_CH || v == D_OH)) d->x1 = 1.f + .035f * rng_b(&R);   /* every hat a little different */
    d->vel = vel; d->t = 0; d->amp = 1.f;
    switch (v) {
    case D_KICK: if (d->amp < .05f) d->ph = 0.25f;   /* a hit over a ringing tail keeps its phase: no click */
                  d->pe = 1; d->pc = dcoef(k->k_pdec); d->ac = dcoef(k->k_dec * (0.85f + 0.3f * vel)); d->cl = 1; d->clc = dcoef(.004f); break;
    case D_SNARE: d->ph = 0; d->ph2 = 0; d->pe = 1; d->pc = dcoef(k->s_tdec); d->ac = dcoef(k->s_dec); break;
    case D_CLAP: d->ac = dcoef(k->c_dec); break;
    case D_CH: d->ac = dcoef(k->h_cdec); D[D_OH].ac = dcoef(.012f); break;
    case D_OH: d->ac = dcoef(k->h_odec); break;
    case D_TOM: d->ph = 0; d->pe = 1; d->pc = dcoef(k->brk ? .025f : .06f); d->ac = dcoef(k->brk ? .17f : .32f); d->cl = 1; d->clc = dcoef(.008f); break;
    case D_BELL: d->ph = 0; d->pe = 1; d->pc = dcoef(k->brk ? .02f : .015f); d->ac = dcoef(k->brk ? .12f : .26f); d->cl = 1; d->clc = dcoef(.006f); break;
    case D_RIM: d->ph = 0; d->t = 0; d->ac = dcoef(k->brk ? .16f + .08f * vel : .028f); break;
    }
}

static int scale_note_from(int base_midi, int deg) { return base_midi + deg_semi(deg); }

static void pads_retarget(void) {
    /* release sounding voices, start the new chord */
    float att = .5f * exp2_f(T.pd_swell * 4.5f);                       /* SWELL: .5 s .. 11 s */
    for (int i = 0; i < NPAD; i++) if (PAD[i].on) { PAD[i].tgt = 0; PAD[i].ac = tcoef(att * 2.2f); PAD[i].on = 0; }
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
        p->on = 1; p->note = (float)m; p->f = mtof((float)m); p->tgt = 1; p->ac = tcoef(att * (.8f + .5f * rng_f(&G)));
        if (p->amp < 0.001f) { p->ph = rng_f(&G); p->ph2 = rng_f(&G); }
    }
}

static void pulse_hit(int midi, float vel) {
    pls_t *p = &PLS[pls_rr]; pls_rr = (pls_rr + 1) % NPLS;
    p->f = mtof((float)midi); p->ph = 0; p->mph = 0; p->amp = vel; p->ac = dcoef(.55f);
    static const float RATIO[6] = { 1.f, 2.f, 3.f, 3.5f, 4.f, 7.07f };     /* TIMBRE: soft .. glass .. metal */
    p->ratio = RATIO[(int)(clampf(T.pl_timbre, 0.f, 1.f) * 5.99f)];
    p->idx = 1.6f + 3.5f * T.pl_timbre + .8f * T.evolve; p->ic = dcoef(.08f + .1f * (1.f - T.pl_timbre));
}

static void bass_hit(int midi, float vel, int len_steps) {
    B.ft = mtof((float)midi); if (B.amp < 0.01f) B.f = B.ft;
    B.gate = 1; B.env = 1.f * vel; B.len = len_steps;
}

static void blip(float f, float sec, float vel) { blip_f = f; blip_amp = vel; blip_hold = (int)(sec * g_sr); blip_ac = dcoef(.008f); }

static float brm_env, brm_ph[3], brm_sub; static svf_t brm_f;
void engine_ignite(void) { ign_stage = 1; }

/* the upper keys: a mission transmission, quindar tone first */
void engine_bite(int i, int drift) {
    blip(2525.f, .2f, drift ? .3f : .5f); T.last_quindar = 0;
    cv_t *v = cv_start(i, 1.f, drift ? .55f : 1.f, drift ? 2 : 1, (int)(0.24f * g_sr));
    if (v) v->drift = drift;
    if (!drift) T.bite = ((i % TQB_NCLIPS) + TQB_NCLIPS) % TQB_NCLIPS;
}
int n_bites(void) { return TQB_NCLIPS; }
const char *bite_name(int i) { return TQB_NCLIPS ? TQB_CLIPS[((i % TQB_NCLIPS) + TQB_NCLIPS) % TQB_NCLIPS].name : ""; }
int bite_active(int i) { for (int k = 0; k < NCV; k++) if (CV[k].on && CV[k].note < 0 && !CV[k].drift && CV[k].c == &TQB_CLIPS[i]) return 1; return 0; }

void engine_seed(uint32_t seed) { T.seed = seed; G.s = seed | 1u; T.next_deg = pick_next(T.chord_deg); }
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
    if (T.patch == PATCH_VOX) {                    /* the last bite, pitched across the keys */
        if (on) { cv_t *v = cv_start(T.bite, exp2_f((m - 60) / 12.f), .9f, 0, 0); if (v) v->note = idx; }
        else for (int i = 0; i < NCV; i++) if (CV[i].on && CV[i].note == idx) CV[i].gate = 0;
        return;
    }
    if (on) {
        int v = -1;
        for (int i = 0; i < voice_cap; i++) if (!K[i].gate && K[i].amp < 0.0005f) { v = i; break; }
        if (v < 0) { float lo = 9; for (int i = 0; i < voice_cap; i++) if (!K[i].gate && K[i].amp < lo) { lo = K[i].amp; v = i; } }
        if (v < 0) { static int steal; v = steal++ % voice_cap; }   /* all held: the oldest goes */
        key_t *k = &K[v];
        k->note = idx; k->gate = 1; k->on = 1; k->f = mtof((float)m); k->stage = 0;
        if (k->amp < 0.01f) { k->ph = 0; k->ph2 = 0.37f; k->ph3 = 0.71f; k->mph = rng_f(&G); }
        k->idx = 1.f; k->pan = (v & 1 ? .3f : -.3f) * (1.f + (v >> 1) * .3f);
        if (T.patch == PATCH_PAD && k->amp < 0.01f && TQB_PAD.n) {
            k->si = 0; k->spred = TQB_PAD.pred0; k->sidx = TQB_PAD.idx0; k->sfrac = 0; k->s0 = k->s1 = 0;
        }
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
        int fill = T.fill_held || (bar_in_phrase == 7 && T.evolve > 0.3f && T.pattern != PAT_SILENT);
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
            if (vel > 0) {
                /* the feel: a drummer is never exactly on the grid. Hits land a few ms late, the snare lays back,
                 * no two velocities are the same */
                float h = KITS[T.kit].human;
                float late = h * (rng_f(&G) * 0.006f + (v == D_SNARE || v == D_CLAP ? 0.007f : 0.f) + (v == D_CH ? 0.002f : 0.f));
                vel *= 1.f - h * 0.16f * rng_f(&G);
                D[v].pend = 1 + (int)(late * g_sr); D[v].pvel = vel;
                if (v == D_KICK) kick_now = 1;
            }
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
    int on_rate = T.pl_rate == 0 ? (s % 4) == 0 : T.pl_rate == 1 ? (s % 2) == 0 : T.pl_rate == 2 ? 1 : (s % 3) == 0;
    if (on_rate && T.lvl[L_PULSE] > 0) {
        float dens = clampf((.05f + .95f * T.pl_dens) * (.7f + .6f * T.evolve) * (1.2f - .4f * T.gravity), 0.f, 1.f);
        if (rng_f(&G) < dens || s == 0) {
            static const int ARP[8] = { 0, 2, 4, 7, 4, 2, 9, 4 };
            int d = T.chord_deg + ARP[arp_i++ & 7];
            int m = scale_note_from(60 + T.key, d); while (m > 86) m -= 12;
            if (T.gravity < .25f) m += 12; else if (T.gravity > .75f) m -= 12;   /* gravity: up into the air, down to the ground */
            pulse_hit(m, (s % 4 == 0 ? .7f : .45f) * (.8f + .2f * rng_f(&G)));
        }
    }
    /* --- a transmission drifts in through the comms --- */
    if (s == 0 && (bar_in_phrase == 4 || (T.cm_chatter > .7f && bar_in_phrase == 0)) && rng_f(&G) < T.lvl[L_COMMS] * (0.3f + 0.6f * T.evolve) * 2.5f * T.cm_chatter)
        engine_bite((int)(rng_f(&G) * 64), 1);
    /* --- telemetry blips --- */
    if (rng_f(&G) < (0.03f + 0.06f * T.evolve) * 2.5f * T.cm_chatter) blip(1200.f + 2400.f * rng_f(&G), .03f + .03f * rng_f(&G), .2f);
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
static float kduck;   /* 0..1, how hard the kick is pushing the low end down right now */
static float render_drums(float *rv_send) {
    const kit_t *k = &KITS[T.kit];
    float sum = 0, sr = g_sr, inv = 1.f / sr;
    for (int v = 0; v < D_N; v++) if (D[v].pend > 0 && --D[v].pend == 0) drum_hit(v, D[v].pvel);
    /* kick */
    { drum_t *d = &D[D_KICK]; if (d->amp > 1e-3f) {
        d->pe *= d->pc; float f = k->k_f0 + (k->k_f1 - k->k_f0) * d->pe * d->pe;
        d->ph += f * inv; if (d->ph >= 1) d->ph -= 1;
        float x = sin01(d->ph) * d->amp; d->amp *= d->ac;
        d->cl *= d->clc; x += rng_b(&R) * d->cl * k->k_click;
        float body = tanh_f(x * k->k_drive * (0.6f + 0.5f * d->vel));
        if (k->duck > 0) body = body * .45f + sin01(d->ph) * d->amp * .42f;   /* HEAVY: half of it a clean sub, so it goes deep without fuzz */
        sum += body * 0.95f * d->vel; } }
    { float kd = D[D_KICK].amp * D[D_KICK].vel * k->duck;                    /* the pump follows the kick */
      kduck += (kd - kduck) * (kd > kduck ? .05f : .0015f); }
    /* snare */
    { drum_t *d = &D[D_SNARE]; if (d->amp > 1e-3f) {
        d->pe *= d->pc;
        d->ph += k->s_tone * inv; d->ph2 += k->s_tone * 1.78f * inv;
        if (d->ph >= 1) d->ph -= 1; if (d->ph2 >= 1) d->ph2 -= 1;
        float tone = (sin01(d->ph) + .6f * sin01(d->ph2)) * d->pe * .7f;
        svf_out o = svf_run(&d->f, rng_b(&R), svf_g(k->s_hp, sr), 1.2f);
        float wires = 0;
        if (k->brk) {   /* snare wires: a second, brighter rattle that rings a little longer */
            svf_out w = svf_run(&d->f2, rng_b(&R), svf_g(5200, sr), .7f);
            wires = w.bp * d->amp * d->amp * .9f + rng_b(&R) * d->pe * d->pe * .5f;
        }
        float x = (tone + o.hp * k->s_noise * d->amp + wires) * d->vel; d->amp *= d->ac;
        sum += x * 0.8f; *rv_send += x * (k->brk ? 0.22f : 0.10f); } }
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
      if (c->amp > 1e-3f || o->amp > 1e-3f) {
        float m = 0;
        for (int i = 0; i < 6; i++) { c->hph[i] += HF[i] * k->h_tune * 1.73f * inv; if (c->hph[i] >= 1) c->hph[i] -= 1; m += c->hph[i] < .5f ? 1.f : -1.f; }
        m *= 0.17f;
        if (k->brk) m = m * .55f + rng_b(&R) * .4f;              /* real cymbals: more noise, darker */
        float tn = k->brk ? c->x1 + 0.f : 1.f;
        svf_out a = svf_run(&c->f, m, svf_g((k->brk ? 7600 : 9500) * tn, sr), .9f);
        svf_out b = svf_run(&c->f2, a.bp, svf_g(k->brk ? 5600 : 7200, sr), 1.2f);
        float x = b.hp * (c->amp * c->vel + o->amp * o->vel * .8f) * 1.7f;
        c->amp *= c->ac; o->amp *= o->ac; sum += x; } }
    if (k->brk) {   /* bongos (low, high) with a hand slap, and a tambourine */
        static const float BF[2] = { 255.f, 385.f };
        for (int b = 0; b < 2; b++) {
            drum_t *d = &D[b ? D_BELL : D_TOM]; if (d->amp < 1e-3f) continue;
            d->pe *= d->pc; d->ph += BF[b] * (1.f + .45f * d->pe) * inv; if (d->ph >= 1) d->ph -= 1;
            d->cl *= d->clc;
            svf_out sl = svf_run(&d->f, rng_b(&R), svf_g(2200, sr), .6f);
            float x = (sin01(d->ph) * d->amp + sl.bp * d->cl * .8f) * d->vel; d->amp *= d->ac;
            sum += x * .75f; *rv_send += x * .25f;
        }
        drum_t *d = &D[D_RIM];
        if (d->amp > 1e-3f) {
            d->t += inv;
            float shake = .55f + .45f * sin01(d->t * 34.f);   /* the jingles, shaking */
            svf_out o = svf_run(&d->f, rng_b(&R), svf_g(8600, sr), .45f);
            float x = o.bp * d->amp * shake * d->vel * .9f; d->amp *= d->ac;
            sum += x; *rv_send += x * .2f;
        }
        /* dust: a breakbeat comes off vinyl */
        if (T.playing && rng_u(&R) % 9000u == 0) sum += rng_b(&R) * .25f;
        sum += rng_b(&R) * .0025f * (T.playing ? 1.f : 0.f);
    } else {
    /* tom */
    { drum_t *d = &D[D_TOM]; if (d->amp > 1e-3f) {
        d->pe *= d->pc; d->ph += k->t_f * (1.f + .7f * d->pe) * inv; if (d->ph >= 1) d->ph -= 1;
        float x = sin01(d->ph) * d->amp * d->vel; d->amp *= d->ac; sum += x * .8f; *rv_send += x * .12f; } }
    /* cowbell */
    { drum_t *d = &D[D_BELL]; if (d->amp > 1e-3f) {
        d->ph += 540.f * inv; d->ph2 += 800.f * inv; if (d->ph >= 1) d->ph -= 1; if (d->ph2 >= 1) d->ph2 -= 1;
        float sq = (d->ph < .5f ? 1.f : -1.f) + (d->ph2 < .5f ? 1.f : -1.f);
        svf_out o = svf_run(&d->f, sq, svf_g(820, sr), .35f);
        d->pe *= d->pc; float env = d->amp * (.55f + .45f * d->pe);
        float x = o.bp * env * d->vel * .45f; d->amp *= d->ac; sum += x; } }
    /* rim */
    { drum_t *d = &D[D_RIM]; if (d->amp > 1e-3f) {
        d->ph += 1700.f * inv; if (d->ph >= 1) d->ph -= 1;
        svf_out o = svf_run(&d->f, sin01(d->ph) + rng_b(&R) * .5f, svf_g(2400, sr), .4f);
        float x = o.bp * d->amp * d->vel * 1.1f; d->amp *= d->ac; sum += x; *rv_send += x * .15f; } }
    }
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
    float gm = (T.gravity - .5f) * 2.f;                 /* -1 weightless .. +1 heavy */
    float grav_cut = exp2_f(-.9f * gm), grav_lfo = exp2_f(-.8f * gm);
    float pad_g = svf_g((350.f + 2600.f * T.pad_tone * T.pad_tone) * grav_cut, sr);
    float key_cut = 180.f + 7000.f * T.tone * T.tone;
    float dly_len = 3.f * step_len; while (dly_len > DLY_MAX - 2) dly_len *= 0.5f;   /* slow tempos: half the time */
    float rt = (2.5f + 14.f * T.space_size) * exp2_f(-.7f * gm);
    for (int i = 0; i < 4; i++) rv_g[i] = exp2_f(-3.f * 3.321928f * (float)rv_len[i] * inv / rt);
    float pad_lfo_inc = 0.07f * exp2_f((T.pd_drift - .35f) * 3.f) * grav_lfo * inv;
    float pad_det = .001f + .012f * T.pd_drift, pad_lfo_d = .05f + .5f * T.pd_drift;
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
            static const float IV[6] = { 1.4983f, 1.3348f, 2.f, 1.0058f, 1.1892f, 1.7818f };   /* 5th 4th oct unison m3 m7 */
            float f0 = mtof(36.f + T.key), f1 = f0 * IV[T.dr_int % 6];
            drone_ph[0] += f0 * inv; if (drone_ph[0] >= 1) drone_ph[0] -= 1;
            drone_ph[1] += f1 * inv; if (drone_ph[1] >= 1) drone_ph[1] -= 1;
            float dep = .25f + .67f * T.dr_breath, brate = exp2_f((T.dr_breath - .45f) * 4.f) * grav_lfo * (0.5f + T.evolve);
            float col = clampf(T.dr_color - .25f * gm, 0.f, 1.f);
            for (int h = 0; h < 6; h++) {
                drone_lfo[h] += HR[h] * inv * brate; if (drone_lfo[h] >= 1) drone_lfo[h] -= 1;
                float cw = lerpf(1.2f - .2f * h, .4f + .5f * h, col) / (.8f + .15f * h);   /* COLOR: dark .. bright */
                float a = HA[h] * cw * (1.f - dep + dep * (0.5f + 0.5f * sin01(drone_lfo[h])));
                dn += a * (sin01(drone_ph[0] * H[h]) + 0.6f * sin01(drone_ph[1] * H[h]));
            }
            if (gm > 0) dn += sin01(drone_ph[0] * .5f) * gm * .7f;   /* heavy: a sub an octave below */
            dn *= 0.13f * lvl[L_DRONE];
        }

        /* ---- pads ---- */
        float pd = 0;
        pad_lfo += pad_lfo_inc; if (pad_lfo >= 1) pad_lfo -= 1;
        float pg = pad_g * (1.f - pad_lfo_d * (.5f - .5f * sin01(pad_lfo)));   /* stays above zero */
        for (int v = 0; v < NPAD; v++) {
            pad_t *p = &PAD[v];
            p->amp += (p->tgt - p->amp) * p->ac;
            if (p->amp < 1e-4f && !p->on) continue;
            float dt = p->f * inv;
            p->ph += dt * (1.f + pad_det); if (p->ph >= 1) p->ph -= 1;
            p->ph2 += dt * (1.f - pad_det); if (p->ph2 >= 1) p->ph2 -= 1;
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
            float clo = 250.f * exp2_f(T.cm_tune * 3.f);                   /* TUNE: the radio's band */
            comms_fc = clampf(comms_fc + comms_fv * inv, clo, clo * 6.4f);
            svf_out o = svf_run(&comms_f, rng_b(&R), svf_g(comms_fc, sr), 0.25f);
            cm = o.bp * comms_amp * 0.16f * 2.f * T.cm_static;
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
        if (brm_env > 1e-4f) {                       /* the hit at ignition: low brass, a sub boom */
            float f = mtof(24.f + T.key + 12.f);
            static const float BR[3] = { 1.f, 2.f, 1.4983f };
            float s = 0;
            for (int v = 0; v < 3; v++) { brm_ph[v] += f * BR[v] * inv; if (brm_ph[v] >= 1) brm_ph[v] -= 1; s += saw_blep(brm_ph[v], f * BR[v] * inv); }
            float e = brm_env; brm_env *= dcoef(1.4f);
            svf_out o = svf_run(&brm_f, s, svf_g(120.f + 1700.f * e * e, sr), .5f);
            brm_sub += f * .5f * inv; if (brm_sub >= 1) brm_sub -= 1;
            ig += tanh_f(o.lp * 2.2f) * e * .42f + sin01(brm_sub) * e * e * .55f;
        }
        T.ignite_env = ign_env > brm_env ? ign_env : brm_env;

        /* ---- liftoff: endless shepard riser ---- */
        float lf = 0;
        lift_amt += ((T.liftoff ? 1.f : 0.f) - lift_amt) * 0.00003f;
        if (lift_amt > 1e-3f) {
            lift_pos += inv / (bar_sec * 2.f); if (lift_pos >= 1) lift_pos -= 1;
            if ((i & 31) == 0)                      /* the partials' pitch and loudness move slowly: every 32 samples */
                for (int k2 = 0; k2 < 8; k2++) {
                    float oct = (float)k2 + lift_pos;
                    float x = (oct - 4.f) * (1.f / 1.7f);
                    lift_inc[k2] = 32.f * exp2_f(oct) * inv; lift_a[k2] = exp2_f(-1.4427f * x * x);
                }
            for (int k2 = 0; k2 < 8; k2++) {
                lift_ph[k2] += lift_inc[k2]; if (lift_ph[k2] >= 1) lift_ph[k2] -= 1;
                lf += sin01(lift_ph[k2]) * lift_a[k2];
            }
            lf *= 0.11f * lift_amt;
        }
        T.liftoff_amt = lift_amt;

        /* ---- keys ---- */
        float ksL = 0, ksR = 0;
        if (i == 0) {                                   /* the envelope's rates, once per block */
            float A, Dd, Rr;
            switch (T.patch) {
            case 0: A = .3f; Dd = .4f; Rr = T.release * 1.3f; break;
            case 1: A = .8f; Dd = .6f; Rr = T.release * 1.8f; break;
            case 2: A = .002f; Dd = 3.5f; Rr = T.release * 2.f; break;
            case PATCH_PAD: A = .7f; Dd = 1.f; Rr = T.release * 2.5f; break;
            default: A = .9f; Dd = 1.f; Rr = T.release * 2.f; break;
            }
            kenv_att = inv / A; kenv_dec = 3.f * inv / Dd; kenv_rel = dcoef(Rr * .4f);
            kenv_bell = dcoef(1.8f); cv_rel = dcoef(.25f);
        }
        kv_lfo += 5.1f * inv; if (kv_lfo >= 1) kv_lfo -= 1;
        float vib = sin01(kv_lfo);
        static float kv_slow; kv_slow += .75f * inv; if (kv_slow >= 1) kv_slow -= 1;
        float slow = sin01(kv_slow);
        for (int v = 0; v < NKV; v++) {
            key_t *k = &K[v]; if (!k->gate && k->amp < 1e-5f) continue;
            if (v >= voice_cap && !k->gate) k->amp *= .995f;          /* over the CPU guard's cap: fade out fast */
            float A, Dd, S, Rr; (void)Rr;
            switch (T.patch) {
            case 0: A = .3f; Dd = .4f; S = 1.f; Rr = T.release * 1.3f; break;      /* organ: a slow swell */
            case 1: A = .8f; Dd = .6f; S = .9f; Rr = T.release * 1.8f; break;      /* choir: fades in from far */
            case 2: A = .002f; Dd = 3.5f; S = 0.f; Rr = T.release * 2.f; break;    /* golden record: rings out */
            case PATCH_PAD: A = .7f; Dd = 1.f; S = 1.f; Rr = T.release * 2.5f; break; /* van-allen chorus */
            default: A = .9f; Dd = 1.f; S = 1.f; Rr = T.release * 2.f; break;      /* nebula strings */
            }
            if (k->gate) {
                if (k->stage == 0) { k->amp += kenv_att; if (k->amp >= 1) { k->amp = 1; k->stage = 1; } }
                else k->amp += (S - k->amp) * kenv_dec;
            } else k->amp *= kenv_rel;
            (void)A; (void)Dd;
            float s = 0;
            switch (T.patch) {
            case 0: {   /* SATURN ORGAN: dark. Sub and fifth-heavy drawbars, a slow leslie, a closed low-pass */
                float dt = k->f * (1.f + slow * .0012f) * inv;
                k->ph += dt * .5f; if (k->ph >= 1) k->ph -= 1;          /* ph runs at the sub-octave */
                static const float H[6] = { 1, 2, 3, 4, 6, 8 }, HA[6] = { .85f, 1, .55f, .4f, .12f, .06f };
                for (int h = 0; h < 6; h++) s += sin01(k->ph * H[h]) * HA[h];
                svf_out f = svf_run(&k->flt, s, svf_g(380.f + 1500.f * T.tone * T.tone, sr), .9f);
                s = f.lp * .3f * (1.f - .12f * (.5f + .5f * slow)); break; }
            case 1: {   /* VOYAGER CHOIR: alien. Vowels morphing on their own, ring-modulated, pitch drifting */
                float mo = sin01(k->mph);                               /* each voice's own slow vowel cycle */
                k->mph += (.05f + .02f * (v & 3)) * inv; if (k->mph >= 1) k->mph -= 1;
                float drift = 1.f + sin01(k->mph * 3.f + .3f) * .009f + vib * .006f;
                float dt = k->f * drift * inv;
                k->ph += dt; if (k->ph >= 1) k->ph -= 1;
                k->ph2 += dt * 1.0071f; if (k->ph2 >= 1) k->ph2 -= 1;
                k->ph3 += dt * 1.4983f; if (k->ph3 >= 1) k->ph3 -= 1;   /* a fifth above, quietly */
                float o = saw_blep(k->ph, dt) + saw_blep(k->ph2, dt) + .4f * saw_blep(k->ph3, dt * 1.4983f);
                float u = .5f + .5f * mo;                                /* from "oo" to "ee" */
                float F1 = lerpf(300.f, 280.f, u) + 400.f * (1.f - u) * (1.f - u) * T.tone;
                float F2 = lerpf(780.f, 2300.f, u * u);
                svf_out f1 = svf_run(&k->flt, o, svf_g(F1 + 120.f * T.tone, sr), .12f);
                svf_out f2 = svf_run(&k->f2, o, svf_g(F2, sr), .14f);
                svf_out f3 = svf_run(&k->f3, o, svf_g(3200.f - 500.f * u, sr), .2f);
                float x = (f1.bp + f2.bp * .8f + f3.bp * .3f) * .13f;
                s = x * (.7f + .3f * sin01(k->ph * 2.71f + mo));          /* a touch of ring modulation */
                break; }
            case 2: {   /* GOLDEN RECORD: glass bell with a shimmer an octave up */
                float dt = k->f * inv;
                k->ph += dt; if (k->ph >= 1) k->ph -= 1;
                k->mph += dt * 3.5f; if (k->mph >= 1) k->mph -= 1;
                k->ph2 += dt * 2.003f; if (k->ph2 >= 1) k->ph2 -= 1;
                k->ph3 += dt * 4.011f; if (k->ph3 >= 1) k->ph3 -= 1;
                k->idx *= kenv_bell;
                s = sin01(k->ph + sin01(k->mph) * k->idx * (.15f + .35f * T.tone)) * .5f
                  + sin01(k->ph2) * .2f * (.6f + .4f * vib) + sin01(k->ph3) * .07f * k->idx; break; }
            case PATCH_PAD: {   /* VAN-ALLEN CHORUS: radiation-belt chorus waves (NASA EMFISIS), looped, pitched */
                if (!TQB_PAD.n) break;
                float x = k->s0 + (k->s1 - k->s0) * k->sfrac;
                k->sfrac += CLIP_SR * k->f * (1.f / 261.63f) * (1.f + vib * .002f) * inv;   /* C4 plays it as recorded */
                while (k->sfrac >= 1.f) { k->sfrac -= 1.f; k->s0 = k->s1; k->s1 = pad_decode(k); }
                svf_out f = svf_run(&k->flt, x, svf_g(700.f + 5000.f * T.tone * T.tone, sr), .8f);
                s = f.lp * 2.2f; break; }
            default: {  /* NEBULA STRINGS: three slow detuned saws */
                float dt = k->f * inv;
                k->ph += dt; if (k->ph >= 1) k->ph -= 1;
                k->ph2 += dt * 1.0052f; if (k->ph2 >= 1) k->ph2 -= 1;
                k->ph3 += dt * .9948f; if (k->ph3 >= 1) k->ph3 -= 1;
                float o = saw_blep(k->ph, dt) + saw_blep(k->ph2, dt) + saw_blep(k->ph3, dt);
                svf_out f = svf_run(&k->flt, o, svf_g(key_cut * .45f * (.85f + .15f * vib), sr), .9f);
                s = f.lp * .22f; break; }
            }
            s *= k->amp;
            ksL += s * (1.f - k->pan); ksR += s * (1.f + k->pan);
            if (!k->gate && k->amp < 1e-5f) k->on = 0;
        }
        /* sound bites */
        float bR = 0, bC = 0;
        for (int v = 0; v < NCV; v++) {
            cv_t *c = &CV[v]; if (!c->on) continue;
            if (c->wait > 0) { c->wait--; continue; }
            float x = c->s0 + (c->s1 - c->s0) * c->frac;
            c->frac += c->rate * CLIP_SR * inv;
            while (c->frac >= 1.f) { c->frac -= 1.f; c->s0 = c->s1; c->s1 = cv_decode(c); }
            if (!c->gate) c->amp *= cv_rel;
            x *= c->gain * c->amp;
            if (c->radio) bR += x * (c->radio == 2 ? .7f : 1.f); else bC += x;
            if (c->i >= c->c->n && c->frac < c->rate && c->s1 == 0.f) {
                c->on = 0; if (c->radio == 1) { blip(2475.f, .18f, .4f); T.last_quindar = 0; }
            } else if (c->amp < 1e-4f) c->on = 0;
        }
        float bites = 0;
        if (bR != 0.f || bC != 0.f) {
            svf_out h = svf_run(&rad_hp, bR, svf_g(380.f, sr), .9f);
            svf_out l = svf_run(&rad_lp, h.hp, svf_g(2700.f, sr), .8f);
            float r = tanh_f(l.lp * 2.4f) * .55f + rng_b(&R) * absf(l.lp) * .08f;   /* a radio link: narrow, driven, a bit dirty */
            svf_out cl = svf_run(&cln_lp, bC, svf_g(3600.f, sr), .7f);
            bites = (r + cl.lp * .9f) * (0.4f + 0.6f * lvl[L_KEYS]);
        }
        float ks = (ksL + ksR) * .5f * lvl[L_KEYS] * 0.55f;
        ksL *= lvl[L_KEYS] * 0.55f; ksR *= lvl[L_KEYS] * 0.55f;

        /* ---- sends ---- */
        rsend += dn * .55f + pd * .7f + pl * .45f + cm * .5f + ks * (T.patch == 2 || T.patch == PATCH_PAD ? .85f : .65f) + ig * .55f + lf * .6f + bites * .45f;
        dsend += pl * .38f + ks * T.echo + cm * .2f + bites * .3f;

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
        float pump = 1.f - kduck;
        bs *= pump; dn *= .4f + .6f * pump; pd *= .55f + .45f * pump;
        float dry = dr + bs + dn + pd + pl + cm + ig + lf + bites;
        float wet = T.space * 1.3f;
        float mL = dry + ksL + rvL * wet + eL * .8f, mR = dry + ksR + rvR * wet + eR * .8f;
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
        a = absf(ks) + absf(bites); if (a > peak[L_KEYS]) peak[L_KEYS] = a;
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
