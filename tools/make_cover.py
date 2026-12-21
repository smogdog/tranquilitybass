#!/usr/bin/env python3
"""Tranquility Bass: square covers for the Firmware Hub, drawn on a chunky 120 x 120 pixel grid.
python3 tools/make_cover.py OUTDIR  ->  cover-patch.png, cover-arcade.png, cover-control.png, cover-boombox.png"""
import os, sys, math, random
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import cairocffi as cairo
from make_print import FONT

N, S = 120, 5                       # grid cells, screen pixels per cell -> 600 x 600
BG = (.04, .025, .015); OR = (1, .54, .12); DO = (.45, .2, .04); DD = (.16, .08, .025)
CR = (.96, .89, .72); GN = (.38, .88, .4); BL = (.35, .62, 1); DB = (.1, .2, .42); GY = (.5, .47, .42)
HERE = os.path.dirname(os.path.abspath(__file__))


def canvas():
    s = cairo.ImageSurface(cairo.FORMAT_RGB24, N * S, N * S)
    c = cairo.Context(s); c.set_antialias(cairo.ANTIALIAS_NONE); c.scale(S, S)
    c.set_source_rgb(*BG); c.paint()
    return s, c

def px(c, x, y, col, w=1, h=1):
    c.set_source_rgb(*col); c.rectangle(int(x), int(y), w, h); c.fill()

def text(c, s, x, y, u, col, align=1, shadow=None):
    w = (len(s) * 6 - 1) * u
    x = round(x - (w / 2 if align == 1 else (w if align == 2 else 0)))
    for dx, dy, cc in ([(1, 1, shadow)] if shadow else []) + [(0, 0, col)]:
        c.set_source_rgb(*cc)
        for i, ch in enumerate(s.upper()):
            g = FONT.get(ch, FONT[' '])
            for r in range(7):
                for q in range(5):
                    if g[r] & (16 >> q):
                        c.rectangle(x + dx + (i * 6 + q) * u, y + dy + r * u, u, u)
        c.fill()

def stars(c, n, seed, y1=N):
    R = random.Random(seed)
    for _ in range(n):
        x, y = R.randrange(N), R.randrange(y1)
        px(c, x, y, CR if R.random() < .3 else (GY if R.random() < .6 else DO))

def disc(c, cx, cy, r, col, dark, seed, craters=5, lit=(-1, -1)):
    """a dithered sphere: lit side col, shadow side dark, with craters"""
    R = random.Random(seed)
    cr = [(cx + R.uniform(-.6, .6) * r, cy + R.uniform(-.6, .6) * r, R.uniform(.08, .22) * r) for _ in range(craters)]
    for y in range(int(cy - r), int(cy + r) + 1):
        for x in range(int(cx - r), int(cx + r) + 1):
            dx, dy = (x + .5 - cx) / r, (y + .5 - cy) / r
            if dx * dx + dy * dy > 1: continue
            sh = -(dx * lit[0] + dy * lit[1]) * .7 + .3
            ok = sh > ((x * 3 + y * 5) % 4) / 4 - .2 if sh < .6 else True
            col_ = col if ok else dark
            for (a, b, rr) in cr:
                if (x - a) ** 2 + (y - b) ** 2 < rr * rr: col_ = dark if ok else BG
            px(c, x, y, col_)

def ring(c, cx, cy, r, col, step=1, dot=1):
    for i in range(int(2 * math.pi * r / step)):
        a = i * step / r
        px(c, cx + r * math.cos(a), cy + r * math.sin(a), col, dot, dot)

def scan(c):
    c.set_source_rgba(0, 0, 0, .28)
    for y in range(N): c.rectangle(0, y + .8, N, .2)
    c.fill()

def lm(c, x, y, col=CR):
    """a tiny lunar module, 11 x 9 cells, top-left at x, y"""
    for r, row in enumerate(["   ###   ", "  #####  ", " ####### ", "#########", " #.#.#.# ", " ####### ",
                             " #     # ", "#       #", "#       #"]):
        for q, ch in enumerate(row):
            if ch == '#': px(c, x + q, y + r, col)
            elif ch == '.': px(c, x + q, y + r, OR)

def ground_line(c, y0, seed, col=DO, fill=DD):
    R = random.Random(seed); h = y0
    for x in range(N):
        h += R.choice((-1, 0, 0, 0, 1)); h = max(y0 - 4, min(y0 + 3, h))
        px(c, x, h, col); px(c, x, h + 1, fill, 1, N)
        if R.random() < .12: px(c, x, h + R.randrange(3, 20), col)


def patch(c):
    stars(c, 60, 1)
    cx = cy = 60
    for y in range(N):
        for x in range(N):
            d = math.hypot(x + .5 - cx, y + .5 - cy)
            if 52 < d <= 56: px(c, x, y, OR)
            elif 44 < d <= 52: px(c, x, y, BG)
            elif 43 < d <= 44: px(c, x, y, DO)
            elif d <= 43: px(c, x, y, (.02, .02, .05) if (x + y) % 2 else BG)
    # the drum ring: 16 steps, a boom-bap kick and snare lit
    for i in range(16):
        a = -math.pi / 2 + i * 2 * math.pi / 16
        lit = i in (0, 3, 4, 7, 10, 12)
        px(c, cx + 39 * math.cos(a) - 1, cy + 39 * math.sin(a) - 1, OR if lit else DO, 3, 3)
    disc(c, 60, 66, 17, CR, GY, 7, 6)
    ring(c, 60, 66, 25, DO, 2)
    disc(c, 38, 40, 5, BL, DB, 3, 1, (1, -1))
    lm(c, 70, 38, OR)
    # the edge: text on the band, letter by letter around the circle
    def arc(s, r, mid, sign):
        n = len(s); span = n * .118
        for i, ch in enumerate(s):
            a = mid + sign * (i - (n - 1) / 2) * span / max(n - 1, 1)
            c.save(); c.translate(cx + r * math.cos(a), cy + r * math.sin(a))
            c.rotate(a + math.pi / 2 if sign > 0 else a - math.pi / 2)
            text(c, ch, 0, -3, 1, CR); c.restore()
    arc("TRANQUILITY", 48, -math.pi / 2, 1)
    arc("BASS", 48, math.pi / 2, -1)
    for a in (math.pi * .93, math.pi * .07): px(c, cx + 48 * math.cos(a) - 1, cy + 48 * math.sin(a) - 1, OR, 2, 2)


def earth(c, cx, cy, r):
    """blue with dithered land, a lit rim on the upper left, night on the lower right"""
    R = random.Random(21); blobs = [(cx + R.uniform(-.7, .7) * r, cy + R.uniform(-.7, .7) * r, R.uniform(.2, .4) * r) for _ in range(6)]
    for y in range(int(cy - r), int(cy + r) + 1):
        for x in range(int(cx - r), int(cx + r) + 1):
            dx, dy = (x + .5 - cx) / r, (y + .5 - cy) / r
            if dx * dx + dy * dy > 1: continue
            land = any((x - a) ** 2 + (y - b) ** 2 < rr * rr for a, b, rr in blobs)
            col = ((.3, .7, .35) if land else BL)
            if (x * 7 + y * 3) % 11 == 0 and not land: col = (.85, .92, 1)      # clouds
            lit = -(dx * -.7 + dy * -.7)
            if lit > .35 or (lit > .05 and (x + y) % 2): col = (.03, .07, .16) if not land else (.05, .14, .07)
            px(c, x, y, col)

def lm_big(c, x, y):
    for r, row in enumerate(["    #####    ",
                             "   #ooooo#   ",
                             "  #o#####o#  ",
                             " ###########.",
                             " #C#C#C#C#C# ",
                             " ########### ",
                             "  #.......#  ",
                             "  #########  ",
                             " #   # #   # ",
                             "#    # #    #",
                             "#           #",
                             "#           #",
                             "##         ##"]):
        for q, ch in enumerate(row):
            col = {'#': CR, 'o': GY, 'C': OR, '.': (1, .78, .25)}.get(ch)
            if col: px(c, x + q, y + r, col)

def arcade(c):
    stars(c, 130, 2, 84)
    for x, y in ((14, 38), (104, 16), (30, 64)):          # a few twinkles
        px(c, x - 1, y, CR, 3, 1); px(c, x, y - 1, CR, 1, 3)
    earth(c, 94, 62, 12)
    R = random.Random(4); h = 90; hs = []
    for x in range(N):
        h += R.choice((-1, 0, 0, 0, 0, 1)); h = max(87, min(93, h)); hs.append(h)
        px(c, x, h, OR if x % 9 else DO); px(c, x, h + 1, DD, 1, N)
    for cx, cy, rw in ((84, 100, 9), (40, 104, 6), (104, 110, 5), (12, 98, 4)):   # craters
        for x in range(cx - rw, cx + rw + 1):
            px(c, x, cy, DO); px(c, x, cy + 2 if abs(x - cx) < rw - 1 else cy + 1, (.08, .04, .012))
    lm_big(c, 14, hs[20] - 13)
    px(c, 34, hs[34] - 14, GY, 1, 14); px(c, 35, hs[34] - 14, OR, 6, 2); px(c, 35, hs[34] - 12, CR, 6, 2)   # the flag
    for i in range(5): px(c, 40 + i * 4, hs[40 + i * 4] + 2 + i % 2, DO, 2, 1)   # boot prints
    text(c, "TRANQUILITY", 60, 10, 1, OR, 1, DO)
    text(c, "BASS", 60, 20, 4, CR, 1, DO)
    text(c, "INSERT BEAT", 60, 108, 1, GN, 1)
    scan(c)


def control(c):
    shot = cairo.ImageSurface.create_from_png(os.path.join(HERE, "..", "app", "docs", "img", "screen-mission.png"))
    px(c, 4, 4, (.2, .17, .14), 112, 112); px(c, 5, 5, (.29, .25, .2), 110, 110)
    px(c, 8, 8, (.13, .11, .09), 104, 104)
    text(c, "TRANQUILITY BASS", 60, 10, 1, CR, 1)
    # the screen, 72 x 72 cells, in a recessed bezel
    px(c, 22, 20, (.06, .05, .04), 76, 76)
    c.save(); c.translate(24, 22); c.scale(72 / shot.get_width(), 72 / shot.get_height())
    c.set_source_surface(shot, 0, 0); c.get_source().set_filter(cairo.FILTER_NEAREST); c.paint(); c.restore()
    # lamps, left and right
    R = random.Random(9)
    for i in range(8):
        for side in (11, 103):
            col = [OR, GN, DO, (.85, .15, .1), DD][R.randrange(5)]
            px(c, side, 24 + i * 9, col, 6, 5); px(c, side, 24 + i * 9, CR if col in (OR, GN) else col, 1, 1)
    # switches along the bottom
    for i in range(8):
        x = 22 + i * 10
        px(c, x, 101, (.2, .17, .14), 6, 8); px(c, x + 2, 99 if i % 3 else 104, GY, 2, 5)
    scan(c)


def boombox(c):
    stars(c, 90, 6, 70)
    disc(c, 104, 36, 9, BL, DB, 11, 3, (-1, -1))
    ground_line(c, 96, 8)
    bx, by, bw, bh = 22, 52, 76, 40
    px(c, bx + 18, by - 9, GY, 40, 2); px(c, bx + 18, by - 9, GY, 2, 9); px(c, bx + 56, by - 9, GY, 2, 9)
    px(c, bx + 66, by - 30, GY, 1, 30); px(c, bx + 65, by - 31, OR, 3, 2)   # the antenna, listening up
    px(c, bx, by, DO, bw, bh); px(c, bx + 1, by + 1, (.2, .1, .035), bw - 2, bh - 2)
    for sx in (bx + 16, bx + bw - 16):
        for y in range(by + 10, by + 36):
            for x in range(sx - 12, sx + 13):
                d = math.hypot(x + .5 - sx, y + .5 - (by + 23))
                if d < 12: px(c, x, y, OR if d > 10.5 else (CR if d < 3 else (DD if int(d) % 2 else BG)))
    px(c, bx + 30, by + 8, BG, 16, 10); px(c, bx + 31, by + 9, CR, 14, 8)
    ring(c, bx + 34.5, by + 13, 2, BG); ring(c, bx + 41.5, by + 13, 2, BG)
    for i in range(5): px(c, bx + 30 + i * 3, by + 22, OR if i == 1 else GY, 2, 2)
    for i in range(6): px(c, bx + 30 + i * 3, by + 30 + (i * 7) % 5, GN, 1, 6 - (i * 7) % 5)
    for i in range(7): px(c, bx + 5 + i * 10, by + 3, GN if i % 2 else DO, 2, 1)
    text(c, "TRANQUILITY", 64, 8, 1, OR, 1, DO)
    text(c, "BASS", 64, 17, 3, CR, 1, DO)
    scan(c)


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else "."
    os.makedirs(out, exist_ok=True)
    for name, f in (("patch", patch), ("arcade", arcade), ("control", control), ("boombox", boombox)):
        s, c = canvas(); f(c); s.write_to_png(os.path.join(out, "cover-%s.png" % name))


if __name__ == "__main__":
    main()
