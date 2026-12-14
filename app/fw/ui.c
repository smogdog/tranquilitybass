/* TRANQUILITY BASS — 240x240 screen.
 * Look: the Apollo 11 arcade cabinet (orange phosphor, 5x7 pixel font, Bayer
 * dither) meeting a Mission Control console (GO/NO-GO lamps, green readouts). */
#include "tqb.h"

#define RGB(r, g, b) (uint16_t)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3))
static const uint16_t C_BG = RGB(0x0a, 0x06, 0x04), C_D = RGB(0x4a, 0x26, 0x08), C_M = RGB(0xa8, 0x54, 0x10),
    C_O = RGB(0xff, 0x8a, 0x1f), C_H = RGB(0xff, 0xc7, 0x7a), C_W = RGB(0xff, 0xf1, 0xd6),
    C_G = RGB(0x39, 0xff, 0x5a), C_GD = RGB(0x13, 0x55, 0x1f), C_R = RGB(0xff, 0x3b, 0x1f), C_RD = RGB(0x55, 0x12, 0x08),
    C_DD = RGB(0x24, 0x13, 0x06);

/* drawing goes into a band of rows (BY0 .. BY0+BH-1): the FM-1 has no RAM for a whole 240x240 frame,
 * so the screen is drawn band by band and only changed bands are sent */
static uint16_t *FB;
static int BY0, BH;

/* ---------- primitives ---------- */
static inline void px(int x, int y, uint16_t c) { y -= BY0; if ((unsigned)x < SCR && (unsigned)y < (unsigned)BH) FB[y * SCR + x] = c; }
static void rect(int x, int y, int w, int h, uint16_t c) {
    if (x < 0) { w += x; x = 0; }
    if (y < BY0) { h -= BY0 - y; y = BY0; }
    if (x + w > SCR) w = SCR - x;
    if (y + h > BY0 + BH) h = BY0 + BH - y;
    if (w <= 0 || h <= 0) return;
    for (int j = 0; j < h; j++) { uint16_t *p = FB + (y - BY0 + j) * SCR + x; for (int i = 0; i < w; i++) p[i] = c; }
}
static void box(int x, int y, int w, int h, uint16_t c) { rect(x, y, w, 1, c); rect(x, y + h - 1, w, 1, c); rect(x, y, 1, h, c); rect(x + w - 1, y, 1, h, c); }
static void line(int x0, int y0, int x1, int y1, uint16_t c) {
    int dx = x1 > x0 ? x1 - x0 : x0 - x1, dy = -(y1 > y0 ? y1 - y0 : y0 - y1);
    int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, err = dx + dy, n = 0;
    for (;;) { px(x0, y0, c); if ((x0 == x1 && y0 == y1) || ++n > 600) break;
        int e2 = 2 * err; if (e2 >= dy) { err += dy; x0 += sx; } if (e2 <= dx) { err += dx; y0 += sy; } }
}
static const uint8_t BAYER[16] = { 0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5 };
static void dither(int x, int y, int w, int h, int level, uint16_t c) {
    if (level <= 0) return;
    if (y < BY0) { h -= BY0 - y; y = BY0; }
    if (y + h > BY0 + BH) h = BY0 + BH - y;
    if (h <= 0) return;
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++)
        if (BAYER[((y + j) & 3) * 4 + ((x + i) & 3)] < level) px(x + i, y + j, c);
}
static void disc(int cx, int cy, int r, uint16_t c, int level) {
    if (cy + r < BY0 || cy - r >= BY0 + BH) return;
    for (int dy = -r; dy <= r; dy++) for (int dx = -r; dx <= r; dx++)
        if (dx * dx + dy * dy <= r * r + r / 2) {
            int x = cx + dx, y = cy + dy;
            if (level >= 16 || BAYER[(y & 3) * 4 + (x & 3)] < level) px(x, y, c);
        }
}
static void ring(int cx, int cy, int r, uint16_t c) {
    int x = r, y = 0, d = 1 - r;
    while (x >= y) {
        px(cx + x, cy + y, c); px(cx + y, cy + x, c); px(cx - x, cy + y, c); px(cx - y, cy + x, c);
        px(cx + x, cy - y, c); px(cx + y, cy - x, c); px(cx - x, cy - y, c); px(cx - y, cy - x, c);
        y++; if (d < 0) d += 2 * y + 1; else { x--; d += 2 * (y - x) + 1; }
    }
}

/* ---------- 5x7 font (same glyphs as the Apollo 11 game) ---------- */
static const uint8_t FONT[64][7] = {
    {0,0,0,0,0,0,0}, {4,4,4,4,4,0,4}, {10,10,0,0,0,0,0}, {10,10,31,10,31,10,10}, {4,15,20,14,5,30,4}, {24,25,2,4,8,19,3},
    {12,18,20,8,21,18,13}, {4,4,8,0,0,0,0}, {2,4,8,8,8,4,2}, {8,4,2,2,2,4,8}, {0,21,14,31,14,21,0}, {0,4,4,31,4,4,0},
    {0,0,0,0,12,4,8}, {0,0,0,31,0,0,0}, {0,0,0,0,0,12,12}, {1,1,2,4,8,16,16},
    {14,17,19,21,25,17,14}, {4,12,4,4,4,4,14}, {14,17,1,2,4,8,31}, {31,2,4,2,1,17,14}, {2,6,10,18,31,2,2}, {31,16,30,1,1,17,14},
    {6,8,16,30,17,17,14}, {31,1,2,4,8,8,8}, {14,17,17,14,17,17,14}, {14,17,17,15,1,2,12},
    {0,12,12,0,12,12,0}, {0,12,12,0,12,4,8}, {2,4,8,16,8,4,2}, {0,0,31,0,31,0,0}, {8,4,2,1,2,4,8}, {14,17,1,2,4,0,4},
    {14,17,23,21,23,16,14},
    {14,17,17,31,17,17,17}, {30,17,17,30,17,17,30}, {14,17,16,16,16,17,14}, {28,18,17,17,17,18,28}, {31,16,16,30,16,16,31},
    {31,16,16,30,16,16,16}, {14,17,16,23,17,17,15}, {17,17,17,31,17,17,17}, {14,4,4,4,4,4,14}, {7,2,2,2,2,18,12},
    {17,18,20,24,20,18,17}, {16,16,16,16,16,16,31}, {17,27,21,21,17,17,17}, {17,25,21,19,17,17,17}, {14,17,17,17,17,17,14},
    {30,17,17,30,16,16,16}, {14,17,17,17,21,18,13}, {30,17,17,30,20,18,17}, {15,16,16,14,1,1,30}, {31,4,4,4,4,4,4},
    {17,17,17,17,17,17,14}, {17,17,17,17,17,10,4}, {17,17,17,21,21,21,10}, {17,17,10,4,10,17,17}, {17,17,17,10,4,4,4},
    {31,1,2,4,8,16,31}, {14,8,8,8,8,8,14}, {16,16,8,4,2,1,1}, {14,2,2,2,2,2,14}, {4,10,17,0,0,0,0}, {0,0,0,0,0,0,31},
};
static int slen(const char *s) { int n = 0; while (s[n]) n++; return n; }
static int text_w(const char *s, int sc) { return slen(s) * 6 * sc - sc; }
static void text(const char *s, int x, int y, uint16_t c, int sc, int align) {
    if (y + 7 * sc < BY0 || y >= BY0 + BH) return;
    int w = text_w(s, sc);
    if (align == 1) x -= w / 2; else if (align == 2) x -= w;
    for (int i = 0; s[i]; i++) {
        int ch = s[i]; if (ch >= 'a' && ch <= 'z') ch -= 32;
        if (ch < 32 || ch > 95) ch = '?';
        const uint8_t *g = FONT[ch - 32];
        int bx = x + i * 6 * sc;
        for (int r = 0; r < 7; r++) { uint8_t b = g[r]; if (!b) continue;
            for (int q = 0; q < 5; q++) if (b & (16 >> q)) rect(bx + q * sc, y + r * sc, sc, sc, c); }
    }
}

/* number formatting */
static char *put_s(char *p, const char *s) { while (*s) *p++ = *s++; *p = 0; return p; }
static char *put_i(char *p, int v, int digits) {
    char b[12]; int n = 0; if (v < 0) { *p++ = '-'; v = -v; }
    do { b[n++] = (char)('0' + v % 10); v /= 10; } while (v);
    while (n < digits) b[n++] = '0';
    while (n) *p++ = b[--n]; *p = 0; return p;
}
static void pct(char *b, float v) { char *p = put_i(b, (int)(v * 100 + .5f), 0); put_s(p, "%"); }

/* ---------- shared chrome ---------- */
static const char *PAGE_NAME[PG_N] = { "MISSION", "BEAT", "ORBIT", "KEYS", "MIX" };
static const char *LAYER_NAME[L_N] = { "DRUMS", "BASS", "DRONE", "PADS", "PULSE", "COMMS", "KEYS" };

static void header(void) {
    rect(0, 0, SCR, 13, C_DD);
    rect(0, 13, SCR, 1, C_M);
    text(PAGE_NAME[T.page], 4, 3, C_O, 1, 0);
    /* page dots */
    for (int i = 0; i < PG_N; i++) rect(60 + i * 6, 6, 3, 3, i == T.page ? C_O : C_D);
    char b[24], *p = b;
    p = put_s(p, "BAR "); p = put_i(p, T.bar % 1000, 3); p = put_s(p, "."); put_i(p, T.step / 4 + 1, 0);
    text(b, 214, 3, C_H, 1, 2);
    /* lamp: green = beat running, blinking orange = armed, dim = hold */
    uint16_t lc = T.playing ? ((T.step % 4) == 0 ? C_W : C_G) : T.armed ? ((T.frame / 4) & 1 ? C_O : C_D) : C_RD;
    rect(222, 3, 13, 7, lc); box(221, 2, 15, 9, C_D);
}

typedef struct { const char *k; char v[12]; } knob_t;
static void footer(knob_t *kn) {
    rect(0, 216, SCR, 24, C_BG);
    for (int i = 0; i < 4; i++) {
        int x = 1 + i * 60;
        box(x, 217, 58, 22, C_D);
        rect(x + 1, 218, 56, 8, C_DD);
        char lbl[8]; lbl[0] = 'K'; lbl[1] = (char)('1' + i); lbl[2] = 0;
        text(lbl, x + 3, 219, C_M, 1, 0);
        text(kn[i].k, x + 55, 219, C_O, 1, 2);
        text(kn[i].v, x + 29, 229, C_W, 1, 1);
    }
}

static void meter_h(int x, int y, int w, int h, float v, int segs) {
    int sw = w / segs; int lit = (int)(v * segs + .5f);
    for (int i = 0; i < segs; i++) {
        uint16_t c = i < lit ? (i >= segs - 2 ? C_R : i >= segs - 4 ? C_H : C_O) : C_DD;
        rect(x + i * sw, y, sw - 1, h, c);
    }
}
static void meter_v(int x, int y, int w, int h, float v, int segs) {
    int sh = h / segs; int lit = (int)(v * segs + .5f);
    for (int i = 0; i < segs; i++) {
        uint16_t c = i < lit ? (i >= segs - 2 ? C_R : i >= segs - 5 ? C_H : C_O) : C_DD;
        rect(x, y + h - (i + 1) * sh, w, sh - 1, c);
    }
}
static void lamp(int x, int y, int go, const char *t) {
    rect(x, y, 15, 9, go ? C_GD : C_RD);
    text(go ? "GO" : "NO", x + 8, y + 1, go ? C_G : C_R, 1, 1);
    (void)t;
}
static void chord_text(char *b, int deg) {
    static const char *Q[3] = { " MAJ", " MIN", " DIM" };
    char *p = put_s(b, note_name(chord_root(deg))); put_s(p, Q[chord_quality(deg)]);
}

/* ---------- boot ---------- */
static void draw_boot(void) {
    int f = 90 - T.boot;
    rect(0, 0, SCR, SCR, C_BG);
    /* moon */
    disc(120, 74, 34, C_D, 16); disc(120, 74, 34, C_M, 6);
    disc(108, 64, 7, C_DD, 16); disc(133, 86, 5, C_DD, 16); disc(130, 60, 3, C_DD, 16); ring(120, 74, 34, C_O);
    /* lander dot descending */
    int ly = 20 + (f < 40 ? f : 40); rect(119, ly, 3, 3, C_W);
    text("TRANQUILITY", 120, 124, C_O, 2, 1);
    text("BASS", 120, 142, C_O, 2, 1);
    text("FIRMWARE " TQB_VERSION " FOR FM-1", 120, 162, C_M, 1, 1);
    static const char *CHK[5] = { "GUIDANCE", "DRUMS", "ORBIT", "COMMS", "KEYS" };
    for (int i = 0; i < 5; i++) {
        int y = 178 + i * 9;
        if (f > 20 + i * 10) {
            text(CHK[i], 70, y, C_M, 1, 0);
            text("GO", 170, y, C_G, 1, 2);
            for (int d = 0; d < 9; d++) px(124 + d * 3, y + 6, C_D);
        }
    }
}

/* ---------- MISSION ---------- */
static void ellipse_dots(int cx, int cy, int rx, int ry, uint16_t c, int step) {
    for (int a = 0; a < 256; a += step) {
        float ph = a / 256.f;
        int x = cx + (int)(sin01(ph + .25f) * rx), y = cy + (int)(sin01(ph) * ry);
        px(x, y, c);
    }
}
static void draw_mission(knob_t *kn) {
    /* orbit view */
    int cx = 64, cy = 78;
    for (int i = 0; i < 6; i++) {
        int rx = 24 + i * 7, ry = (rx * 9) / 20;
        int on = T.lvl[i] > 0.01f && !T.mute[i];
        ellipse_dots(cx, cy, rx, ry, on ? C_D : C_DD, on ? 4 : 8);
    }
    disc(cx, cy, 15, C_M, 16); disc(cx, cy, 15, C_O, 5); disc(cx - 5, cy - 4, 3, C_D, 16); disc(cx + 6, cy + 5, 2, C_D, 16);
    ring(cx, cy, 15, C_H);
    for (int i = 0; i < 6; i++) {
        int rx = 24 + i * 7, ry = (rx * 9) / 20;
        if (T.lvl[i] < 0.01f) continue;
        float sp = 1.f / (float)(1 + (i >> 1));
        float ph = T.bar_phase * sp + (T.bar % 8) * sp + i * .13f;
        int x = cx + (int)(sin01(ph + .25f) * rx), y = cy + (int)(sin01(ph) * ry);
        if (sin01(ph) < 0 && (x - cx) * (x - cx) + (y - cy) * (y - cy) < 16 * 16) continue; /* behind the moon */
        float m = T.meter[i];
        uint16_t c = m > .6f ? C_W : m > .25f ? C_H : C_O;
        rect(x - 1, y - 1, 3, 3, c);
        if (m > .4f) { px(x - 2, y, C_M); px(x + 2, y, C_M); px(x, y - 2, C_M); px(x, y + 2, C_M); }
    }
    /* capcom panel */
    int px0 = 128;
    box(px0, 18, 110, 105, C_D);
    rect(px0 + 1, 19, 108, 10, C_DD);
    text("CAPCOM  STATUS", px0 + 55, 21, C_O, 1, 1);
    for (int l = 0; l < L_N; l++) {
        int y = 33 + l * 12;
        text(LAYER_NAME[l], px0 + 4, y + 1, C_H, 1, 0);
        lamp(px0 + 42, y, T.lvl[l] > 0.01f && !T.mute[l] && (l != L_DRUMS && l != L_BASS ? 1 : (T.playing || T.armed)), "");
        meter_h(px0 + 60, y + 1, 46, 7, T.meter[l], 8);
    }
    /* chord & telemetry */
    rect(0, 128, SCR, 1, C_D);
    char b[32];
    chord_text(b, T.chord_deg);
    text(b, 6, 134, C_O, 2, 0);
    text("NOW", 6, 152, C_M, 1, 0);
    char nb[16]; chord_text(nb, T.next_deg);
    char *p = put_s(b, "NEXT "); put_s(p, nb);
    text(b, 234, 134, C_H, 1, 2);
    p = put_i(b, (int)(T.bpm + .5f), 0); put_s(p, " BPM");
    text(b, 234, 144, C_H, 1, 2);
    p = put_s(b, "KEY "); p = put_s(p, note_name(T.key)); p = put_s(p, " "); put_s(p, scale_name(T.scale));
    text(b, 6, 164, C_H, 1, 0);
    int s = (int)T.met;
    p = put_s(b, "MET "); p = put_i(p, s / 3600, 2); p = put_s(p, ":"); p = put_i(p, (s / 60) % 60, 2); p = put_s(p, ":"); put_i(p, s % 60, 2);
    text(b, 234, 164, C_G, 1, 2);
    /* 16 step lights */
    for (int i = 0; i < 16; i++) {
        int x = 6 + i * 14;
        uint16_t c = i == T.step ? (T.playing ? C_W : C_M) : (i % 4 == 0 ? C_D : C_DD);
        rect(x, 178, 12, 6, c);
    }
    /* event lamps */
    int y = 192;
    text("IGN", 6, y, C_M, 1, 0); meter_h(26, y, 50, 7, T.ignite_env, 10);
    text("LIFT", 84, y, C_M, 1, 0); meter_h(110, y, 40, 7, T.liftoff_amt, 8);
    rect(158, y - 1, 34, 9, T.last_quindar < 10 ? C_G : C_GD); text("QUIND", 175, y, T.last_quindar < 10 ? C_BG : C_G, 1, 1);
    rect(196, y - 1, 38, 9, T.lock ? C_O : C_DD); text(T.lock ? "LOCK" : "CHROM", 215, y, T.lock ? C_BG : C_M, 1, 1);
    /* evolve trace */
    text("EVOLVE", 6, 204, C_M, 1, 0); meter_h(46, 204, 188, 6, T.evolve, 24);

    kn[0].k = "KEY"; put_s(kn[0].v, note_name(T.key));
    kn[1].k = "SCALE"; put_s(kn[1].v, scale_name(T.scale));
    kn[2].k = "EVOLVE"; pct(kn[2].v, T.evolve);
    kn[3].k = "PACE"; p = put_i(kn[3].v, T.chord_bars, 0); put_s(p, " BAR");
}

/* ---------- BEAT ---------- */
static const char *VSHORT[D_N] = { "BD", "SD", "CP", "CH", "OH", "LT", "CB", "RS" };
static void draw_beat(knob_t *kn) {
    char b[32], *p;
    p = put_s(b, "KIT "); put_s(p, kit_name(T.kit)); text(b, 4, 18, C_H, 1, 0);
    text(pattern_name(T.pattern), 236, 18, C_O, 1, 2);
    int x0 = 24, y0 = 30, cw = 13, ch = 13;
    /* playhead column */
    if (T.playing) dither(x0 + T.step * cw, y0 - 2, cw - 1, D_N * ch + 3, 5, C_M);
    for (int v = 0; v < D_N; v++) {
        int y = y0 + v * ch;
        float hit = drum_level(v);
        if (v == T.dvoice) { rect(1, y, 21, ch - 1, C_O); text(VSHORT[v], 11, y + 3, C_BG, 1, 1); }
        else text(VSHORT[v], 11, y + 3, hit > .3f ? C_W : C_M, 1, 1);
        if (hit > .05f) rect(1, y + ch - 2, (int)(21 * minf(hit, 1.f)), 1, C_H);
        for (int s = 0; s < NSTEP; s++) {
            int x = x0 + s * cw;
            uint8_t st = T.pat[v][s];
            uint16_t edge = (s % 4 == 0) ? C_M : C_D;
            if (st == 0) { box(x, y, cw - 1, ch - 1, v == T.dvoice ? C_D : C_DD); if (s % 4 == 0) px(x + 6, y + 6, edge); }
            else if (st == 1) rect(x, y, cw - 1, ch - 1, C_M);
            else if (st == 2) { rect(x, y, cw - 1, ch - 1, C_O); rect(x + 4, y + 4, 4, 4, C_W); }
            else { box(x, y, cw - 1, ch - 1, C_M); dither(x + 1, y + 1, cw - 3, ch - 3, 6, C_M); }
            if (T.playing && s == T.step && st) box(x - 1, y - 1, cw + 1, ch + 1, C_W);
        }
    }
    /* step numbers / white key hint */
    for (int s = 0; s < NSTEP; s += 4) { put_i(b, s + 1, 0); text(b, x0 + s * cw + 1, y0 + D_N * ch + 2, C_D, 1, 0); }
    int y = 150;
    rect(0, y - 4, SCR, 1, C_D);
    /* swing: four hats, the off-beats pushed late */
    text("SWING", 4, y, C_M, 1, 0);
    float sw = 50.f + T.swing * 25.f;
    p = put_i(b, (int)(sw + .5f), 0); put_s(p, "%"); text(b, 74, y, C_W, 1, 2);
    for (int i = 0; i < 4; i++) {
        int bx = 6 + i * 16 + ((i & 1) ? (int)(T.swing * 8) : 0);
        rect(bx, y + 12, 3, 12, (i & 1) ? C_H : C_O);
    }
    rect(4, y + 25, 70, 1, C_D);
    /* crunch: bit depth / rate, and a staircase that gets chunkier */
    text("CRUNCH", 86, y, C_M, 1, 0);
    int bits = (int)(12.f - T.crunch * 5.f + .5f), khz = (int)(48.f / (1.f + T.crunch * 2.6f) + .5f);
    if (T.crunch < .01f) { bits = 16; khz = (int)(g_sr / 1000.f + .5f); }
    p = put_i(b, bits, 0); p = put_s(p, " BIT "); p = put_i(p, khz, 0); put_s(p, "K");
    text(b, 86, y + 10, C_W, 1, 0);
    int steps = 3 + (int)((1.f - T.crunch) * 14);
    for (int i = 0; i < 72; i++) {
        float v = sin01(i / 72.f);
        float q = (float)(int)(v * steps + (v < 0 ? -.5f : .5f)) / steps;
        px(86 + i, y + 26 - (int)(q * 5), C_O);
    }
    /* hint */
    text("LOWER=STEP", 236, y, C_D, 1, 2);
    text("UPPER=VOICE", 236, y + 10, C_D, 1, 2);
    /* fill lamp + state */
    int fy = 186;
    rect(4, fy, 44, 11, T.fill_held ? C_O : C_DD); text("FILL", 26, fy + 2, T.fill_held ? C_BG : C_M, 1, 1);
    rect(52, fy, 64, 11, T.playing ? C_GD : T.armed ? C_D : C_RD);
    text(T.playing ? "BEAT GO" : T.armed ? "ARMED" : "HOLD", 84, fy + 2, T.playing ? C_G : C_R, 1, 1);
    p = put_s(b, "VOICE "); put_s(p, VSHORT[T.dvoice]); text(b, 236, fy + 2, C_H, 1, 2);
    text("DIAL = PATTERN", 4, 204, C_D, 1, 0);

    static const char *VN[D_N] = { "KICK", "SNARE", "CLAP", "CL HAT", "OP HAT", "TOM", "BELL", "RIM" };
    kn[0].k = "VOICE"; put_s(kn[0].v, VN[T.dvoice]);
    kn[1].k = "KIT"; put_s(kn[1].v, kit_name(T.kit));
    kn[2].k = "SWING"; p = put_i(kn[2].v, (int)(sw + .5f), 0); put_s(p, "%");
    kn[3].k = "CRUNCH"; pct(kn[3].v, T.crunch);
}

/* ---------- ORBIT ---------- */
static void draw_orbit(knob_t *kn) {
    /* scope on a mission control grid */
    int top = 18, h = 100;
    box(2, top, 236, h, C_D);
    for (int x = 2; x < 238; x += 20) for (int y = top; y < top + h; y += 4) px(x, y, C_DD);
    for (int y = top; y < top + h; y += 20) for (int x = 2; x < 238; x += 4) px(x, y, C_DD);
    int mid = top + h / 2, prev = mid;
    for (int i = 0; i < 234; i++) {
        int j = (T.scope_w + i) % SCR;
        float v = clampf(T.scope[j] * 1.8f, -1.f, 1.f);
        int y = mid - (int)(v * (h / 2 - 3));
        if (i) { line(3 + i - 1, prev + 1, 3 + i, y + 1, C_D); line(3 + i - 1, prev, 3 + i, y, C_O); }
        prev = y;
    }
    text("TELEMETRY", 6, top + 3, C_M, 1, 0);
    char b[32], *p;
    chord_text(b, T.chord_deg); text(b, 234, top + 3, C_H, 1, 2);
    /* four faders */
    static const char *N[4] = { "DRONE", "PADS", "PULSE", "COMMS" };
    for (int i = 0; i < 4; i++) {
        int l = L_DRONE + i, x = 8 + i * 46, y = 126, fh = 70;
        text(N[i], x + 14, y, C_H, 1, 1);
        rect(x + 4, y + 11, 20, fh, C_DD);
        dither(x + 4, y + 11, 20, fh, 3, C_D);
        int fill = (int)(T.lvl[l] * fh);
        dither(x + 4, y + 11 + fh - fill, 20, fill, 10, C_M);
        rect(x + 2, y + 11 + fh - fill - 2, 24, 4, C_O);
        meter_v(x + 28, y + 11, 5, fh, T.meter[l], 14);
        pct(b, T.lvl[l]); text(b, x + 14, y + fh + 13, C_W, 1, 1);
    }
    /* evolve + space column */
    int x = 192;
    text("EVOLVE", x + 22, 126, C_M, 1, 1);
    meter_v(x + 14, 137, 16, 30, T.evolve, 10);
    text("SPACE", x + 22, 172, C_M, 1, 1);
    meter_v(x + 14, 182, 16, 24, T.space, 8);
    (void)p;
    kn[0].k = "DRONE"; pct(kn[0].v, T.lvl[L_DRONE]);
    kn[1].k = "PADS"; pct(kn[1].v, T.lvl[L_PADS]);
    kn[2].k = "PULSE"; pct(kn[2].v, T.lvl[L_PULSE]);
    kn[3].k = "COMMS"; pct(kn[3].v, T.lvl[L_COMMS]);
}

/* ---------- KEYS ---------- */
static void draw_keys(knob_t *kn) {
    char b[32], *p;
    text(patch_name(T.patch), 6, 20, C_O, 2, 0);
    p = put_s(b, "OCT "); if (T.octave > 0) p = put_s(p, "+"); put_i(p, T.octave, 0);
    text(b, 234, 20, C_H, 1, 2);
    text(T.lock ? "SCALE LOCK" : "CHROMATIC", 234, 30, T.lock ? C_G : C_M, 1, 2);
    /* envelope sketch */
    int ex = 8, ey = 44, ew = 140, eh = 60;
    box(ex - 2, ey - 2, ew + 4, eh + 4, C_D);
    float A, Dd, S, Rr;
    switch (T.patch) { case 0: A = .05f; Dd = .3f; S = .55f; Rr = T.release; break;
        case 1: A = .08f; Dd = .1f; S = 1.f; Rr = T.release * .6f; break;
        case 2: A = .02f; Dd = 1.f; S = 0.f; Rr = T.release; break;
        default: A = .6f; Dd = .3f; S = 1.f; Rr = T.release * 1.8f; break; }
    float tot = A + Dd + .6f + Rr, sc = ew / tot;
    int x1 = ex + (int)(A * sc), x2 = x1 + (int)(Dd * sc), x3 = x2 + (int)(.6f * sc), x4 = ex + ew;
    int yb = ey + eh, ys = yb - (int)(S * eh);
    line(ex, yb, x1, ey, C_O); line(x1, ey, x2, ys, C_O); line(x2, ys, x3, ys, C_O); line(x3, ys, x4, yb, C_O);
    dither(ex, ey, ew, eh, 1, C_D);
    text("A", ex + 2, yb - 9, C_M, 1, 0); text("R", x4 - 7, yb - 9, C_M, 1, 0);
    /* tone + echo gauges */
    int gx = 160;
    text("TONE", gx, 46, C_M, 1, 0); meter_h(gx, 56, 74, 6, T.tone, 10);
    text("ECHO", gx, 68, C_M, 1, 0); meter_h(gx, 78, 74, 6, T.echo, 10);
    text("LEVEL", gx, 90, C_M, 1, 0); meter_h(gx, 100, 74, 6, T.meter[L_KEYS], 10);
    /* chord helper: what fits right now */
    chord_text(b, T.chord_deg);
    p = b; while (*p) p++;
    text("NOW PLAYING", 8, 118, C_M, 1, 0); text(b, 80, 118, C_H, 1, 0);
    /* keybed: the FM-1 runs F..G, 16 white + 11 black */
    int ky = 134, kw = 14, kh = 64, kx0 = 8;
    for (int pass = 0; pass < 2; pass++) {
        int w = 0;
        for (int idx = 0; idx < NKEYS; idx++) {
            int white = key_is_white(idx);
            int held = key_sounding(idx) || T.held[idx];
            int ins = in_scale(idx + 5);
            if (white && pass == 0) {
                int x = kx0 + w * kw;
                rect(x, ky, kw - 1, kh, held ? C_O : C_H);
                if (T.lock && ins) rect(x + 5, ky + kh - 8, 3, 3, held ? C_W : C_M);
                if (T.lock && !ins) dither(x, ky, kw - 1, kh, 6, C_M);
            }
            if (!white && pass == 1) {
                int x = kx0 + w * kw - 5;
                rect(x, ky, 9, 38, held ? C_O : C_BG); box(x, ky, 9, 38, C_D);
                if (T.lock && ins) rect(x + 3, ky + 30, 3, 3, C_M);
            }
            if (white) w++;
        }
    }
    kn[0].k = "PATCH"; { static const char *SN[4] = { "CAPCOM", "ORGAN", "BELL", "NEBULA" }; put_s(kn[0].v, SN[T.patch]); }
    kn[1].k = "TONE"; pct(kn[1].v, T.tone);
    kn[2].k = "REL"; { int ms = (int)(T.release * 1000); if (ms >= 1000) { p = put_i(kn[2].v, ms / 1000, 0); p = put_s(p, "."); p = put_i(p, (ms / 100) % 10, 0); put_s(p, "S"); } else { p = put_i(kn[2].v, ms, 0); put_s(p, "MS"); } }
    kn[3].k = "ECHO"; pct(kn[3].v, T.echo);
}

/* ---------- MIX ---------- */
static void draw_mix(knob_t *kn) {
    static const char *N[L_N] = { "DRM", "BAS", "DRN", "PAD", "PLS", "COM", "KEY" };
    for (int l = 0; l < L_N; l++) {
        int x = 4 + l * 30, y = 20, h = 150;
        text(N[l], x + 12, y, C_H, 1, 1);
        rect(x + 3, y + 12, 18, h, C_DD);
        meter_v(x + 4, y + 13, 7, h - 2, T.meter[l], 24);
        int lv = (int)(T.lvl[l] * (h - 2));
        rect(x + 13, y + 13 + (h - 2) - lv, 7, lv, C_D);
        rect(x + 12, y + 11 + (h - 2) - lv, 10, 3, C_O);
        char b[8]; put_i(b, (int)(T.lvl[l] * 100 + .5f), 0); text(b, x + 12, y + h + 16, C_W, 1, 1);
    }
    int x = 214;
    text("SPC", x + 10, 20, C_G, 1, 1);
    meter_v(x + 3, 33, 14, 70, T.space, 14);
    text("SIZE", x + 10, 110, C_G, 1, 1);
    meter_v(x + 3, 121, 14, 48, T.space_size, 10);
    text("TEMPO/SPACE KNOBS ARE GLOBAL", 120, 205, C_D, 1, 1);
    kn[0].k = "DRUMS"; pct(kn[0].v, T.lvl[L_DRUMS]);
    kn[1].k = "BASS"; pct(kn[1].v, T.lvl[L_BASS]);
    kn[2].k = "KEYS"; pct(kn[2].v, T.lvl[L_KEYS]);
    kn[3].k = "DRIVE"; pct(kn[3].v, T.drive);
}

void fw_ui_tick(void) {
    T.frame++;
    if (T.last_quindar < 1000) T.last_quindar++;
    if (T.boot > 0) T.boot--;
    if (T.toast_t > 0) T.toast_t--;
}

void fw_draw_band(uint16_t *fb, int y0, int h) {
    FB = fb; BY0 = y0; BH = h;
    if (T.boot > 0) { draw_boot(); return; }
    rect(0, y0, SCR, h, C_BG);
    knob_t kn[4]; for (int i = 0; i < 4; i++) { kn[i].k = ""; kn[i].v[0] = 0; }
    switch (T.page) {
    case PG_MISSION: draw_mission(kn); break;
    case PG_BEAT: draw_beat(kn); break;
    case PG_ORBIT: draw_orbit(kn); break;
    case PG_KEYS: draw_keys(kn); break;
    default: draw_mix(kn); break;
    }
    header();
    footer(kn);
    if (T.toast_t > 0) {
        int w = text_w(T.toast, 1) + 16;
        rect(120 - w / 2, 96, w, 19, C_BG); box(120 - w / 2, 96, w, 19, C_O); box(120 - w / 2 + 2, 98, w - 4, 15, C_D);
        text(T.toast, 120, 102, C_W, 1, 1);
    }
}

void fw_draw(uint16_t *fb) { fw_ui_tick(); fw_draw_band(fb, 0, SCR); }
