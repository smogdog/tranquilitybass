/* TRANQUILITY BASS — the firmware's public contract. This is all a board layer
 * (the FM-1 app, the browser glue, the test harness) needs to include. */
#ifndef TQB_API_H
#define TQB_API_H
#include <stdint.h>

#define TQB_VERSION "0.7.0"

enum { TQ_IN_KEY = 0, TQ_IN_BTN = 1, TQ_IN_ENC = 2, TQ_IN_POT = 3 };   /* POT: MASTER volume, 0..1000 */
/* encoders -> FM-1 panel: KNOB1-4, SELECT, PRESETS, ALGORITHM */
enum { TQ_ENC_K1, TQ_ENC_K2, TQ_ENC_K3, TQ_ENC_K4, TQ_ENC_DIAL, TQ_ENC_TEMPO, TQ_ENC_SPACE, TQ_ENC_N };
/* function buttons -> FM-1 panel:
 * PLAY=PLAY/STOP  FILL=REC  IGNITE=ENV  LIFTOFF=LFO  MISSION=HOME  BEAT=SEQ
 * ORBIT=FX  KEYS=EDIT  MIX=GLO  SHIFT=SEL  SAVE=SAVE  RESEED=ARP  OCT-/OCT+ */
enum {
    TQ_BTN_PLAY, TQ_BTN_FILL, TQ_BTN_IGNITE, TQ_BTN_LIFTOFF,
    TQ_BTN_MISSION, TQ_BTN_BEAT, TQ_BTN_ORBIT, TQ_BTN_KEYS,
    TQ_BTN_MIX, TQ_BTN_SHIFT, TQ_BTN_SAVE, TQ_BTN_RESEED,
    TQ_BTN_OCTDN, TQ_BTN_OCTUP, TQ_BTN_N
};
/* fw_state() bits */
#define TQ_ST_PLAYING 1
#define TQ_ST_ARMED   2
#define TQ_ST_LIFTOFF 4
#define TQ_ST_LOCK    8
#define TQ_ST_PAGE(s) (((s) >> 4) & 7)
#define TQ_ST_SHIFT   128
#define TQ_ST_FILL    256
#define TQ_ST_BOOT    512

void fw_init(float sr);
void fw_audio(float *L, float *R, int n);        /* audio interrupt */
void fw_input(int type, int id, int value);      /* keys 0..26 from F3, buttons, encoder deltas, pot */
void fw_ui_tick(void);                           /* once per screen frame (~30 fps): animation clocks */
void fw_draw_band(uint16_t *band, int y0, int h);/* draw rows y0..y0+h-1 of the 240x240 screen, RGB565 native */
void fw_draw(uint16_t *fb);                      /* fw_ui_tick + the whole screen into a 240x240 framebuffer */
int  fw_state(void);
uint32_t fw_key_leds(void);                      /* keys to light (bit k = key k) */
void fw_say(const char *a, const char *b);       /* a message on screen */
/* SAVE: the firmware asks (fw_take_save), the board writes the blob to its storage and loads it at boot */
#define TQB_BLOB_MAX 1024
void fw_set_load(int pct);                       /* the audio load in % (the board, ~30x a second) */
int  fw_take_save(void);                         /* 1 once after SAVE was pressed */
int  fw_save_blob(uint8_t *dst, int max);        /* bytes written */
int  fw_load_blob(const uint8_t *src, int n);    /* 1 = loaded */
#endif
