#!/usr/bin/env python3
"""Tranquility Bass: the credit-card cheat sheet (85.6 x 54 mm, two sides).
Writes app/docs/print/tranquility-bass-card.pdf (one card, front + back, 2 mm bleed and crop marks)
and tranquility-bass-cards-a4.pdf (8 cards a sheet; page 2 is the backs, mirrored for long-edge duplex)."""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import cairocffi as cairo
from make_print import pix, font, txt, rrect, MM, BG, OR, DIM, HI, WH, GR, GREY, OUT

W, H, BL = 85.6, 54.0, 2.0
IMG = os.path.join(os.path.dirname(OUT), "img")
DD = (.14, .075, .024)


def screen(c, name, x, y, size):
    img = cairo.ImageSurface.create_from_png(os.path.join(IMG, "screen-%s.png" % name))
    c.save()
    c.set_source_rgb(*OR); c.set_line_width(.3); rrect(c, x - .9, y - .9, size + 1.8, size + 1.8, 1.4); c.stroke()
    c.translate(x, y); s = size / img.get_width(); c.scale(s, s)
    c.set_source_surface(img, 0, 0); c.get_source().set_filter(cairo.FILTER_NEAREST); c.paint()
    c.restore()


def ground(c):
    c.set_source_rgb(*BG); c.rectangle(-BL, -BL, W + 2 * BL, H + 2 * BL); c.fill()
    c.set_source_rgba(1, .54, .12, .05)                     # scanlines, as on the screen
    for i in range(int((H + 2 * BL) / .5)):
        c.rectangle(-BL, -BL + i * .5, W + 2 * BL, .1)
    c.fill()


def btn(c, x, y, w, h, top, sub, col=OR):
    rrect(c, x, y, w, h, .8); c.set_source_rgb(*DD); c.fill()
    u = min(.17, (w - .8) / (len(top) * 6 - 1)); pix(c, top, x + w / 2, y + 1.0, u, col, 1)
    font(c, "DM Sans", 3.2); txt(c, sub, x + w / 2, y + h - .8, GREY, 1)


def front(c):
    """the side that matters: the screen, the buttons, the three things to remember"""
    ground(c)
    pix(c, "TRANQUILITY BASS", 4, 3.6, .3, OR)
    pix(c, "FLIGHT CARD", W - 4, 3.6, .3, DIM, 2)
    screen(c, "mission", 4.5, 9.5, 29)
    # the button block, laid out as on the panel
    BTN = [("ORBIT", "FX"), ("SHIFT", "SEL"), ("IGNITE", "ENV"), ("LIFTOFF", "LFO"), ("KEYS", "EDIT"), ("MIX", "GLO"),
           ("MISSION", "HOME"), ("SAVE", "SAVE"), ("RESEED", "ARP"), ("BEAT", "SEQ"), ("PLAY", "PLAY"), ("FILL", "REC")]
    bx, by, bw, bh, g = 38.5, 9.5, 7.0, 6.4, .9
    for i, (t, sub) in enumerate(BTN):
        btn(c, bx + (i % 6) * (bw + g), by + (i // 6) * (bh + g), bw, bh, t, sub, GR if t == "PLAY" else OR)
    # knobs
    y = by + 2 * (bh + g) + 2.3
    for i, (t, sub) in enumerate([("DIAL", "SELECT"), ("TEMPO", "PRESETS"), ("SPACE", "ALGO")]):
        x = bx + i * 15.6
        c.set_source_rgb(*DD); c.arc(x + 2.2, y + 2.2, 2.2, 0, 6.2832); c.fill()
        c.set_source_rgb(*OR); c.set_line_width(.35); c.move_to(x + 2.2, y + 1.0); c.line_to(x + 2.2, y + .2); c.stroke()
        pix(c, t, x + 5.4, y + .5, .17, OR)
        font(c, "DM Sans", 3.2); txt(c, sub, x + 5.4, y + 4.1, GREY)
    # the three rules
    y += 7.6
    rules = [("UPPER KEYS", "mission transmissions"), ("LOWER KEYS", "play, or the 16 steps on BEAT"),
             ("KNOB 1-4", "follow the screen's page")]
    for i, (a, b) in enumerate(rules):
        pix(c, a, bx, y + i * 3.6, .17, HI)
        font(c, "DM Sans", 4.6); txt(c, b, bx + 13.2, y + i * 3.6 + 1.2, WH)
    font(c, "DM Sans", 3.4); txt(c, "PLAY brings the beat in · SAVE keeps everything · SEL + SAVE restores a pattern",
                                 W / 2, H - 3.0, DIM, 1)


def back(c):
    """the details: pages, beats, the eleven transmissions"""
    ground(c)
    pix(c, "PAGES", 4, 3.6, .25, OR)
    pages = [("HOME", "MISSION", "key · scale · evolve · pace"), ("SEQ", "BEAT", "voice · kit · swing · crunch"),
             ("FX", "ORBIT", "drone · pads · pulse · comms"), ("EDIT", "KEYS", "sound · tone · release · echo"),
             ("GLO", "MIX", "drums · bass · keys · drive")]
    for i, (k, p, d) in enumerate(pages):
        y = 7.6 + i * 3.5
        font(c, "DM Sans", 3.4); txt(c, k, 4, y + 1.2, GREY)
        pix(c, p, 10.5, y - .2, .17, OR)
        font(c, "DM Sans", 4.3); txt(c, d, 21.5, y + 1.2, WH)
    pix(c, "BEAT", 4, 26.5, .25, OR)
    font(c, "DM Sans", 4.3)
    for i, t in enumerate(["Lower keys = steps: on, accent, off", "OP1-GLO pick the drum · MONO clears",
                           "POLY / last key: patterns · hold REC: fill"]):
        txt(c, t, 4, 31.6 + i * 3.3, WH)
    pix(c, "SEL +", 4, 42.4, .25, OR)
    font(c, "DM Sans", 4.3)
    txt(c, "PLAY: reset clock · ARP: mutate beat", 4, 47.4, WH)
    txt(c, "SAVE: restore pattern · PRESETS: fine tempo", 4, 50.6, WH)
    screen(c, "beat", 60.6, 4.3, 21)
    pix(c, "TRANSMISSIONS", 49.5, 29.0, .2, OR)
    TX = [("OP1", "COUNTDOWN"), ("OP2", "EAGLE LANDED"), ("OP3", "TRANQUILITY"), ("OP4", "SMALL STEP"),
          ("OP5", "TURN BLUE"), ("OP6", "GODSPEED"), ("PIT", "ZERO G"), ("GLO", "ALL WEATHER"),
          ("MONO", "HOUSTON"), ("POLY", "SPUTNIK"), ("LAST", "MORSE")]
    for i, (k, n) in enumerate(TX):
        x, y = 49.5 + (i // 6) * 18.5, 32.8 + (i % 6) * 3.3
        font(c, "DM Sans", 3.2); txt(c, k, x, y + 1.3, GREY)
        pix(c, n, x + 5.2, y, .15, HI)


def crop(c):
    c.set_source_rgb(0, 0, 0); c.set_line_width(.15)
    for x in (0, W):
        for y in (0, H):
            dx = -1 if x == 0 else 1; dy = -1 if y == 0 else 1
            c.move_to(x + dx * 2.6, y); c.line_to(x + dx * 5, y); c.move_to(x, y + dy * 2.6); c.line_to(x, y + dy * 5)
    c.stroke()


def main():
    os.makedirs(OUT, exist_ok=True)
    # one card, with bleed and crop marks: for a print shop
    M = 6
    path = os.path.join(OUT, "tranquility-bass-card.pdf")
    s = cairo.PDFSurface(path, (W + 2 * M) * MM, (H + 2 * M) * MM); c = cairo.Context(s); c.scale(MM, MM)
    for side in (front, back):
        c.set_source_rgb(1, 1, 1); c.paint()
        c.save(); c.translate(M, M)
        c.save(); c.rectangle(-BL, -BL, W + 2 * BL, H + 2 * BL); c.clip(); side(c); c.restore()
        crop(c); c.restore(); c.show_page()
    s.finish()
    # A4: 2 x 5 cards; the backs mirrored left-right, for double-sided printing flipped on the long edge
    path2 = os.path.join(OUT, "tranquility-bass-cards-a4.pdf")
    s = cairo.PDFSurface(path2, 210 * MM, 297 * MM); c = cairo.Context(s); c.scale(MM, MM)
    ox, oy, gx, gy = (210 - 2 * W - 8) / 2, (297 - 5 * H - 4 * 4) / 2, 8, 4
    for side, mirror in ((front, False), (back, True)):
        c.set_source_rgb(1, 1, 1); c.paint()
        for r in range(5):
            for col in range(2):
                cc = 1 - col if mirror else col
                x, y = ox + cc * (W + gx), oy + r * (H + gy)
                c.save(); c.translate(x, y)
                c.save(); rrect(c, 0, 0, W, H, 3.2); c.clip(); side(c); c.restore()
                c.set_source_rgb(.8, .8, .8); c.set_line_width(.1); rrect(c, 0, 0, W, H, 3.2); c.stroke()
                c.restore()
        c.show_page()
    s.finish()
    print(path); print(path2)


if __name__ == "__main__":
    main()
