/* TRANQUILITY BASS — 240x240 screen.
 * Look: the Apollo 11 arcade cabinet (orange phosphor, 5x7 pixel font, Bayer
 * dither) meeting a Mission Control console (GO/NO-GO lamps, green readouts). */
#include "tqb.h"

#define RGB(r, g, b) (uint16_t)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3))
static const uint16_t C_BG = RGB(0x0a, 0x06, 0x04), C_D = RGB(0x4a, 0x26, 0x08), C_M = RGB(0xa8, 0x54, 0x10),
    C_O = RGB(0xff, 0x8a, 0x1f), C_H = RGB(0xff, 0xc7, 0x7a), C_W = RGB(0xff, 0xf1, 0xd6),
    C_G = RGB(0x39, 0xff, 0x5a), C_R = RGB(0xff, 0x3b, 0x1f), C_RD = RGB(0x55, 0x12, 0x08),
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

/* ---------- shared chrome: big type, one hero per page ---------- */
static const char *PAGE_NAME[PG_N] = { "MISSION", "BEAT", "ORBIT", "KEYS", "MIX" };
#define FOOT 205

static void text_fit(const char *s, int x, int y, uint16_t c, int sc, int maxw, int align) {
    while (sc > 1 && text_w(s, sc) > maxw) sc--;
    text(s, x, y, c, sc, align);
}
static void header(void) {
    rect(0, 0, SCR, 19, C_DD);
    rect(0, 19, SCR, 1, C_M);
    text(PAGE_NAME[T.page], 4, 3, C_O, 2, 0);
    char b[8]; put_i(b, T.bar % 1000, 3);
    text(b, 212, 3, C_H, 2, 2);
    uint16_t lc = T.playing ? ((T.step % 4) == 0 ? C_W : C_G) : T.armed ? ((T.frame / 4) & 1 ? C_O : C_D) : C_RD;
    rect(219, 4, 17, 12, lc); box(218, 3, 19, 14, C_D);
}

typedef struct { const char *k; char v[16]; } knob_t;
static void footer(knob_t *kn) {
    rect(0, FOOT - 1, SCR, SCR - FOOT + 1, C_BG);
    for (int i = 0; i < 4; i++) {
        int x = 1 + i * 60;
        box(x, FOOT, 58, 34, C_D);
        text(kn[i].k, x + 4, FOOT + 3, C_M, 1, 0);
        if (text_w(kn[i].v, 2) <= 54) text(kn[i].v, x + 29, FOOT + 15, C_W, 2, 1);
        else text(kn[i].v, x + 29, FOOT + 19, C_W, 1, 1);
    }
}

static void meter_v(int x, int y, int w, int h, float v, int segs) {
    int sh = h / segs; int lit = (int)(v * segs + .5f);
    for (int i = 0; i < segs; i++) {
        uint16_t c = i < lit ? (i >= segs - 2 ? C_R : i >= segs - 5 ? C_H : C_O) : C_DD;
        rect(x, y + h - (i + 1) * sh, w, sh - 1, c);
    }
}
static void chord_text(char *b, int deg) {
    static const char *Q[3] = { " MAJ", " MIN", " DIM" };
    char *p = put_s(b, note_name(chord_root(deg))); put_s(p, Q[chord_quality(deg)]);
}
static void glow_text(const char *s, int x, int y, uint16_t c, int sc, int align) {
    text(s, x + 1, y + 1, C_D, sc, align);
    text(s, x, y, c, sc, align);
}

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

/* ---------- MISSION: the orbit, and the chord as the hero ---------- */
static void ellipse_dots(int cx, int cy, int rx, int ry, uint16_t c, int step) {
    for (int a = 0; a < 256; a += step) {
        float ph = a / 256.f;
        px(cx + (int)(sin01(ph + .25f) * rx), cy + (int)(sin01(ph) * ry), c);
    }
}
static void draw_mission(knob_t *kn) {
    int cx = 120, cy = 72;
    for (int i = 0; i < 6; i++) {
        int rx = 36 + i * 14, ry = rx / 3;
        int on = T.lvl[i] > 0.01f && !T.mute[i];
        ellipse_dots(cx, cy, rx, ry, on ? C_D : C_DD, on ? 3 : 8);
    }
    disc(cx, cy, 21, C_M, 16); disc(cx, cy, 21, C_O, 5);
    disc(cx - 7, cy - 6, 4, C_D, 16); disc(cx + 8, cy + 6, 3, C_D, 16); disc(cx + 6, cy - 9, 2, C_D, 16);
    ring(cx, cy, 21, C_H);
    for (int i = 0; i < 6; i++) {
        if (T.lvl[i] < 0.01f) continue;
        int rx = 36 + i * 14, ry = rx / 3;
        float sp = 1.f / (float)(1 + (i >> 1));
        float ph = T.bar_phase * sp + (T.bar % 8) * sp + i * .13f;
        int x = cx + (int)(sin01(ph + .25f) * rx), y = cy + (int)(sin01(ph) * ry);
        if (sin01(ph) < 0 && (x - cx) * (x - cx) + (y - cy) * (y - cy) < 22 * 22) continue;   /* behind the moon */
        float m = T.meter[i];
        rect(x - 2, y - 2, 5, 5, m > .6f ? C_W : m > .25f ? C_H : C_O);
        if (m > .4f) { rect(x - 4, y, 2, 1, C_M); rect(x + 3, y, 2, 1, C_M); rect(x, y - 4, 1, 2, C_M); rect(x, y + 3, 1, 2, C_M); }
    }
    /* event lamps in the corners */
    if (T.ignite_env > .03f) { rect(4, 24, 30, 11, C_O); text("IGN", 19, 26, C_BG, 1, 1); }
    if (T.liftoff_amt > .03f) { rect(206, 24, 30, 11, C_O); text("LIFT", 221, 26, C_BG, 1, 1); }
    if (T.last_quindar < 10) { rect(4, 108, 30, 11, C_G); text("COMM", 19, 110, C_BG, 1, 1); }
    /* the chord */
    char b[32], nb[16], *p;
    chord_text(b, T.chord_deg);
    glow_text(b, 120, 124, C_O, 4, 1);
    chord_text(nb, T.next_deg);
    p = put_s(b, "NEXT "); put_s(p, nb);
    text(b, 120, 158, C_H, 2, 1);
    p = put_i(b, (int)(T.bpm + .5f), 0); put_s(p, " BPM");
    text(b, 4, 178, C_W, 2, 0);
    int sec = (int)T.met;
    p = b; if (sec >= 3600) { p = put_i(p, sec / 3600, 0); p = put_s(p, ":"); }
    p = put_i(p, (sec / 60) % 60, 2); p = put_s(p, ":"); put_i(p, sec % 60, 2);
    text(b, 236, 178, C_G, 2, 2);
    for (int i = 0; i < 16; i++)
        rect(4 + i * 15, 197, 13, 5, i == T.step ? (T.playing ? C_W : C_M) : (i % 4 == 0 ? C_D : C_DD));
    kn[0].k = "KEY"; put_s(kn[0].v, note_name(T.key));
    static const char *SC[6] = { "MIN", "DOR", "PHRY", "LYD", "MAJ", "MIXO" };
    kn[1].k = "SCALE"; put_s(kn[1].v, SC[T.scale]);
    kn[2].k = "EVOLVE"; pct(kn[2].v, T.evolve);
    kn[3].k = "PACE"; p = put_i(kn[3].v, T.chord_bars, 0); put_s(p, "BAR");
}

/* ---------- BEAT: the grid is the hero ---------- */
static const char *VSHORT_M[D_N] = { "BD", "SD", "CP", "CH", "OH", "LT", "CB", "RS" };
static const char *VSHORT_B[D_N] = { "BD", "SD", "CP", "CH", "OH", "LB", "HB", "TB" };   /* BREAKS: bongos, tambourine */
static void draw_beat(knob_t *kn) {
    char b[32], *p;
    const char **VSHORT = kit_is_break(T.kit) ? VSHORT_B : VSHORT_M;
    text_fit(pattern_name(T.pattern), 4, 23, C_O, 2, 180, 0);
    text(kit_name(T.kit), 236, 27, C_H, 1, 2);
    int x0 = 16, y0 = 42, cw = 14, ch = 18;
    if (T.playing) dither(x0 + T.step * cw, y0 - 2, cw - 1, D_N * ch + 2, 5, C_M);
    for (int v = 0; v < D_N; v++) {
        int y = y0 + v * ch;
        float hit = drum_level(v);
        if (v == T.dvoice) { rect(0, y, 15, ch - 2, C_O); text(VSHORT[v], 8, y + 5, C_BG, 1, 1); }
        else text(VSHORT[v], 8, y + 5, hit > .3f ? C_W : C_M, 1, 1);
        for (int s = 0; s < NSTEP; s++) {
            int x = x0 + s * cw;
            uint8_t st = T.pat[v][s];
            if (st == 0) { box(x, y, cw - 1, ch - 2, v == T.dvoice ? C_D : C_DD); if (s % 4 == 0) rect(x + 5, y + 7, 3, 2, C_M); }
            else if (st == 1) rect(x, y, cw - 1, ch - 2, C_M);
            else if (st == 2) { rect(x, y, cw - 1, ch - 2, C_O); rect(x + 4, y + 5, 5, 6, C_W); }
            else { box(x, y, cw - 1, ch - 2, C_M); dither(x + 1, y + 1, cw - 3, ch - 4, 6, C_M); }
            if (T.playing && s == T.step && st) box(x - 1, y - 1, cw + 1, ch, C_W);
        }
    }
    float sw = 50.f + T.swing * 25.f;
    int bits = (int)(12.f - T.crunch * 5.f + .5f), khz = (int)(48.f / (1.f + T.crunch * 2.6f) + .5f);
    if (T.crunch < .01f) { bits = 16; khz = (int)(g_sr / 1000.f + .5f); }
    p = put_i(b, bits, 0); p = put_s(p, " BIT "); p = put_i(p, khz, 0); put_s(p, " KHZ");
    text(b, 4, 192, C_M, 1, 0);
    if (T.fill_held) { rect(196, 189, 40, 13, C_O); text("FILL", 216, 192, C_BG, 1, 1); }
    kn[0].k = "VOICE"; put_s(kn[0].v, VSHORT[T.dvoice]);
    kn[1].k = "KIT"; { static const char *KS[5] = { "BRKS", "808", "DMX", "SP12", "LINN" }; put_s(kn[1].v, KS[T.kit % 5]); }
    kn[2].k = "SWING"; p = put_i(kn[2].v, (int)(sw + .5f), 0); put_s(p, "%");
    kn[3].k = "CRUNCH"; pct(kn[3].v, T.crunch);
}

/* ---------- ORBIT: scope and four big faders ---------- */
static void draw_orbit(knob_t *kn) {
    int top = 22, h = 70;
    box(2, top, 236, h, C_D);
    for (int x = 2; x < 238; x += 20) for (int y = top; y < top + h; y += 4) px(x, y, C_DD);
    int mid = top + h / 2, prev = mid;
    for (int i = 0; i < 234; i++) {
        int j = (T.scope_w + i) % SCR;
        float v = clampf(T.scope[j] * 1.8f, -1.f, 1.f);
        int y = mid - (int)(v * (h / 2 - 3));
        if (i) { line(3 + i - 1, prev + 1, 3 + i, y + 1, C_D); line(3 + i - 1, prev, 3 + i, y, C_O); }
        prev = y;
    }
    char b[24], *p;
    p = put_s(b, "GRAVITY "); pct(p, T.gravity); text(b, 234, top + 3, C_H, 1, 2);
    p = put_s(b, "EVOLVE "); pct(p, T.evolve); text(b, 6, top + 3, C_M, 1, 0);
    static const char *N[4] = { "DRN", "PAD", "PLS", "COM" };
    for (int i = 0; i < 4; i++) {
        int l = L_DRONE + i, x = 2 + i * 60, y = 96, fh = 74, f = i == T.orb_focus;
        if (f) { box(x, y - 3, 58, fh + 23, C_O); }
        text(N[i], x + 28, y, f ? C_W : C_M, 2, 1);
        rect(x + 8, y + 18, 26, fh, C_DD);
        dither(x + 8, y + 18, 26, fh, 3, C_D);
        int fill = (int)(T.lvl[l] * fh);
        dither(x + 8, y + 18 + fh - fill, 26, fill, f ? 12 : 8, f ? C_O : C_M);
        rect(x + 5, y + 16 + fh - fill, 32, 5, f ? C_W : C_O);
        meter_v(x + 40, y + 18, 8, fh, T.meter[l], 14);
    }
    static const char *IVN[6] = { "5TH", "4TH", "OCT", "UNI", "MIN3", "MIN7" };
    static const char *RTN[4] = { "1/4", "1/8", "1/16", "1/8T" };
    kn[0].k = "LEVEL"; pct(kn[0].v, T.lvl[L_DRONE + T.orb_focus]);
    switch (T.orb_focus) {
    case 0: kn[1].k = "INTERVAL"; put_s(kn[1].v, IVN[T.dr_int % 6]);
            kn[2].k = "COLOR"; pct(kn[2].v, T.dr_color); kn[3].k = "BREATH"; pct(kn[3].v, T.dr_breath); break;
    case 1: kn[1].k = "TONE"; pct(kn[1].v, T.pad_tone);
            kn[2].k = "DRIFT"; pct(kn[2].v, T.pd_drift); kn[3].k = "SWELL"; pct(kn[3].v, T.pd_swell); break;
    case 2: kn[1].k = "DENSITY"; pct(kn[1].v, T.pl_dens);
            kn[2].k = "RATE"; put_s(kn[2].v, RTN[T.pl_rate & 3]); kn[3].k = "TIMBRE"; pct(kn[3].v, T.pl_timbre); break;
    default: kn[1].k = "STATIC"; pct(kn[1].v, T.cm_static);
            kn[2].k = "CHATTER"; pct(kn[2].v, T.cm_chatter); kn[3].k = "TUNE"; pct(kn[3].v, T.cm_tune); break;
    }
}

/* ---------- KEYS: the patch name, the bite, the keybed ---------- */
static void draw_keys(knob_t *kn) {
    char b[32], *p;
    /* the patch's name on two lines, big */
    const char *nm = patch_name(T.patch); char w1[16], w2[16]; int i = 0, j = 0;
    while (nm[i] && nm[i] != ' ' && i < 15) { w1[i] = nm[i]; i++; } w1[i] = 0;
    if (nm[i] == ' ') i++;
    while (nm[i] && j < 15) w2[j++] = nm[i++]; w2[j] = 0;
    glow_text(w1, 4, 24, C_O, 3, 0);
    glow_text(w2, 4, 48, C_O, 3, 0);
    p = put_s(b, "OCT "); if (T.octave > 0) p = put_s(p, "+"); put_i(p, T.octave, 0);
    text(b, 236, 26, C_H, 1, 2);
    text(T.lock ? "LOCK" : "CHROM", 236, 38, T.lock ? C_G : C_M, 1, 2);
    /* the last bite */
    text("BITE", 4, 76, C_M, 1, 0);
    text_fit(bite_name(T.bite), 32, 74, C_W, 2, 204, 0);
    /* keybed as on the FM-1: two rows of pills */
    int kx0 = 8, kw = 14, w = 0, bi = 0;
    for (int idx = 0; idx < NKEYS; idx++) {
        if (key_is_white(idx)) {
            int x = kx0 + w * kw, held = key_sounding(idx) || T.held[idx], ins = in_scale(idx + 5);
            rect(x + 1, 140, kw - 3, 58, held ? C_O : C_D);
            rect(x + 1, 140, kw - 3, 1, C_BG); rect(x + 1, 197, kw - 3, 1, C_BG);
            if (T.lock && ins) rect(x + 4, 188, 4, 4, held ? C_W : C_H);
            w++;
        } else {
            int x = kx0 + w * kw - 6, act = bi < n_bites() && bite_active(bi), sel = bi == T.bite;
            if (bi < n_bites()) {
                rect(x, 98, 11, 36, act ? C_O : C_DD); box(x, 98, 11, 36, sel ? C_H : C_D);
                put_i(b, bi + 1, 0); text(b, x + 6, 122, act ? C_BG : C_M, 1, 1);
            }
            bi++;
        }
    }
    static const char *PS[6] = { "ORGN", "CHOR", "GOLD", "NEBU", "BELT", "VOX" };
    kn[0].k = "PATCH"; put_s(kn[0].v, PS[T.patch % 6]);
    kn[1].k = "TONE"; pct(kn[1].v, T.tone);
    kn[2].k = "RELEASE"; { int ms = (int)(T.release * 1000); if (ms >= 1000) { p = put_i(kn[2].v, ms / 1000, 0); p = put_s(p, "."); p = put_i(p, (ms / 100) % 10, 0); put_s(p, "S"); } else { p = put_i(kn[2].v, ms, 0); put_s(p, "MS"); } }
    kn[3].k = "ECHO"; pct(kn[3].v, T.echo);
}

/* ---------- MIX ---------- */
static void draw_mix(knob_t *kn) {
    static const char *N[L_N] = { "DRUMS", "BASS", "DRONE", "PADS", "PULSE", "COMMS", "KEYS" };
    char b[24], *p;
    for (int l = 0; l < L_N; l++) {
        int x = 1 + l * 34, y = 24, h = 146;
        text(N[l], x + 17, y + 4, l & 1 ? C_O : C_H, 1, 1);
        meter_v(x + 6, y + 20, 10, h, T.meter[l], 24);
        int lv = (int)(T.lvl[l] * h);
        rect(x + 19, y + 20 + h - lv, 9, lv, C_D);
        rect(x + 17, y + 18 + h - lv, 13, 4, C_O);
    }
    p = put_s(b, "SPACE "); p = put_i(p, (int)(T.space * 100 + .5f), 0); p = put_s(p, "%  SIZE "); pct(p, T.space_size); p += slen(p);
    if (T.load > 0) { p = put_s(p, "  CPU "); p = put_i(p, T.load, 0); p = put_s(p, "%"); }
    text(b, 120, 193, C_G, 1, 1);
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
        int sc = text_w(T.toast, 2) <= 220 ? 2 : 1;
        int w = text_w(T.toast, sc) + 18, hh = sc == 2 ? 28 : 21;
        rect(120 - w / 2, 92, w, hh, C_BG); box(120 - w / 2, 92, w, hh, C_O); box(120 - w / 2 + 2, 94, w - 4, hh - 4, C_D);
        text(T.toast, 120, 92 + (hh - 7 * sc) / 2, C_W, sc, 1);
    }
}

void fw_draw(uint16_t *fb) { fw_ui_tick(); fw_draw_band(fb, 0, SCR); }
