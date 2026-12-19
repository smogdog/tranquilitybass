/* TRANQUILITY BASS — boot, state and controls */
#include "tqb.h"

static void key_tables(void);

void toast(const char *s) {
    int i = 0; for (; s[i] && i < 23; i++) T.toast[i] = s[i];
    T.toast[i] = 0; T.toast_t = 45;
}

/* small int -> text helpers (no printf on the device) */
static char *put_s(char *p, const char *s) { while (*s) *p++ = *s++; *p = 0; return p; }
static char *put_i(char *p, int v) {
    char b[12]; int n = 0; if (v < 0) { *p++ = '-'; v = -v; }
    do { b[n++] = (char)('0' + v % 10); v /= 10; } while (v);
    while (n) *p++ = b[--n]; *p = 0; return p;
}
static void toast_kv(const char *k, const char *v) { char b[24]; char *p = put_s(b, k); p = put_s(p, " "); put_s(p, v); toast(b); }
static void toast_ki(const char *k, int v, const char *unit) { char b[24]; char *p = put_s(b, k); p = put_s(p, " "); p = put_i(p, v); put_s(p, unit); toast(b); }

void fw_init(float sr) {
    g_sr = sr;
    memset(&T, 0, sizeof T);
    T.bpm = 98; T.swing = 0.28f; T.key = 2; T.scale = 0; T.chord_bars = 2; T.evolve = 0.45f;
    T.seed = 0x5EED1969u; T.kit = 0; T.crunch = kit_crunch(0);
    load_pattern(11);                       /* FUNKY CAPCOM on the BREAKS kit */
    T.lvl[L_DRUMS] = .85f; T.lvl[L_BASS] = .7f; T.lvl[L_DRONE] = .5f; T.lvl[L_PADS] = .55f;
    T.lvl[L_PULSE] = .4f; T.lvl[L_COMMS] = .3f; T.lvl[L_KEYS] = .75f;
    T.space = .5f; T.space_size = .6f; T.drive = .2f;
    T.patch = 0; T.octave = 0; T.lock = 1; T.tone = .55f; T.release = 1.f; T.echo = .3f;
    T.pad_tone = .5f; T.page = PG_MISSION; T.boot = 90;
    T.dr_int = 0; T.dr_color = .5f; T.dr_breath = .45f; T.pd_drift = .35f; T.pd_swell = .35f;
    T.pl_dens = .55f; T.pl_rate = 1; T.pl_timbre = .3f; T.cm_static = .5f; T.cm_chatter = .4f; T.cm_tune = .4f;
    T.gravity = .5f;
    T.master = 0.9f;
    key_tables();
    engine_init();
}

static float nudge(float v, int d, float step) { return clampf(v + d * step, 0.f, 1.f); }
static int wrap(int v, int n) { return ((v % n) + n) % n; }

/* 27 keys, F..G as on the FM-1: the 16 lower (white) keys are the 16 steps,
 * the 11 upper (black) keys pick voices etc. */
static int key_white_ix[NKEYS], key_black_ix[NKEYS];
int key_is_white(int idx) { static const int W[12] = { 1,0,1,0,1,1,0,1,0,1,0,1 }; return W[(idx + 5) % 12]; }
static void key_tables(void) {
    int w = 0, b = 0;
    for (int i = 0; i < NKEYS; i++) {
        if (key_is_white(i)) { key_white_ix[i] = w++; key_black_ix[i] = -1; }
        else { key_black_ix[i] = b++; key_white_ix[i] = -1; }
    }
}
static int white_index(int idx) { return key_white_ix[idx]; }
static int black_index(int idx) { return key_black_ix[idx]; }
static const char *VOICE_NAME[D_N] = { "KICK", "SNARE", "CLAP", "CL HAT", "OP HAT", "TOM", "COWBELL", "RIM" };

static void beat_key(int idx) {
    int w = white_index(idx);
    if (w >= 0 && w < NSTEP) {
        uint8_t *c = &T.pat[T.dvoice][w];
        *c = *c == 0 ? 1 : *c == 1 ? 2 : 0;     /* off -> on -> accent -> off */
        T.dcursor = w;
        return;
    }
    int b = black_index(idx);
    if (b >= 0 && b < D_N) { T.dvoice = b; toast(VOICE_NAME[b]); return; }
    if (b == 8) { for (int s = 0; s < NSTEP; s++) T.pat[T.dvoice][s] = 0; toast("ROW CLEARED"); return; }
    if (b == 9 || b == 10) {
        load_pattern(wrap(T.pattern + (b == 9 ? -1 : 1), n_patterns()));
        toast(pattern_name(T.pattern));
    }
}

static void mutate_beat(void) {
    /* SHIFT+RESEED: nudge the groove, keep its spine */
    for (int v = 0; v < D_N; v++) for (int s = 0; s < NSTEP; s++) {
        uint32_t r = (T.seed = T.seed * 1664525u + 1013904223u) >> 16;
        if (v == D_KICK && (s == 0)) continue;
        if (v == D_SNARE && (s == 4 || s == 12)) continue;
        if ((r & 63) < 4) T.pat[v][s] = T.pat[v][s] ? 0 : (v == D_SNARE ? 3 : 1);
    }
    toast("BEAT MUTATED");
}

void fw_input(int type, int id, int val) {
    if (T.boot > 0 && (type == TQ_IN_BTN || type == TQ_IN_ENC)) T.boot = 0;
    if (type == TQ_IN_KEY) {
        if (id < 0 || id >= NKEYS) return;
        T.held[id] = val;
        if (T.page == PG_BEAT) { if (val) beat_key(id); return; }
        if (!key_is_white(id)) { if (val) engine_bite(black_index(id), 0); return; }   /* upper keys: mission bites */
        engine_note(id, val);
        return;
    }
    if (type == TQ_IN_POT) { T.master = clampf(val / 1000.f, 0.f, 1.f); return; }
    if (type == TQ_IN_BTN) {
        if (id == TQ_BTN_SHIFT) { T.shift = val; return; }
        if (id == TQ_BTN_FILL) { T.fill_held = val; return; }
        if (!val) return;
        switch (id) {
        case TQ_BTN_PLAY:
            if (T.shift) { T.bar = 0; T.met = 0; toast("MET RESET"); break; }
            if (T.playing || T.armed) { T.playing = 0; T.armed = 0; toast("BEAT HOLD"); }
            else { T.armed = 1; toast("BEAT GO"); }
            break;
        case TQ_BTN_IGNITE: engine_ignite(); toast("IGNITION"); break;
        case TQ_BTN_LIFTOFF: T.liftoff = !T.liftoff; toast(T.liftoff ? "LIFTOFF" : "ENGINE CUTOFF"); break;
        case TQ_BTN_MISSION: T.page = PG_MISSION; break;
        case TQ_BTN_BEAT: T.page = PG_BEAT; break;
        case TQ_BTN_ORBIT: T.page = PG_ORBIT; break;
        case TQ_BTN_KEYS: T.page = PG_KEYS; break;
        case TQ_BTN_MIX: T.page = PG_MIX; break;
        case TQ_BTN_SAVE:
            if (T.shift) { revert_pattern(); toast("PATTERN RESTORED"); }
            else { T.save_req = 1; toast("SAVING"); }
            break;
        case TQ_BTN_RESEED:
            if (T.shift) mutate_beat();
            else { engine_reseed(); char b[24]; char *p = put_s(b, "NEW MISSION "); put_i(p, (int)(T.seed & 0xFFF)); toast(b); }
            break;
        case TQ_BTN_OCTDN: if (T.octave > -2) T.octave--; toast_ki("OCTAVE", T.octave, ""); break;
        case TQ_BTN_OCTUP: if (T.octave < 2) T.octave++; toast_ki("OCTAVE", T.octave, ""); break;
        }
        return;
    }
    if (type == TQ_IN_ENC) {
        int d = val;
        if (id == TQ_ENC_TEMPO) { T.bpm = clampf(T.bpm + d * (T.shift ? 0.1f : 1.f), 60.f, 140.f); toast_ki("TEMPO", (int)(T.bpm + .5f), " BPM"); return; }
        if (id == TQ_ENC_SPACE && T.page == PG_ORBIT) { T.gravity = nudge(T.gravity, d, .02f); toast_ki("GRAVITY", (int)(T.gravity * 100 + .5f), "%"); return; }
        if (id == TQ_ENC_SPACE) { T.space = nudge(T.space, d, .02f); toast_ki("SPACE", (int)(T.space * 100 + .5f), "%"); return; }
        switch (T.page) {
        case PG_MISSION:
            if (id == TQ_ENC_K1) { T.key = wrap(T.key + d, 12); toast_kv("KEY", note_name(T.key)); }
            if (id == TQ_ENC_K2) { T.scale = wrap(T.scale + d, n_scales()); toast(scale_name(T.scale)); }
            if (id == TQ_ENC_K3) T.evolve = nudge(T.evolve, d, .02f);
            if (id == TQ_ENC_K4) { static const int P[4] = { 1, 2, 4, 8 }; int i = 0; while (i < 3 && P[i] != T.chord_bars) i++; i = i + d; if (i < 0) i = 0; if (i > 3) i = 3; T.chord_bars = P[i]; toast_ki("PACE", T.chord_bars, " BARS"); }
            if (id == TQ_ENC_DIAL) T.pad_tone = nudge(T.pad_tone, d, .02f);
            break;
        case PG_BEAT:
            if (id == TQ_ENC_K1) T.dvoice = wrap(T.dvoice + d, D_N);
            if (id == TQ_ENC_K2) { T.kit = wrap(T.kit + d, n_kits()); T.crunch = kit_crunch(T.kit); toast(kit_name(T.kit)); }
            if (id == TQ_ENC_K3) T.swing = nudge(T.swing, d, .02f);
            if (id == TQ_ENC_K4) T.crunch = nudge(T.crunch, d, .02f);
            if (id == TQ_ENC_DIAL) { load_pattern(wrap(T.pattern + d, n_patterns())); toast(pattern_name(T.pattern)); }
            break;
        case PG_ORBIT:
            if (id == TQ_ENC_DIAL) {
                static const char *LN[4] = { "DRONE", "PADS", "PULSE", "COMMS" };
                T.orb_focus = wrap(T.orb_focus + (d > 0 ? 1 : -1), 4); toast(LN[T.orb_focus]);
            }
            if (id == TQ_ENC_K1) { int l = L_DRONE + T.orb_focus; T.lvl[l] = nudge(T.lvl[l], d, .02f); }
            if (id >= TQ_ENC_K2 && id <= TQ_ENC_K4) {
                int k = id - TQ_ENC_K2;
                switch (T.orb_focus) {
                case 0: if (k == 0) T.dr_int = wrap(T.dr_int + (d > 0 ? 1 : -1), 6);
                        if (k == 1) T.dr_color = nudge(T.dr_color, d, .02f);
                        if (k == 2) T.dr_breath = nudge(T.dr_breath, d, .02f); break;
                case 1: if (k == 0) T.pad_tone = nudge(T.pad_tone, d, .02f);
                        if (k == 1) T.pd_drift = nudge(T.pd_drift, d, .02f);
                        if (k == 2) T.pd_swell = nudge(T.pd_swell, d, .02f); break;
                case 2: if (k == 0) T.pl_dens = nudge(T.pl_dens, d, .02f);
                        if (k == 1) { T.pl_rate += d > 0 ? 1 : -1; if (T.pl_rate < 0) T.pl_rate = 0; if (T.pl_rate > 3) T.pl_rate = 3; }
                        if (k == 2) T.pl_timbre = nudge(T.pl_timbre, d, .02f); break;
                default: if (k == 0) T.cm_static = nudge(T.cm_static, d, .02f);
                        if (k == 1) T.cm_chatter = nudge(T.cm_chatter, d, .02f);
                        if (k == 2) T.cm_tune = nudge(T.cm_tune, d, .02f); break;
                }
            }
            break;
        case PG_KEYS:
            if (id == TQ_ENC_K1) { T.patch = wrap(T.patch + d, n_patches()); toast(patch_name(T.patch)); }
            if (id == TQ_ENC_K2) T.tone = nudge(T.tone, d, .02f);
            if (id == TQ_ENC_K3) T.release = clampf(T.release + d * .05f, .05f, 4.f);
            if (id == TQ_ENC_K4) T.echo = nudge(T.echo, d, .02f);
            if (id == TQ_ENC_DIAL) { T.lock = d > 0; toast(T.lock ? "SCALE LOCK ON" : "CHROMATIC"); }
            break;
        case PG_MIX:
            if (id == TQ_ENC_K1) T.lvl[L_DRUMS] = nudge(T.lvl[L_DRUMS], d, .02f);
            if (id == TQ_ENC_K2) T.lvl[L_BASS] = nudge(T.lvl[L_BASS], d, .02f);
            if (id == TQ_ENC_K3) T.lvl[L_KEYS] = nudge(T.lvl[L_KEYS], d, .02f);
            if (id == TQ_ENC_K4) T.drive = nudge(T.drive, d, .02f);
            if (id == TQ_ENC_DIAL) T.space_size = nudge(T.space_size, d, .02f);
            break;
        }
    }
}

int fw_state(void) {
    return (T.playing ? TQ_ST_PLAYING : 0) | (T.armed ? TQ_ST_ARMED : 0) | (T.liftoff ? TQ_ST_LIFTOFF : 0) | (T.lock ? TQ_ST_LOCK : 0)
         | (T.page << 4) | (T.shift ? TQ_ST_SHIFT : 0) | (T.fill_held ? TQ_ST_FILL : 0) | (T.boot > 0 ? TQ_ST_BOOT : 0);
}

/* key lights: on the BEAT page the lower keys show the selected voice's steps, the playhead flips its key, and the
 * upper key of the selected voice is lit; elsewhere the held keys */
uint32_t fw_key_leds(void) {
    uint32_t m = 0;
    if (T.page == PG_BEAT) {
        for (int i = 0; i < NKEYS; i++) {
            int w = key_white_ix[i], b = key_black_ix[i];
            if (w >= 0 && w < NSTEP) {
                int on = T.pat[T.dvoice][w] != 0;
                if (T.playing && w == T.step) on = !on;
                if (on) m |= 1u << i;
            }
            if (b == T.dvoice) m |= 1u << i;
        }
    } else {
        for (int i = 0; i < NKEYS; i++) if (T.held[i]) m |= 1u << i;
    }
    return m;
}

void fw_say(const char *a, const char *b) {
    char t[24]; int n = 0;
    while (a && *a && n < 22) t[n++] = *a++;
    if (b && *b && n < 21) { t[n++] = ' '; while (*b && n < 23) t[n++] = *b++; }
    t[n] = 0; toast(t);
}

/* ---- SAVE: everything that makes a mission, plus the edited beats ---- */
#define BLOB_MAGIC 0x31425154u   /* "TQB1" */
typedef struct {
    uint32_t magic; uint16_t version, npat;
    float bpm, swing, crunch, evolve, space, space_size, drive, tone, release, echo, pad_tone;
    float lvl[L_N];
    uint8_t kit, pattern, key, scale, chord_bars, patch, lock, pad;
    int8_t octave, pad2[3];
    uint32_t seed;
} blob_t;

#define EXT_MAGIC 0x3242524Fu   /* "ORB2" */
typedef struct { uint32_t magic; uint8_t dr_int, pl_rate, pad[2]; float f[10]; } ext_t;

int fw_take_save(void) { int r = T.save_req; T.save_req = 0; return r; }

int fw_save_blob(uint8_t *dst, int max) {
    blob_t b; memset(&b, 0, sizeof b);
    if (max < (int)sizeof b) return 0;
    b.magic = BLOB_MAGIC; b.version = 1;
    b.bpm = T.bpm; b.swing = T.swing; b.crunch = T.crunch; b.evolve = T.evolve; b.space = T.space;
    b.space_size = T.space_size; b.drive = T.drive; b.tone = T.tone; b.release = T.release; b.echo = T.echo;
    b.pad_tone = T.pad_tone;
    for (int i = 0; i < L_N; i++) b.lvl[i] = T.lvl[i];
    b.kit = (uint8_t)T.kit; b.pattern = (uint8_t)T.pattern; b.key = (uint8_t)T.key; b.scale = (uint8_t)T.scale;
    b.chord_bars = (uint8_t)T.chord_bars; b.patch = (uint8_t)T.patch; b.lock = (uint8_t)T.lock; b.octave = (int8_t)T.octave;
    b.seed = T.seed;
    int n = bank_pack(dst + sizeof b, max - (int)sizeof b);
    if (!n) return 0;
    b.npat = (uint16_t)(n / (D_N * 4));
    memcpy(dst, &b, sizeof b);
    int len = (int)sizeof b + n;
    ext_t e; memset(&e, 0, sizeof e);
    if (len + (int)sizeof e <= max) {
        e.magic = EXT_MAGIC; e.dr_int = (uint8_t)T.dr_int; e.pl_rate = (uint8_t)T.pl_rate;
        e.f[0] = T.dr_color; e.f[1] = T.dr_breath; e.f[2] = T.pd_drift; e.f[3] = T.pd_swell; e.f[4] = T.pl_dens;
        e.f[5] = T.pl_timbre; e.f[6] = T.cm_static; e.f[7] = T.cm_chatter; e.f[8] = T.cm_tune; e.f[9] = T.gravity;
        memcpy(dst + len, &e, sizeof e); len += (int)sizeof e;
    }
    return len;
}

int fw_load_blob(const uint8_t *src, int n) {
    blob_t b;
    if (n < (int)sizeof b) return 0;
    memcpy(&b, src, sizeof b);
    if (b.magic != BLOB_MAGIC || b.version != 1 || n < (int)sizeof b + b.npat * D_N * 4) return 0;
    T.bpm = clampf(b.bpm, 60, 140); T.swing = clampf(b.swing, 0, 1); T.evolve = clampf(b.evolve, 0, 1);
    T.space = clampf(b.space, 0, 1); T.space_size = clampf(b.space_size, 0, 1); T.drive = clampf(b.drive, 0, 1);
    T.tone = clampf(b.tone, 0, 1); T.release = clampf(b.release, .05f, 4); T.echo = clampf(b.echo, 0, 1);
    T.pad_tone = clampf(b.pad_tone, 0, 1);
    for (int i = 0; i < L_N; i++) T.lvl[i] = clampf(b.lvl[i], 0, 1);
    if (b.kit < n_kits()) T.kit = b.kit;
    T.crunch = clampf(b.crunch, 0, 1);
    if (b.key < 12) T.key = b.key;
    if (b.scale < n_scales()) T.scale = b.scale;
    if (b.chord_bars == 1 || b.chord_bars == 2 || b.chord_bars == 4 || b.chord_bars == 8) T.chord_bars = b.chord_bars;
    if (b.patch < n_patches()) T.patch = b.patch;
    T.lock = b.lock != 0;
    if (b.octave >= -2 && b.octave <= 2) T.octave = b.octave;
    if (b.seed) engine_seed(b.seed);   /* the saved mission comes back too */
    if (b.pattern < n_patterns()) T.pattern = b.pattern;
    bank_unpack(src + sizeof b, b.npat);
    int at = (int)sizeof b + b.npat * D_N * 4;
    ext_t e;
    if (n >= at + (int)sizeof e) {               /* 0.8+: the ORBIT layers' controls */
        memcpy(&e, src + at, sizeof e);
        if (e.magic == EXT_MAGIC) {
            T.dr_int = e.dr_int % 6; T.pl_rate = e.pl_rate & 3;
            float *f[10] = { &T.dr_color, &T.dr_breath, &T.pd_drift, &T.pd_swell, &T.pl_dens, &T.pl_timbre,
                             &T.cm_static, &T.cm_chatter, &T.cm_tune, &T.gravity };
            for (int i = 0; i < 10; i++) *f[i] = clampf(e.f[i], 0, 1);
        }
    }
    return 1;
}
