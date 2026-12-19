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
#include "tqb_api.h"

/* every global gets a tqb_ prefix at link time, so nothing collides with a platform */
#define T            tqb_state
#define g_sr         tqb_sr
#define g_sin        tqb_sin
#define dsp_init     tqb_dsp_init
#define kit_name     tqb_kit_name
#define pattern_name tqb_pattern_name
#define scale_name   tqb_scale_name
#define patch_name   tqb_patch_name
#define note_name    tqb_note_name
#define chord_quality tqb_chord_quality
#define chord_root   tqb_chord_root
#define load_pattern tqb_load_pattern
#define engine_init  tqb_engine_init
#define engine_note  tqb_engine_note
#define engine_ignite tqb_engine_ignite
#define engine_reseed tqb_engine_reseed
#define engine_seed tqb_engine_seed
#define n_kits       tqb_n_kits
#define n_patterns   tqb_n_patterns
#define n_scales     tqb_n_scales
#define n_patches    tqb_n_patches
#define toast        tqb_toast
#define drum_level   tqb_drum_level
#define kit_crunch   tqb_kit_crunch
#define key_sounding tqb_key_sounding
#define in_scale     tqb_in_scale
#define key_is_white tqb_key_is_white
#define engine_bite  tqb_engine_bite
#define n_bites      tqb_n_bites
#define bite_name    tqb_bite_name
#define bite_active  tqb_bite_active
#define kit_is_break tqb_kit_is_break
#define bank_sync    tqb_bank_sync
#define revert_pattern tqb_revert_pattern
#define bank_pack    tqb_bank_pack
#define bank_unpack  tqb_bank_unpack

/* big buffers: the FM-1's .pool RAM region (fm1.toml o2_cflags -DTQB_DEVICE) */
#if defined(TQB_DEVICE) && !defined(PLAT_HOST)
#define TQB_POOL __attribute__((section(".pool")))
#else
#define TQB_POOL
#endif

#include "dsp.h"

#define SCR 240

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
    float master;                  /* MASTER pot */
    int bite;                      /* last sound bite fired: the one CAPCOM VOX pitches */
    int save_req;
    int load, voices;              /* the audio load (board), key voices allowed */
    /* ORBIT: the generative layers' own controls (SELECT picks the layer, KNOB2-4 shape it) */
    int orb_focus;                 /* 0 drone, 1 pads, 2 pulse, 3 comms */
    int dr_int, pl_rate;           /* drone's second note (interval), pulse rate */
    float dr_color, dr_breath;     /* drone: dark..bright drawbars, how much and how fast it breathes */
    float pd_drift, pd_swell;      /* pads: detune and filter wander, how slowly chords fade in and out */
    float pl_dens, pl_timbre;      /* pulse: how many notes, soft..glass..metal */
    float cm_static, cm_chatter, cm_tune;   /* comms: noise, how often voices and blips come, the radio's band */
    float gravity;                 /* ALGORITHM on ORBIT: light (airy, bright, long space) .. heavy (dark, slow, deep) */                  /* SAVE pressed: the board layer writes fw_save_blob to flash */              /* frames since a quindar tone, for the lamp */
} tqb_t;

extern tqb_t T;
extern float g_sr;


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
void engine_seed(uint32_t seed);
int  n_kits(void), n_patterns(void), n_scales(void), n_patches(void);
void toast(const char *s);
float drum_level(int v);
float kit_crunch(int k);
int key_sounding(int idx);
int in_scale(int semi);
int key_is_white(int idx);
void engine_bite(int i, int drift);
int n_bites(void);
const char *bite_name(int i);
int bite_active(int i);
int kit_is_break(int k);
void bank_sync(void);
void revert_pattern(void);
int bank_pack(uint8_t *dst, int max);
void bank_unpack(const uint8_t *src, int npat);

/* the browser build has no libc: tiny replacements (web/build.sh -DTQB_FREESTANDING) */
#if defined(TQB_FREESTANDING)
void *memset(void *d, int c, unsigned long n);
void *memcpy(void *d, const void *s, unsigned long n);
#elif defined(TQB_DEVICE) && !defined(PLAT_HOST)
void *memset(void *d, int c, unsigned n);          /* felucca-bsp's chip/libc.c */
#else
#include <string.h>
#endif

#endif
