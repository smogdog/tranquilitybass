/* SPDX-License-Identifier: CC0-1.0 */
/* TRANQUILITY BASS on fm1-base: the board layer. Part of fm1-base's unity build (after the platform: gfx.c is in
 * scope). It only translates: panel -> fw_input, audio -> fw_audio, screen bands -> lcd. The firmware is in fw/,
 * compiled as separate units (fm1.toml o2). */
#include "fw/tqb_api.h"

#define SR 44100.0f
#define BAND 40                          /* rows per band (APP_CANVAS_PX) */
#define NBANDS (240 / BAND)

/* ----------------------------------------------------------------- audio --- */
static float bufL[APP_BLOCK], bufR[APP_BLOCK];
static float gain_now;
static volatile int fw_ready;

void app_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    uint32_t i;
    float gain = (float)master_q12 / 4096.0f * 8300000.0f;   /* MASTER, as 24-bit full scale */
    if (!fw_ready || n > APP_BLOCK) {
        for (i = 0; i < 2 * n; i++)
            lr[i] = 0;
        return;
    }
    fw_audio(bufL, bufR, (int)n);
    for (i = 0; i < n; i++) {
        gain_now += (gain - gain_now) * 0.004f;               /* no click when MASTER turns */
        lr[2 * i] = (int32_t)(bufL[i] * gain_now);
        lr[2 * i + 1] = (int32_t)(bufR[i] * gain_now);
    }
}

void app_panic(void) { fw_ready = 0; }

static uint8_t blob[TQB_BLOB_MAX];

void app_init(void)
{
    int n;
    fw_init(SR);
    n = plat_store_load(OBJ_SETTINGS, blob, sizeof blob);   /* what SAVE kept */
    if (n > 0)
        fw_load_blob(blob, n);
    fw_input(TQ_IN_POT, 0, 1000);           /* MASTER is applied here, as a gain: the firmware runs at full level */
    fw_ready = 1;
}

void app_say(const char *a, const char *b) { fw_say(a, b); }

/* ----------------------------------------------------------------- panel --- */
/* printed label (plat.h B_*) -> the firmware's button */
static const uint8_t BTN_MAP[NB] = {
    [B_FX] = TQ_BTN_ORBIT, [B_SEL] = TQ_BTN_SHIFT, [B_ENV] = TQ_BTN_IGNITE, [B_LFO] = TQ_BTN_LIFTOFF,
    [B_EDIT] = TQ_BTN_KEYS, [B_GLO] = TQ_BTN_MIX, [B_HOME] = TQ_BTN_MISSION, [B_SAVE] = TQ_BTN_SAVE,
    [B_ARP] = TQ_BTN_RESEED, [B_SEQ] = TQ_BTN_BEAT, [B_PLAY] = TQ_BTN_PLAY, [B_REC] = TQ_BTN_FILL,
    [B_OCTDN] = TQ_BTN_OCTDN, [B_OCTUP] = TQ_BTN_OCTUP,
};
static const uint8_t ENC_MAP[NE] = {
    [EN_SELECT] = TQ_ENC_DIAL, [EN_ALGO] = TQ_ENC_SPACE, [EN_PRESET] = TQ_ENC_TEMPO,
    [EN_K1] = TQ_ENC_K1, [EN_K2] = TQ_ENC_K2, [EN_K3] = TQ_ENC_K3, [EN_K4] = TQ_ENC_K4,
};
static uint32_t keys_was, btn_was;

static void input(void)
{
    uint32_t keys = plat_keys(), btn = plat_buttons(), k, ch;
    int32_t e;
    ch = keys ^ keys_was;
    for (k = 0; k < NKEYS; k++)
        if (ch >> k & 1u)
            fw_input(TQ_IN_KEY, (int)k, (int)(keys >> k & 1u));
    ch = btn ^ btn_was;
    for (k = 0; k < NB; k++)
        if (ch >> k & 1u)
            fw_input(TQ_IN_BTN, BTN_MAP[k], (int)(btn >> k & 1u));
    for (k = 0; k < NE; k++)
        if ((e = plat_enc((int)k)) != 0)
            fw_input(TQ_IN_ENC, ENC_MAP[k], (int)e);
    keys_was = keys;
    btn_was = btn;
}

static void lights(void)
{
    int st = fw_state(), page = TQ_ST_PAGE(st);
    static const uint8_t PAGE_BTN[5] = {B_HOME, B_SEQ, B_FX, B_EDIT, B_GLO};
    uint32_t b = 1u << PAGE_BTN[page];
    if (st & TQ_ST_PLAYING)
        b |= 1u << B_PLAY | LED_PLAY_GREEN;
    else if ((st & TQ_ST_ARMED) && (plat_ms() / 125u) & 1u)
        b |= 1u << B_PLAY;
    if (st & TQ_ST_LIFTOFF) b |= 1u << B_LFO;
    if (st & TQ_ST_FILL) b |= 1u << B_REC;
    if (st & TQ_ST_SHIFT) b |= 1u << B_SEL;
    plat_lights(b, fw_key_leds(), 0, 0, 1);
}

void app_input_only(void) { input(); }

/* ---------------------------------------------------------------- screen --- */
static uint32_t band_hash[NBANDS];

static void draw(void)
{
    uint32_t b, i;
    fw_ui_tick();
    for (b = 0; b < NBANDS; b++) {
        uint32_t h = 2166136261u, npx = 240u * BAND;
        cv_begin(240, BAND, C_BLACK);        /* waits for the last band's DMA to finish reading cv_px */
        fw_draw_band(cv_px, (int)(b * BAND), BAND);
        for (i = 0; i < npx; i++)
            h = (h ^ cv_px[i]) * 16777619u;
        if (h == band_hash[b])
            continue;                        /* unchanged: nothing sent */
        band_hash[b] = h;
        for (i = 0; i < npx; i++)
            cv_px[i] = swap16(cv_px[i]);     /* the panel takes RGB565 big-endian */
        cv_blit(0, b * BAND);
    }
}

void app_ui_init(void)
{
    uint32_t b;
    lcd_fill(0, 0, 240, 240, C_BLACK);
    for (b = 0; b < NBANDS; b++)
        band_hash[b] = 0;
}

void app_frame(void)
{
    static uint32_t next;
    uint32_t now = plat_ms();
    input();
    lights();
    fw_set_load((int)plat_cpu_pct());
    if (fw_take_save()) {
        int n = fw_save_blob(blob, sizeof blob);
        fw_say(n > 0 && plat_store_save(OBJ_SETTINGS, blob, (uint32_t)n) == 0 ? "MISSION SAVED" : "SAVE FAILED", "");
    }
    if ((int32_t)(now - next) >= 0) {        /* the screen at ~30 fps */
        next = now + 33u;
        draw();
    }
}

#ifdef PLAT_HOST
int app_expect(const char *what, int *got)
{
    int st = fw_state();
    if (!strcmp(what, "page"))
        *got = TQ_ST_PAGE(st);
    else if (!strcmp(what, "playing"))
        *got = (st & TQ_ST_PLAYING) != 0;
    else if (!strcmp(what, "armed"))
        *got = (st & TQ_ST_ARMED) != 0;
    else if (!strcmp(what, "boot"))
        *got = (st & TQ_ST_BOOT) != 0;
    else if (!strcmp(what, "keyleds"))
        *got = (int)fw_key_leds();
    else
        return 0;
    return 1;
}
#endif
