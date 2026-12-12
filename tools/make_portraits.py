#!/usr/bin/env python3
"""ANetPRISM enemy portraits: drawn here with a few lit shapes, written to
src/portraits.c as 28x14 pixel sprites (two pixels per text cell, so 28
columns by 7 rows on screen).  All original art.

    python3 tools/make_portraits.py [--png preview.png]

Light comes from the upper left for every portrait.  Colors are the 16 DOS
colors; '.' is transparent."""
import math, os, sys

W, H = 28, 14
HEX = '0123456789abcdef'
VGA = [(0, 0, 0), (0, 0, 170), (0, 170, 0), (0, 170, 170), (170, 0, 0), (170, 0, 170), (170, 85, 0), (170, 170, 170),
       (85, 85, 85), (85, 85, 255), (85, 255, 85), (85, 255, 255), (255, 85, 85), (255, 85, 255), (255, 255, 85), (255, 255, 255)]
LIGHT = (-0.55, -0.6, 0.58)
# color ramps, dark -> light
R = {
    'red': [4, 4, 12, 12, 15], 'ember': [8, 4, 12, 14, 15], 'stone': [0, 8, 8, 7, 7], 'brown': [0, 6, 6, 14, 14],
    'blue': [1, 1, 9, 11, 15], 'sea': [1, 3, 3, 11, 15], 'green': [2, 2, 10, 10, 15], 'bark': [0, 6, 6, 8, 7],
    'gold': [6, 6, 14, 14, 15], 'violet': [5, 5, 13, 13, 15], 'pale': [8, 7, 7, 15, 15], 'cyan': [3, 3, 11, 11, 15],
    'magenta': [5, 13, 13, 15, 15], 'white': [7, 7, 15, 15, 15],
}


class Canvas:
    def __init__(self):
        self.px = [[None] * W for _ in range(H)]

    def set(self, x, y, c):
        x, y = int(round(x)), int(round(y))
        if 0 <= x < W and 0 <= y < H and c is not None:
            self.px[y][x] = c

    def lit(self, nx, ny, nz, ramp, bias=0.0):
        d = max(0.0, nx * LIGHT[0] + ny * LIGHT[1] + nz * LIGHT[2]) + bias
        # thresholds, not a linear split: the top color is a small specular spot
        i = sum(1 for t in (0.18, 0.5, 0.86, 0.985) if d > t)
        return ramp[min(i, len(ramp) - 1)]

    def ellipse(self, cx, cy, rx, ry, ramp, bias=0.0, clip=None):
        for y in range(H):
            for x in range(W):
                dx, dy = (x + 0.5 - cx) / rx, (y + 0.5 - cy) / ry
                r2 = dx * dx + dy * dy
                if r2 <= 1.0 and (clip is None or clip(x, y)):
                    self.set(x, y, self.lit(dx, dy, math.sqrt(max(0.0, 1 - r2)), ramp, bias))

    def poly(self, pts, color):
        ys = [p[1] for p in pts]
        for y in range(int(min(ys)), int(max(ys)) + 1):
            xs = []
            for i in range(len(pts)):
                (x1, y1), (x2, y2) = pts[i], pts[(i + 1) % len(pts)]
                if (y1 <= y + 0.5 < y2) or (y2 <= y + 0.5 < y1):
                    xs.append(x1 + (y + 0.5 - y1) * (x2 - x1) / (y2 - y1))
            xs.sort()
            for a, b in zip(xs[::2], xs[1::2]):
                for x in range(int(round(a)), int(round(b))):
                    self.set(x, y, color)

    def rect(self, x, y, w, h, c):
        for j in range(h):
            for i in range(w):
                self.set(x + i, y + j, c)

    def line(self, x0, y0, x1, y1, c):
        n = int(max(abs(x1 - x0), abs(y1 - y0))) + 1
        for i in range(n + 1):
            t = i / n
            self.set(x0 + (x1 - x0) * t, y0 + (y1 - y0) * t, c)

    def mirror(self, keep_left=True):
        for y in range(H):
            for x in range(W // 2):
                if keep_left:
                    self.px[y][W - 1 - x] = self.px[y][x]

    def rows(self):
        return [''.join('.' if c is None else HEX[c] for c in row) for row in self.px]


def eyes(c, y, xs, color, pupil=None, h=1):
    for x in xs:
        c.rect(x, y, 2, h, color)
        if pupil is not None:
            c.set(x + 1, y + h - 1, pupil)


# ------------------------------------------------------------------ the cast
def cinder_imp():
    c = Canvas()
    c.poly([(8, 3), (10, 0), (11, 4)], 8); c.poly([(20, 3), (18, 0), (17, 4)], 8)     # horns
    c.set(10, 0, 7); c.set(18, 0, 7)
    c.ellipse(14, 8, 7.5, 6, R['red'])
    c.poly([(12, 1), (14, -1), (16, 1), (15, 3), (13, 3)], 14); c.set(14, 0, 15)   # flame tuft
    eyes(c, 6, [10, 16], 14, 0)
    c.line(10, 10, 12, 11, 0); c.line(12, 11, 16, 11, 0); c.line(16, 11, 18, 10, 0)  # grin
    c.set(13, 11, 15); c.set(15, 11, 15)
    c.ellipse(4, 10, 2.5, 2.5, R['ember']); c.ellipse(24, 10, 2.5, 2.5, R['ember'])  # fists
    return c


def ashmaw():
    c = Canvas()
    c.ellipse(14, 6, 12, 6.5, R['stone'])
    for (x0, y0, x1, y1) in [(5, 3, 9, 6), (9, 6, 8, 9), (20, 2, 18, 6), (18, 6, 22, 8), (14, 1, 13, 4)]:
        c.line(x0, y0, x1, y1, 12)
    c.set(8, 9, 14); c.set(22, 8, 14); c.set(13, 4, 14)
    eyes(c, 5, [9, 17], 14, 12)
    c.rect(6, 9, 16, 4, 0)                                                      # jaw
    for x in range(7, 21, 3):
        c.poly([(x, 9), (x + 2, 9), (x + 1, 11)], 15)
        c.poly([(x + 1, 13), (x + 3, 13), (x + 2, 11)], 7)
    c.rect(8, 11, 12, 1, 4); c.rect(10, 12, 8, 1, 12)                           # lava glow in the throat
    return c


def drowned_lantern():
    c = Canvas()
    c.line(14, 0, 14, 1, 8)
    c.rect(10, 1, 8, 1, 6); c.rect(9, 2, 10, 1, 14)                             # cap
    c.rect(9, 3, 1, 8, 6); c.rect(18, 3, 1, 8, 6)                               # frame
    c.rect(10, 3, 8, 8, 1)
    c.ellipse(14, 7.5, 3.2, 3.6, R['cyan'], bias=0.15)
    eyes(c, 6, [12, 15], 0); c.set(13, 9, 0); c.set(14, 9, 0)
    c.rect(9, 11, 10, 1, 14); c.rect(10, 12, 8, 1, 6)
    for x, h in [(11, 13), (14, 13), (17, 13)]:
        c.set(x, h, 3)
    c.line(3, 6, 8, 4, 9); c.line(25, 6, 20, 4, 9)                              # wisps
    c.set(2, 7, 11); c.set(26, 7, 11)
    return c


def queen_brine():
    c = Canvas()
    for x in range(3, 26):                                                     # hair waves
        h = 9 + int(2.5 * math.sin(x * 0.9))
        c.line(x, 4, x, h, 3 if x % 3 else 11)
    c.ellipse(14, 7.5, 6, 6.5, R['blue'])
    for i, x in enumerate([9, 12, 14, 16, 19]):                                # coral crown
        c.line(x, 1, x, 3, 13 if i % 2 else 12)
        c.set(x, 0, 12 if i % 2 else 13)
    c.rect(9, 3, 11, 1, 5)
    eyes(c, 7, [11, 16], 15, 3)
    c.rect(13, 11, 3, 1, 13)
    c.set(8, 10, 11); c.set(20, 10, 11)
    return c


def thornling():
    c = Canvas()
    for a in range(0, 360, 40):                                               # thorns
        r = math.radians(a)
        c.line(14 + 6 * math.cos(r), 7 + 5.2 * math.sin(r), 14 + 10 * math.cos(r), 7 + 7 * math.sin(r), 6)
    c.ellipse(14, 7, 7, 5.8, R['green'])
    eyes(c, 6, [10, 16], 12, 4)
    c.line(11, 10, 17, 10, 2); c.set(12, 11, 15); c.set(16, 11, 15)
    c.ellipse(14, 1.5, 2, 1.5, R['red'])                                      # bud
    return c


def rootmother():
    c = Canvas()
    c.ellipse(14, 3, 13, 3.6, R['green'], bias=0.1)                            # canopy
    for x in [4, 9, 19, 24]:
        c.ellipse(x, 2, 3, 2, R['green'], bias=0.25)
    c.rect(7, 5, 14, 9, 6)                                                      # trunk
    for x in range(7, 21, 3):
        c.line(x, 5, x, 13, 0 if x % 2 else 8)
    c.rect(9, 7, 3, 2, 0); c.rect(16, 7, 3, 2, 0)
    c.set(10, 8, 10); c.set(17, 8, 10); c.set(10, 7, 14); c.set(17, 7, 14)
    c.rect(11, 10, 6, 2, 0); c.set(13, 10, 10); c.set(14, 11, 10)
    c.line(6, 13, 2, 13, 6); c.line(21, 13, 25, 13, 6)                          # roots
    return c


def brass_sentinel():
    c = Canvas()
    c.rect(6, 2, 16, 11, 6)
    c.ellipse(14, 7, 8, 6, R['gold'], clip=lambda x, y: 6 <= x <= 21 and 2 <= y <= 12)
    c.rect(7, 6, 14, 2, 0)                                                      # visor
    c.rect(13, 6, 3, 2, 11); c.set(14, 6, 15)
    for x in range(8, 21, 3):
        c.set(x, 10, 8); c.set(x, 11, 0)
    c.line(14, 0, 14, 2, 8); c.set(14, 0, 12)                                   # antenna
    c.rect(3, 5, 3, 4, 8); c.rect(22, 5, 3, 4, 8)                               # ear bolts
    c.set(4, 6, 7); c.set(23, 6, 7)
    return c


def solarch():
    c = Canvas()
    for a in range(0, 360, 30):                                                # rays
        r = math.radians(a)
        c.line(14 + 7 * math.cos(r), 7 + 6 * math.sin(r), 14 + 13 * math.cos(r), 7 + 7.5 * math.sin(r), 14 if a % 60 else 6)
    c.ellipse(14, 7, 7, 6, R['gold'], bias=0.1)
    c.line(9, 5, 12, 6, 6); c.line(19, 5, 16, 6, 6)                            # brows
    eyes(c, 7, [10, 16], 15, 4)
    c.line(11, 10, 17, 10, 6); c.set(17, 9, 6)                                  # smirk
    return c


def dusk_moth():
    c = Canvas()
    c.ellipse(7, 5, 7, 5, R['violet'], bias=0.05); c.ellipse(21, 5, 7, 5, R['violet'], bias=0.05)
    c.ellipse(8, 11, 5, 3, R['magenta']); c.ellipse(20, 11, 5, 3, R['magenta'])
    for x in (6, 20):
        c.ellipse(x + 1.5, 5, 2.6, 2.2, R['gold'], bias=0.2); c.rect(x + 1, 4, 2, 2, 0); c.set(x + 1, 4, 11)
    c.ellipse(14, 7.5, 2, 6, R['white'])
    c.line(13, 1, 11, -1, 7); c.line(15, 1, 17, -1, 7)
    eyes(c, 3, [12, 15], 0, h=1)
    return c


def dreaming_wyrm():
    c = Canvas()
    c.poly([(4, 0), (10, 4), (7, 6)], 7); c.poly([(24, 0), (18, 4), (21, 6)], 7)  # horns
    c.set(4, 0, 15); c.set(24, 0, 15)
    c.ellipse(14, 6.5, 9, 5.5, R['violet'])
    c.ellipse(14, 10.5, 6.5, 3, R['violet'], bias=-0.1)                        # snout
    c.set(11, 11, 0); c.set(17, 11, 0)                                         # nostrils
    c.line(9, 13, 19, 13, 5)
    c.ellipse(14, 5.5, 3, 2.2, R['gold'], bias=0.35)                           # the one open, dreaming eye
    c.rect(14, 4, 1, 3, 0)
    c.line(7, 6, 10, 7, 0); c.line(21, 6, 18, 7, 0)                            # two closed eyes
    for (x, y, col) in [(2, 8, 11), (26, 8, 13), (3, 12, 13), (25, 12, 11), (1, 4, 15), (27, 4, 15)]:
        c.set(x, y, col)                                                       # dream motes
    return c


def hueless_king():
    c = Canvas()
    for x in range(4, 25):                                                     # cloak
        c.line(x, 8, x, 13, 8 if (x // 2) % 2 else 0)
    c.ellipse(14, 7, 6.5, 6, R['pale'])
    for i, x in enumerate(range(8, 21, 3)):                                    # crown
        c.poly([(x, 3), (x + 1.5, 0), (x + 3, 3)], 7)
        c.set(x + 1, 1, 15)
    c.rect(8, 3, 13, 1, 8)
    c.rect(10, 6, 3, 2, 0); c.rect(16, 6, 3, 2, 0)                             # hollow eyes
    c.set(11, 7, 8); c.set(17, 7, 8)
    c.line(12, 10, 16, 10, 8)
    for (x, y, col) in [(2, 3, 12), (3, 6, 14), (2, 9, 10), (26, 3, 9), (25, 6, 13), (26, 9, 11)]:
        c.set(x, y, col)                                                      # stolen colors orbiting
    return c


CAST = [('PORTRAIT_IMP', cinder_imp), ('PORTRAIT_ASHMAW', ashmaw), ('PORTRAIT_LANTERN', drowned_lantern),
        ('PORTRAIT_BRINE', queen_brine), ('PORTRAIT_THORN', thornling), ('PORTRAIT_ROOT', rootmother),
        ('PORTRAIT_BRASS', brass_sentinel), ('PORTRAIT_SOLARCH', solarch), ('PORTRAIT_MOTH', dusk_moth),
        ('PORTRAIT_WYRM', dreaming_wyrm), ('PORTRAIT_KING', hueless_king)]


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    out = ['/* Generated by tools/make_portraits.py -- do not edit.  Original art. */',
           '#include "portraits.h"', '']
    sprites = []
    for sym, fn in CAST:
        rows = fn().rows()
        sprites.append((sym, rows))
        out.append('static const char *const %s_ROWS[%d] = {' % (sym, H))
        out += ['    "%s",' % r for r in rows]
        out.append('};')
        out.append('const Sprite %s = { %d, %d, %s_ROWS };' % (sym, W, H, sym))
        out.append('')
    with open(os.path.join(here, '..', 'src', 'portraits.c'), 'w') as f:
        f.write('\n'.join(out))
    with open(os.path.join(here, '..', 'src', 'portraits.h'), 'w') as f:
        f.write('/* Generated by tools/make_portraits.py -- do not edit. */\n#ifndef APR_PORTRAITS_H\n#define APR_PORTRAITS_H\n#include "gfx.h"\n')
        f.write('#define PORTRAIT_W %d\n#define PORTRAIT_H %d\n' % (W, H))
        for sym, _ in CAST:
            f.write('extern const Sprite %s;\n' % sym)
        f.write('#endif\n')
    if '--png' in sys.argv:
        from PIL import Image
        S = 8
        img = Image.new('RGB', ((W + 2) * S * 4, (H + 2) * S * 3), (24, 24, 32))
        for i, (sym, rows) in enumerate(sprites):
            ox, oy = (i % 4) * (W + 2) * S + S, (i // 4) * (H + 2) * S + S
            for y, r in enumerate(rows):
                for x, ch in enumerate(r):
                    col = (0, 0, 0) if ch == '.' else VGA[HEX.index(ch)]
                    for j in range(S):
                        for k in range(S):
                            img.putpixel((ox + x * S + k, oy + y * S + j), col)
        img.save(sys.argv[sys.argv.index('--png') + 1])
    print(len(CAST), 'portraits')


if __name__ == '__main__':
    main()
