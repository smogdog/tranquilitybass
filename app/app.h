/* SPDX-License-Identifier: CC0-1.0 */
/* TRANQUILITY BASS on fm1-base: the app's half of the contract with the platform.
 * The firmware itself lives in fw/ (plain C, shared with the browser preview). */
#pragma once
#include <stdint.h>
#include "plat.h"

#define APP_NAME "TRANQUILITY BASS"
#define APP_SPLASH_RGB RGB(255, 138, 31)
#define APP_BLOCK 256u                   /* frames per audio block: 5.8 ms at 44.1 kHz */
#define APP_CANVAS_PX (240u * 40u)       /* one band of the screen: fw/ui.c draws 40 rows at a time */

/* the store: the app's settings (later: missions and beats) and the panel calibration (the platform's) */
enum { OBJ_SETTINGS, OBJ_PANEL, OBJ_NOBJ };
#define APP_STORE_MAP {0xFC000u, 0xDC000u}

/* the contract: the platform calls these */
void app_init(void);
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12);
void app_panic(void);
void app_ui_init(void);
void app_frame(void);
void app_input_only(void);
void app_say(const char *a, const char *b);

/* the host simulator's checks: page, playing, armed, boot */
#define APP_HOST_EXPECT
int app_expect(const char *what, int *got);
