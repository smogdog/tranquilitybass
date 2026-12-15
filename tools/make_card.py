#!/usr/bin/env python3
"""Tranquility Bass: the credit-card cheat sheet (85.6 x 54 mm, two sides).
Writes app/docs/print/tranquility-bass-card.pdf (one card, front + back, 2 mm bleed and crop marks)
and tranquility-bass-cards-a4.pdf (8 cards a sheet; page 2 is the backs, mirrored for long-edge duplex)."""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import cairocffi as cairo
from make_print import pix, font, txt, rrect, MM, BG, OR, DIM, HI, WH, GR, GREY, OUT

W, H, BL = 85.6, 54.0, 2.0
LIGHT = True   # high contrast: white card, black type; the screens stay as they are
if LIGHT:
    BG = (1, 1, 1); WH = (0, 0, 0); HI = (0, 0, 0); OR = (.72, .25, 0); DIM = (.33, .33, .33); GREY = (.38, .38, .38)
    GR = (0, .45, .15); DD = (1, 1, 1)
IMG = os.path.join(os.path.dirname(OUT), "img")
if not LIGHT:
    DD = (.14, .075, .024)


def screen(c, name, x, y, size):
    img = cairo.ImageSurface.create_from_png(os.path.join(IMG, "screen-%s.png" % name))
    c.save()
    rrect(c, x - .9, y - .9, size + 1.8, size + 1.8, 1.4); c.set_source_rgb(0, 0, 0); c.fill()
    c.translate(x, y); s = size / img.get_width(); c.scale(s, s)
    c.set_source_surface(img, 0, 0); c.get_source().set_filter(cairo.FILTER_NEAREST); c.paint()
    c.restore()


def ground(c):
    c.set_source_rgb(*BG); c.rectangle(-BL, -BL, W + 2 * BL, H + 2 * BL); c.fill()
    if not LIGHT:
        c.set_source_rgba(1, .54, .12, .05)                 # scanlines, as on the screen
        for i in range(int((H + 2 * BL) / .5)):
            c.rectangle(-BL, -BL + i * .5, W + 2 * BL, .1)
        c.fill()


def btn(c, x, y, w, h, top, sub, col=OR):
    rrect(c, x, y, w, h, .8); c.set_source_rgb(*DD); c.fill_preserve()
    c.set_source_rgb(0, 0, 0) if LIGHT else c.set_source_rgb(*DD); c.set_line_width(.25); c.stroke()
    u = min(.17, (w - .8) / (len(top) * 6 - 1)); pix(c, top, x + w / 2, y + 1.0, u, col, 1)
    font(c, "DM Sans", 3.2); txt(c, sub, x + w / 2, y + h - .8, GREY, 1)


# readable: nothing under 6 pt; size and weight carry the hierarchy, no grey
K_ = (0, 0, 0); OR_ = (.72, .25, 0); G_ = (0, 0, 0); GR_ = (0, .45, .15)

def head(c, s, x, y):  pix(c, s, x, y, .36, OR_)

def patch(c, cx, cy, r):
    """an original mission patch: the moon, an orbit, a lander, stars"""
    import math
    c.new_path(); c.arc(cx, cy, r, 0, 6.2832); c.set_source_rgb(*K_); c.fill()
    c.new_path(); c.arc(cx, cy, r - .45, 0, 6.2832); c.set_source_rgb(1, 1, 1); c.set_line_width(.18); c.stroke()
    c.new_path(); c.arc(cx + .9, cy + .9, r * .48, 0, 6.2832); c.set_source_rgb(1, .54, .12); c.fill()
    c.set_source_rgb(.72, .25, 0)
    for dx, dy, rr in ((.3, .5, .32), (1.6, 1.5, .22), (1.4, .1, .15)):
        c.new_path(); c.arc(cx + dx, cy + dy, rr, 0, 6.2832); c.fill()
    c.save(); c.translate(cx, cy); c.rotate(-.42); c.scale(1, .38)
    c.new_path(); c.arc(0, 0, r * .78, 0, 6.2832); c.restore()
    c.set_source_rgb(1, 1, 1); c.set_line_width(.16); c.stroke()
    c.set_source_rgb(1, 1, 1)
    for a, d in ((-2.4, .62), (-1.9, .8), (2.9, .7), (-.9, .72)):
        c.rectangle(cx + math.cos(a) * r * d - .12, cy + math.sin(a) * r * d - .12, .24, .24)
    c.fill()
    c.set_source_rgb(.22, 1, .35); c.rectangle(cx - r * .62, cy - r * .02, .5, .5); c.fill()   # the lander

def front(c):
    pix(c, "TRANQUILITY BASS", 4, 3.4, .42, K_)
    patch(c, W - 7.2, 5.2, 3.4)
    screen(c, "mission", 4.6, 10.4, 25)
    # the buttons, as two columns: the panel's top row, then its bottom row
    rows = [[("FX", "ORBIT"), ("SEL", "SHIFT"), ("ENV", "IGNITE"), ("LFO", "LIFTOFF"), ("EDIT", "KEYS"), ("GLO", "MIX")],
            [("HOME", "MISSION"), ("SAVE", "SAVE"), ("ARP", "RESEED"), ("SEQ", "BEAT"), ("PLAY", "PLAY"), ("REC", "FILL")]]
    for col, items in enumerate(rows):
        x = 34.5 + col * 25.5
        for i, (panel, fn) in enumerate(items):
            y = 12.6 + i * 4.35
            font(c, "DM Sans", 6.6); txt(c, panel, x, y, K_)
            font(c, "DM Sans", 7.5, True); txt(c, fn, x + 8.6, y, GR_ if fn == "PLAY" else K_)
    # the knobs
    font(c, "DM Sans", 6.2)
    y = 40.6
    for i, (panel, fn) in enumerate([("PRESETS", "tempo"), ("ALGO", "space"), ("SELECT", "page dial")]):
        x = 4 + i * 27
        txt(c, panel, x, y, K_); font(c, "DM Sans", 7, True); txt(c, fn, x + (12.4 if i < 2 else 10.6), y, OR_); font(c, "DM Sans", 6.2)
    font(c, "DM Sans", 6.5)
    txt(c, "Upper keys: transmissions · lower keys: play / steps", 4, 46.0, K_)
    txt(c, "KNOB1-4 follow the page on screen · SAVE keeps all", 4, 50.3, K_)
    font(c, "DM Sans", 6); txt(c, "FW 0.7", W - 4, 50.3, OR_, 2)

def back(c):
    head(c, "PAGES", 4, 3.6)
    pages = [("MISSION", "key scale evolve pace"), ("BEAT", "voice kit swing crunch"),
             ("ORBIT", "drone pads pulse comms"), ("KEYS", "sound tone release echo"), ("MIX", "drums bass keys drive")]
    for i, (p, d) in enumerate(pages):
        y = 11.6 + i * 4.0
        font(c, "DM Sans", 7, True); txt(c, p, 4, y, OR_)
        font(c, "DM Sans", 6.5); txt(c, d, 17.5, y, K_)
    head(c, "BEAT", 4, 32.2)
    font(c, "DM Sans", 6.5)
    txt(c, "Lower keys = steps (on, accent, off)", 4, 39.4, K_)
    txt(c, "OP1-GLO: drum · REC: fill", 4, 43.4, K_)
    txt(c, "SEL+SAVE: restore · SEL+ARP: mutate", 4, 47.4, K_)
    font(c, "DM Sans", 6); txt(c, "smogdog.github.io/tranquilitybass", 4, 51.4, OR_)
    head(c, "MISSION", 52, 3.6)
    # "TQB" in Morse, under the heading
    c.set_source_rgb(*OR_); x = 52
    for sym in "-  --.-  -...":
        if sym == "-": c.rectangle(x, 7.8, 1.3, .35); x += 1.8
        elif sym == ".": c.rectangle(x, 7.8, .35, .35); x += .85
        else: x += .6
    c.fill()
    TX = ["Countdown", "Eagle landed", "Tranquility", "Small step", "Turn blue", "Godspeed", "Zero G", "All weather",
          "Houston", "Sputnik", "Morse"]
    keys = ["OP1", "OP2", "OP3", "OP4", "OP5", "OP6", "PIT", "GLO", "MONO", "POLY", "last"]
    for i, (k, t) in enumerate(zip(keys, TX)):
        y = 11.0 + i * 3.75
        font(c, "DM Sans", 6.2); txt(c, k, 52, y, K_)
        font(c, "DM Sans", 6.8); txt(c, t, 61.5, y, K_)


def crop(c):
    c.set_source_rgb(0, 0, 0); c.set_line_width(.15)
    for x in (0, W):
        for y in (0, H):
            dx = -1 if x == 0 else 1; dy = -1 if y == 0 else 1
            c.move_to(x + dx * 2.6, y); c.line_to(x + dx * 5, y); c.move_to(x, y + dy * 2.6); c.line_to(x, y + dy * 5)
    c.stroke()


def main():
    os.makedirs(OUT, exist_ok=True)
    # the fold card: front and back side by side on one strip; fold on the dashed line, printed side out,
    # and it's credit-card size. Four strips to an A4.
    path = os.path.join(OUT, "tranquility-bass-card.pdf")
    s = cairo.PDFSurface(path, 210 * MM, 297 * MM); c = cairo.Context(s); c.scale(MM, MM)
    c.set_source_rgb(1, 1, 1); c.paint()
    font(c, "DM Sans", 9, True); txt(c, "Tranquility Bass flight card", 19.4, 14, (0, 0, 0))
    font(c, "DM Sans", 7.5)
    txt(c, "Print at 100 % (actual size). Cut at the corner marks, fold where the dashed marks point, print outside, "
           "and glue the halves. 85.6 x 54 mm folded.", 19.4, 19, (0, 0, 0))
    ox = (210 - 2 * W) / 2
    K = .93                                 # the content, scaled about each side's centre: room at the fold and edges
    for r in range(4):
        y = 28 + r * (H + 12)
        for k, side in enumerate((front, back)):
            c.save(); c.translate(ox + k * W, y)
            c.save(); c.rectangle(0, 0, W, H); c.clip()
            c.translate(W / 2, H / 2); c.scale(K, K); c.translate(-W / 2, -H / 2); side(c)
            c.restore(); c.restore()
        # cut marks at the four corners, outside the card
        c.set_source_rgb(0, 0, 0); c.set_line_width(.2)
        for x in (ox, ox + 2 * W):
            for yy in (y, y + H):
                dx = -1 if x == ox else 1; dy = -1 if yy == y else 1
                c.move_to(x + dx * 1.5, yy); c.line_to(x + dx * 5.5, yy)
                c.move_to(x, yy + dy * 1.5); c.line_to(x, yy + dy * 5.5)
        c.stroke()
        # fold marks, above and below the middle
        c.set_source_rgb(.72, .25, 0); c.set_line_width(.25); c.set_dash([1.0, .8])
        for a, b in ((y - 5.5, y - 1.5), (y + H + 1.5, y + H + 5.5)):
            c.move_to(ox + W, a); c.line_to(ox + W, b)
        c.stroke(); c.set_dash([])
        font(c, "DM Sans", 5); txt(c, "fold", ox + W + 1.2, y - 3.0, (.72, .25, 0))
    c.show_page(); s.finish()
    old = os.path.join(OUT, "tranquility-bass-cards-a4.pdf")
    if os.path.exists(old):
        os.remove(old)
    print(path)


if __name__ == "__main__":
    main()
