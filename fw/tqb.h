/* TRANQUILITY BASS — custom firmware for the M-VAVE FM-1
 * 80s boom-bap drum machine + generative space ambient + playable keys.
 *
 * Platform contract (the only things a port has to provide/call):
 *   fw_init(sample_rate)          once at boot
 *   fw_audio(L, R, frames)        from the audio DMA interrupt
 *   fw_input(type, id, value)     from the key/encoder scan
 *   fw_draw(fb)                   from the main loop, ~30 fps, fb = 240x240 RGB565
 */
#ifndef TQB_H
#define TQB_H

#include <stdint.h>
#include "dsp.h"

#define TQB_VERSION "0.2.0"
#define SCR 240

/* ---- inputs ---- */
enum { IN_KEY = 0, IN_BTN = 1, IN_ENC = 2, IN_POT = 3 };   /* POT: MASTER volume, 0..1000 */
/* encoders -> FM-1 panel: KNOB1-4, SELECT, PRESETS, ALGORITHM */
enum { ENC_K1, ENC_K2, ENC_K3, ENC_K4, ENC_DIAL, ENC_TEMPO, ENC_SPACE, ENC_N };
/* function buttons -> FM-1 panel:
 * PLAY=PLAY/STOP  FILL=REC  IGNITE=ENV  LIFTOFF=LFO  MISSION=HOME  BEAT=SEQ
 * ORBIT=FX  KEYS=EDIT  MIX=GLO  SHIFT=SEL  LOCK=SAVE  RESEED=ARP  OCT-/OCT+ */
enum {
    BTN_PLAY, BTN_FILL, BTN_IGNITE, BTN_LIFTOFF,
    BTN_MISSION, BTN_BEAT, BTN_ORBIT, BTN_KEYS,
    BTN_MIX, BTN_SHIFT, BTN_LOCK, BTN_RESEED,
    BTN_OCTDN, BTN_OCTUP, BTN_N
};
#define NKEYS 27   /* the FM-1 keybed: F..G (16 lower keys + 11 upper) */

/* ---- pages ---- */
enum { PG_MISSION, PG_BEAT, PG_ORBIT, PG_KEYS, PG_MIX, PG_N };

/* ---- layers (meters, mute) ---- */
enum { L_DRUMS, L_BASS, L_DRONE, L_PADS, L_PULSE, L_COMMS, L_KEYS, L_N };

/* ---- drum voices ---- */
enum { D_KICK, D_SNARE, D_CLAP, D_CH, D_OH, D_TOM, D_BELL, D_RIM, D_N };
#define NSTEP 16

typedef struct {
    /* transport & clock */
    float bpm, swing;              /* swing 0..1 maps to 50..75 % */
    int step, bar, playing, armed;
    float met;                     /* mission elapsed time, seconds */
    /* harmony */
    int key, scale, chord_deg, next_deg, chord_bars;
    float evolve;                  /* 0..1: how restless the ambient is */
    uint32_t seed;
    /* drums */
    uint8_t pat[D_N][NSTEP];       /* 0 off, 1 on, 2 accent */
    int kit, pattern, crunch_on;
    float crunch;                  /* 0..1 */
    int dvoice, dcursor;
    int fill_held;
    /* mix (0..1) */
    float lvl[L_N];
    int mute[L_N];
    float space;                   /* reverb amount */
    float space_size;
    float drive;
    /* keys */
    int patch, octave, lock;
    float tone, release, echo;
    int held[NKEYS];
    /* ambient tone */
    float pad_tone;
    /* ui */
    int page, shift, toast_t;
    char toast[24];
    float meter[L_N];
    float scope[SCR];
    int scope_w;
    int liftoff;
    float ignite_env;
    float liftoff_amt;
    int frame;
    int boot;
    float bar_phase;               /* 0..1 position inside the bar, for animation */
    int last_quindar;
    float master;                  /* MASTER pot */              /* frames since a quindar tone, for the lamp */
} tqb_t;

extern tqb_t T;
extern float g_sr;

/* platform contract */
void fw_init(float sr);
void fw_audio(float *L, float *R, int n);
void fw_input(int type, int id, int value);
void fw_draw(uint16_t *fb);

/* engine internals shared with the UI */
const char *kit_name(int k);
const char *pattern_name(int p);
const char *scale_name(int s);
const char *patch_name(int p);
const char *note_name(int n);
int  chord_quality(int deg);   /* 0 maj, 1 min, 2 dim */
int  chord_root(int deg);      /* semitone 0..11 */
void load_pattern(int p);
void engine_init(void);
void engine_note(int note, int on);
void engine_ignite(void);
void engine_reseed(void);
int  n_kits(void), n_patterns(void), n_scales(void), n_patches(void);
void toast(const char *s);
float drum_level(int v);
float kit_crunch(int k);
int key_sounding(int idx);
int in_scale(int semi);
int key_is_white(int idx);

/* tiny libc replacements (no stdlib on either target) */
void *memset(void *d, int c, unsigned long n);
void *memcpy(void *d, const void *s, unsigned long n);

#endif
