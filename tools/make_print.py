#!/usr/bin/env python3
"""Tranquility Bass: the print sheet (A4 PDF, 1:1) and the overlay's cut file (SVG).
Page 1: the panel skin, 161.5 x 96.5 mm, with cut lines. Page 2: cap and key stickers. Page 3: the flight manual.
Positions come from the FM-1 panel drawing (1700 x 1000 px; the outline spans x 22..1678 = 161.5 mm)."""
import os, cairocffi as cairo

OUT = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "app", "docs", "print")
MM = 72 / 25.4
A4 = (210, 297)
S = 161.5 / (1678 - 22)                       # mm per drawing pixel
def P(x, y): return ((x - 22) * S, (y - 18) * S)
PW, PH = 161.5, 96.5

BG = (0.039, 0.024, 0.016); OR = (1, .541, .122); DIM = (.659, .329, .063); HI = (1, .78, .478)
WH = (1, .945, .84); GR = (.224, 1, .353); CUT = (1, 0, 1); GREY = (.55, .5, .45); INK = (.08, .06, .05)

# the screen's 5x7 pixel font
FONT = {
 'A':[14,17,17,31,17,17,17],'B':[30,17,17,30,17,17,30],'C':[14,17,16,16,16,17,14],'D':[28,18,17,17,17,18,28],
 'E':[31,16,16,30,16,16,31],'F':[31,16,16,30,16,16,16],'G':[14,17,16,23,17,17,15],'H':[17,17,17,31,17,17,17],
 'I':[14,4,4,4,4,4,14],'J':[7,2,2,2,2,18,12],'K':[17,18,20,24,20,18,17],'L':[16,16,16,16,16,16,31],
 'M':[17,27,21,21,17,17,17],'N':[17,25,21,19,17,17,17],'O':[14,17,17,17,17,17,14],'P':[30,17,17,30,16,16,16],
 'Q':[14,17,17,17,21,18,13],'R':[30,17,17,30,20,18,17],'S':[15,16,16,14,1,1,30],'T':[31,4,4,4,4,4,4],
 'U':[17,17,17,17,17,17,14],'V':[17,17,17,17,17,10,4],'W':[17,17,17,21,21,21,10],'X':[17,17,10,4,10,17,17],
 'Y':[17,17,17,10,4,4,4],'Z':[31,1,2,4,8,16,31],'0':[14,17,19,21,25,17,14],'1':[4,12,4,4,4,4,14],
 '2':[14,17,1,2,4,8,31],'3':[31,2,4,2,1,17,14],'4':[2,6,10,18,31,2,2],'5':[31,16,30,1,1,17,14],
 '6':[6,8,16,30,17,17,14],'7':[31,1,2,4,8,8,8],'8':[14,17,17,14,17,17,14],'9':[14,17,17,15,1,2,12],
 '-':[0,0,0,31,0,0,0],'.':[0,0,0,0,0,12,12],'+':[0,4,4,31,4,4,0],'/':[1,1,2,4,8,16,16],' ':[0]*7,
 ':':[0,12,12,0,12,12,0],'&':[12,18,20,8,21,18,13],'=':[0,0,31,0,31,0,0],'<':[2,4,8,16,8,4,2],'>':[8,4,2,1,2,4,8],'·':[0,0,0,4,0,0,0]}

def pix(c, s, x, y, u, col, align=0):
    """pixel-font text, u = mm per font pixel; align 0 left, 1 centre, 2 right; y = top"""
    w = (len(s) * 6 - 1) * u
    x -= w / 2 if align == 1 else (w if align == 2 else 0)
    c.set_source_rgb(*col)
    for i, ch in enumerate(s.upper()):
        g = FONT.get(ch, FONT[' '])
        for r in range(7):
            for q in range(5):
                if g[r] & (16 >> q):
                    c.rectangle(x + (i * 6 + q) * u, y + r * u, u * 1.02, u * 1.02)
    c.fill()
    return w

def font(c, name, size_pt, bold=False):
    c.select_font_face(name, cairo.FONT_SLANT_NORMAL, cairo.FONT_WEIGHT_BOLD if bold else cairo.FONT_WEIGHT_NORMAL)
    c.set_font_size(size_pt / MM)

def txt(c, s, x, y, col, align=0):
    e = c.text_extents(s)
    x -= e[4] / 2 if align == 1 else (e[4] if align == 2 else 0)
    c.set_source_rgb(*col); c.move_to(x, y); c.show_text(s)
    return e[4]

def wrap(c, s, x, y, w, lh, col):
    line = ""
    for word in s.split(" "):
        t = (line + " " + word).strip()
        if c.text_extents(t)[4] > w and line:
            txt(c, line, x, y, col); y += lh; line = word
        else:
            line = t
    if line: txt(c, line, x, y, col); y += lh
    return y

def rrect(c, x, y, w, h, r):
    c.new_sub_path()
    c.arc(x + w - r, y + r, r, -1.5708, 0); c.arc(x + w - r, y + h - r, r, 0, 1.5708)
    c.arc(x + r, y + h - r, r, 1.5708, 3.1416); c.arc(x + r, y + r, r, 3.1416, 4.7124); c.close_path()

# ---- the panel's holes (drawing px) ----
KNOBS = [("MASTER", 163, 173, "VOLUME"), ("SELECT", 337, 173, "DIAL"), ("PRESETS", 163, 345, "TEMPO"),
         ("ALGORITHM", 337, 345, "SPACE"), ("KNOB1", 952, 173, "K1"), ("KNOB2", 1135, 173, "K2"),
         ("KNOB3", 1318, 173, "K3"), ("KNOB4", 1502, 173, "K4")]
BTNX = [971, 1074, 1176, 1278, 1380, 1482]
BTN = [("FX", "ORBIT"), ("SEL", "SHIFT"), ("ENV", "IGNITE"), ("LFO", "LIFTOFF"), ("EDIT", "KEYS"), ("GLO", "MIX"),
       ("HOME", "MISSION"), ("SAVE", "SAVE"), ("ARP", "RESEED"), ("SEQ", "BEAT"), ("PLAY/STOP", "PLAY"), ("REC", "FILL")]
UPX = [203, 295, 387, 570, 662, 846, 938, 1030, 1213, 1305, 1488]
UPPER = [("OP1", "T-10", "BD"), ("OP2", "EAGLE", "SD"), ("OP3", "TRANQ", "CP"), ("OP4", "STEP", "CH"),
         ("OP5", "BLUE", "OH"), ("OP6", "GOD", "LB"), ("PIT", "ZERO G", "HB"), ("GLO", "WEATHR", "TB"),
         ("MONO", "HOUSTN", "CLR"), ("POLY", "SPUTNK", "<"), ("", "MORSE", ">")]
LOWX = [157 + i * 91.93 for i in range(16)]


SHOT = os.path.join(os.path.dirname(OUT), "img", "screen-mission.png")

def skin(c, ox, oy, cut=True, deco=True, dark=False):
    """the overlay: black skin with the screen's look; magenta = cut"""
    c.save(); c.translate(ox, oy)
    rrect(c, 0, 0, PW, PH, 6.6)
    c.set_source_rgb(*BG); c.fill_preserve()
    c.set_line_width(.12); c.set_source_rgb(*CUT); c.stroke() if cut else c.new_path()
    # scanline texture
    if deco:
        c.set_source_rgba(1, .54, .12, .06)
        for y in range(1, int(PH), 1):
            c.rectangle(1, y, PW - 2, .18)
        c.fill()
    holes = []
    for (lbl, x, y, new) in KNOBS:
        X, Y = P(x, y); holes.append(("c", X, Y, 4.55))
        lx, ly = P(x, y - 74)
        pix(c, new, lx, ly, .24, OR, 1)
        # a ring of ticks around each knob, mission-control style
        c.set_source_rgb(*DIM); c.set_line_width(.18)
        import math
        for k in range(24 if lbl != "MASTER" else 0):
            a = k / 24 * 6.2832
            c.move_to(X + math.cos(a) * 5.2, Y + math.sin(a) * 5.2); c.line_to(X + math.cos(a) * 5.7, Y + math.sin(a) * 5.7)
        if lbl == "MASTER":
            for k in range(11):
                a = math.radians(120 + k * 30)
                c.move_to(X + math.cos(a) * 5.2, Y + math.sin(a) * 5.2); c.line_to(X + math.cos(a) * 6.0, Y + math.sin(a) * 6.0)
        c.stroke()
    # screen window, with a phosphor frame
    x0, y0 = P(452, 93); x1, y1 = P(838, 465)
    c.set_source_rgb(*OR); c.set_line_width(.35); rrect(c, x0 - 1.1, y0 - 1.1, x1 - x0 + 2.2, y1 - y0 + 2.2, 3.4); c.stroke()
    holes.append(("r", x0, y0, x1 - x0, y1 - y0, 2.8))
    pix(c, "TRANQUILITY BASS", (x0 + x1) / 2, y1 + 2.2, .2, OR, 1)
    # buttons: a frame and the caps
    bx0, by0 = P(905, 290); bx1, by1 = P(1555, 520)
    c.set_source_rgb(*DIM); c.set_line_width(.25); rrect(c, bx0, by0, bx1 - bx0, by1 - by0, 2.5); c.stroke()
    for row, y in enumerate([353, 456]):
        for i, x in enumerate(BTNX):
            X, Y = P(x, y); holes.append(("r", X - 4.3, Y - 4.3, 8.6, 8.6, 1.5))
    # the LED between the rows
    X, Y = P(1226, 404); holes.append(("c", X, Y, .9))
    # octave buttons
    for x in (188, 314):
        X, Y = P(x, 479); holes.append(("r", X - 5.0, Y - 3.0, 10.0, 6.0, 1.2))
    pix(c, "OCTAVE", P(251, 0)[0], P(0, 520)[1] + 1.0, .2, DIM, 1)
    # the keybed: one window
    kx0, ky0 = P(88, 578); kx1, ky1 = P(1608, 938)
    holes.append(("r", kx0, ky0, kx1 - kx0, ky1 - ky0, 4.5))
    # a mission strip under the keybed
    pix(c, "FM-1 · FW 0.6 · SMOGDOG", PW / 2, ky1 + 1.6, .2, DIM, 1)
    # cut the holes
    if cut:
        c.set_line_width(.12); c.set_source_rgb(*CUT)
    for h in holes:
        if h[0] == "c":
            c.new_sub_path(); c.arc(h[1], h[2], h[3], 0, 6.2832)
        else:
            rrect(c, *h[1:])
        if cut:
            c.stroke()
        elif dark and h[0] == "c" and h[3] > 2:
            c.set_source_rgb(.2, .17, .14); c.fill()
            c.set_source_rgb(*OR); c.set_line_width(.5); c.move_to(h[1], h[2] - 1.2); c.line_to(h[1], h[2] - h[3] + .6); c.stroke()
        elif dark and h[0] == "r" and h[3] > 30 and os.path.exists(SHOT):
            img = cairo.ImageSurface.create_from_png(SHOT)
            c.save(); c.rectangle(h[1], h[2], h[3], h[4]); c.clip()
            c.set_source_rgb(0, 0, 0); c.paint()
            sc = min(h[3], h[4]) * .96 / img.get_width()
            c.translate(h[1] + (h[3] - img.get_width() * sc) / 2, h[2] + (h[4] - img.get_height() * sc) / 2); c.scale(sc, sc)
            c.set_source_surface(img, 0, 0); c.get_source().set_filter(cairo.FILTER_NEAREST); c.paint(); c.restore()
        elif dark:
            c.set_source_rgb(.15, .12, .1); c.fill()
        else:
            c.set_source_rgb(1, 1, 1); c.fill()
    c.restore()
    return holes


def page_skin(c):
    W, H = A4
    c.set_source_rgb(1, 1, 1); c.paint()
    font(c, "DM Sans", 16, True); txt(c, "Tranquility Bass panel skin", 15, 22, INK)
    font(c, "DM Sans", 9)
    y = wrap(c, "Print at 100 % (\"actual size\", no fitting to the page) on sticker paper or matte vinyl. Check the 50 mm "
             "bar with a ruler first. Cut along the magenta lines: the outline, the eight knob holes, the screen, the "
             "twelve buttons, the two octave buttons, the LED and the keybed window. Peel, line up the screen window "
             "first, and smooth outwards. A vinyl cutter or a laser can use the SVG of the same lines.", 15, 30, 180, 4.6, INK)
    skin(c, (W - PW) / 2, 62)
    # 50 mm check
    c.set_source_rgb(*INK); c.rectangle(15, 172, 50, 1.2); c.fill()
    for i in range(6): c.rectangle(15 + i * 10, 169.5, .3, 3.5)
    c.fill()
    font(c, "DM Sans", 8); txt(c, "50 mm: if this bar isn't 50 mm, the print was scaled", 70, 174, INK)
    # the same skin without cut lines, as a preview
    font(c, "DM Sans", 9, True); txt(c, "How it looks", 15, 190, INK)
    c.save(); c.translate((W - PW * .62) / 2, 196); c.scale(.62, .62); skin(c, 0, 0, cut=False); c.restore()


def sticker(c, x, y, w, h, top, bottom, col=OR, u=None):
    rrect(c, x, y, w, h, 1.0); c.set_source_rgb(*BG); c.fill_preserve()
    c.set_line_width(.12); c.set_source_rgb(*CUT); c.stroke()
    def fit(s, maxw, umax):
        return min(umax, maxw / max(1, (len(s) * 6 - 1)))
    if bottom:
        u1 = fit(top, w - 1.2, .26); pix(c, top, x + w / 2, y + h * .22, u1, col, 1)
        u2 = fit(bottom, w - 1.2, .22); pix(c, bottom, x + w / 2, y + h * .62, u2, GR, 1)
    else:
        u1 = fit(top, w - 1.2, u or .3); pix(c, top, x + w / 2, y + h / 2 - 3.5 * u1, u1, col, 1)


def page_stickers(c):
    c.set_source_rgb(1, 1, 1); c.paint()
    font(c, "DM Sans", 16, True); txt(c, "Cap and key stickers", 15, 22, INK)
    font(c, "DM Sans", 9)
    wrap(c, "Instead of the skin, or with it. Button caps: 7.6 mm. Upper keys: the sound bite on top, the drum voice "
         "on the BEAT page below in green. Two of each, in case. Cut along the magenta lines.", 15, 30, 180, 4.6, INK)
    y = 48
    for set_ in range(2):
        font(c, "DM Sans", 9, True); txt(c, "Buttons, as on the panel (top row, then bottom row)", 15, y, INK)
        y += 4
        for i, (old, new) in enumerate(BTN):
            sticker(c, 15 + i * 10.5, y, 7.6, 7.6, new, None, GR if new == "PLAY" else OR)
            font(c, "DM Sans", 5.5); txt(c, old, 15 + i * 10.5 + 3.8, y + 10.5, GREY, 1)
        for i, (old, new) in enumerate([("OCT-", "OCT -"), ("OCT+", "OCT +")]):
            sticker(c, 15 + (12 + i) * 10.5 + 4, y, 9, 5.5, new, None, DIM)
        y += 19
        font(c, "DM Sans", 9, True); txt(c, "Upper keys: sound bite / BEAT-page voice", 15, y, INK)
        y += 4
        for i, (old, bite, voice) in enumerate(UPPER):
            sticker(c, 15 + i * 9.2, y, 7.0, 9.0, bite, voice)
            font(c, "DM Sans", 5.5); txt(c, old or "last", 15 + i * 9.2 + 3.5, y + 12, GREY, 1)
        y += 20
        font(c, "DM Sans", 9, True); txt(c, "Lower keys: the 16 steps", 15, y, INK)
        y += 4
        for i in range(16):
            rrect(c, 15 + i * 9.2, y, 7.0, 5.0, 1.0); c.set_source_rgb(*BG); c.fill_preserve()
            c.set_line_width(.12); c.set_source_rgb(*CUT); c.stroke()
            pix(c, str(i + 1), 15 + i * 9.2 + 3.5, y + 1.6, .26, HI if i % 4 == 0 else DIM, 1)
        y += 14
        font(c, "DM Sans", 9, True); txt(c, "Knob labels", 15, y, INK)
        y += 4
        for i, (old, x, yy, new) in enumerate(KNOBS):
            sticker(c, 15 + i * 20, y, 17, 5.0, new, None, OR, .3)
            font(c, "DM Sans", 5.5); txt(c, old, 15 + i * 20 + 8.5, y + 8, GREY, 1)
        y += 20


def page_manual(c):
    W, H = A4
    c.set_source_rgb(1, 1, 1); c.paint()
    c.set_source_rgb(*BG); c.rectangle(0, 0, W, 30); c.fill()
    pix(c, "TRANQUILITY BASS", 14, 8, .62, OR)
    font(c, "DM Sans", 9); txt(c, "Flight manual · firmware 0.6 for the M-VAVE FM-1 · smogdog.github.io/tranquilitybass", 14, 25, HI)
    # the panel, labelled
    sc = 1.08; ox, oy = (W - PW * sc) / 2, 36
    c.save(); c.translate(ox, oy); c.scale(sc, sc); skin(c, 0, 0, cut=False, deco=False, dark=True)
    for row, y in enumerate([353, 456]):
        for i, x in enumerate(BTNX):
            old, new = BTN[row * 6 + i]; X, Y = P(x, y)
            rrect(c, X - 4.3, Y - 4.3, 8.6, 8.6, 1.5); c.set_source_rgb(.15, .12, .1); c.fill()
            u = min(.21, 7.6 / (len(new) * 6 - 1)); pix(c, new, X, Y - 2.4, u, GR if new == "PLAY" else OR, 1)
            font(c, "DM Sans", 4.2); txt(c, old, X, Y + 3.2, GREY, 1)
    for x in (188, 314):
        X, Y = P(x, 479); rrect(c, X - 5, Y - 3, 10, 6, 1.2); c.set_source_rgb(.15, .12, .1); c.fill()
        pix(c, "OCT-" if x == 188 else "OCT+", X, Y - .9, .26, DIM, 1)
    kx0, ky0 = P(88, 578); kx1, ky1 = P(1608, 938)
    rrect(c, kx0, ky0, kx1 - kx0, ky1 - ky0, 4.5); c.set_source_rgb(.12, .1, .08); c.fill()
    for i, x in enumerate(UPX):
        X, Y = P(x, 676); rrect(c, X - 3.6, Y - 6.6, 7.2, 13.2, 3.4); c.set_source_rgb(.25, .2, .16); c.fill()
        old, bite, voice = UPPER[i]
        u = min(.16, 6.4 / (len(bite) * 6 - 1)); pix(c, bite, X, Y - 3.5, u, OR, 1)
        pix(c, voice, X, Y + 1.5, .16, GR, 1)
    for i, x in enumerate(LOWX):
        X, Y = P(x, 842); rrect(c, X - 3.6, Y - 6.2, 7.2, 12.4, 3.4); c.set_source_rgb(.25, .2, .16); c.fill()
        pix(c, str(i + 1), X, Y - .8, .2, HI if i % 4 == 0 else DIM, 1)
    c.restore()
    y = oy + PH * sc + 7
    # two columns
    colw, gap = 88, 6
    def col(x, y, blocks):
        for head, body in blocks:
            pix(c, head, x, y, .3, OR if head else OR); y += 4.2
            font(c, "DM Sans", 7.6)
            for para in body:
                y = wrap(c, para, x, y + 2.8, colw, 3.35, INK) - 1.4
            y += 3.6
        return y
    left = [
        ("LIFTOFF", ["Switch on: the score starts by itself (drone, pads, pulse, radio). PLAY brings the beat in on the "
                     "next beat. Play the lower keys; with scale lock nothing is wrong. ENV fires IGNITE, LFO starts "
                     "LIFTOFF, an endless riser. ARP is a new mission: new chords, new ostinatos."]),
        ("PAGES  (KNOB1-4 CHANGE WITH THE PAGE)", [
            "HOME  MISSION: key, scale, evolve, pace (bars per chord). DIAL: pad brightness.",
            "SEQ  BEAT: voice, kit, swing, crunch. DIAL: pattern.",
            "FX  ORBIT: SELECT picks a layer. K1 level, K2-K4 shape it. ALGORITHM = gravity.",
            "   DRONE interval colour breath / PADS tone drift swell / PULSE density rate timbre / COMMS static chatter tune.",
            "EDIT  KEYS: sound, tone, release, echo. DIAL: scale lock on/off.",
            "GLO  MIX: drums, bass, keys, drive. DIAL: reverb size.",
            "Always: PRESETS = tempo, ALGORITHM = space (reverb), MASTER = volume."]),
        ("SAVE", ["SAVE keeps everything: every edited beat, kit, tempo, sounds, levels, key. It's there at the next "
                  "switch-on. SEL + SAVE puts the shown pattern back the way it came."]),
        ("SEL COMBOS", ["SEL + PLAY: reset the clock.  SEL + ARP: mutate the beat.  SEL + PRESETS: tempo in 0.1 steps."]),
    ]
    right = [
        ("BEATS", ["On the BEAT page the 16 lower keys are the steps: tap for on, again for accent, again for off. "
                   "OP1 to GLO pick the voice (green on the stickers), MONO clears the row, POLY and the last key step "
                   "through the patterns. Hold REC for a fill."]),
        ("KITS", ["BREAKS (a drummer: loose timing, laid-back snare, bongos, tambourine, vinyl dust), 808, DMX, SP12, "
                  "LINN, HEAVY (a long sub kick that pumps the low end; try EVENT HORIZON, BLACK HOLE, GRAVITY WELL, "
                  "DARK SIDE, METEOR STRIKE). Crunch is the 12-bit sampler grit."]),
        ("BREAKS AT THEIR TEMPO", ["LAUNCH WINDOW 112 · BONGO MOON 116 · FUNKY CAPCOM 100 · HOT RE-ENTRY 108 · "
                                   "SEA OF FUNK 98 · ZERO G SHUFFLE 94 · MOONWALK 86 · COUNTDOWN FUNK 104. "
                                   "And BOOM BAP, ELECTRO, ROCK BOX, SPACE BREAK, LUNAR, GOLDEN ERA, PLANET FUNK, "
                                   "SLOW JAM, BRONX BREAK, SILENT RUNNING."]),
        ("KEYS", ["Upper keys: the mission, with a quindar beep. Lower keys play the sound: SATURN ORGAN, VOYAGER CHOIR, "
                  "GOLDEN RECORD, NEBULA STRINGS, VAN-ALLEN CHORUS (radiation-belt chorus waves), CAPCOM VOX "
                  "(the last bite, pitched)."]),
        ("BACK TO EARTH", ["smogdog.github.io/tranquilitybass/install puts the stock firmware back. Chrome or Edge, USB "
                           "data cable, allow MIDI."]),
    ]
    y1 = col(14, y, left); y2 = col(14 + colw + gap, y, right)
    y = max(y1, y2) + 1
    c.set_source_rgb(*BG); c.rectangle(14, y, W - 28, 31); c.fill()
    pix(c, "THE ELEVEN TRANSMISSIONS  (UPPER KEYS, LEFT TO RIGHT)", 18, y + 3.5, .3, OR)
    TX = ["OP1  Apollo 11 countdown to liftoff", "OP2  \"The Eagle has landed\"", "OP3  \"Houston, Tranquility Base here\"",
          "OP4  \"One small step for man\"", "OP5  \"...guys about to turn blue\"", "OP6  \"Godspeed, John Glenn\" (Mercury 6)",
          "PIT  Zero G (Mercury 6)", "GLO  All-weather testing (Apollo 12)", "MONO  \"Houston, we've had a problem\"",
          "POLY  Sputnik 1's beacon", "last  APOLLO 11 in Morse code"]
    font(c, "DM Sans", 6.8)
    for i, t in enumerate(TX):
        txt(c, t, 18 + (i // 4) * 61, y + 11.5 + (i % 4) * 4.8, HI)
    font(c, "DM Sans", 6); txt(c, "Mission audio: NASA (public domain). VAN-ALLEN CHORUS: NASA Van Allen Probes, EMFISIS, "
                                  "University of Iowa. Built on fm1-base and felucca-bsp. M-VAVE and FM-1 are their owners' "
                                  "trademarks.", W / 2, H - 8, GREY, 1)


def main():
    os.makedirs(OUT, exist_ok=True)
    pdf = os.path.join(OUT, "tranquility-bass-print.pdf")
    surf = cairo.PDFSurface(pdf, A4[0] * MM, A4[1] * MM)
    c = cairo.Context(surf); c.scale(MM, MM)
    page_skin(c); c.show_page()
    page_stickers(c); c.show_page()
    page_manual(c); c.show_page()
    surf.finish()
    # the skin's cut lines, alone, for a vinyl cutter or laser (mm)
    svg = os.path.join(OUT, "tranquility-bass-skin-cut.svg")
    s = cairo.SVGSurface(svg, PW * MM, PH * MM); c = cairo.Context(s); c.scale(MM, MM)
    skin(c, 0, 0); s.finish()
    print(pdf); print(svg)


if __name__ == "__main__":
    main()
