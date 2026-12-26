#!/usr/bin/env python3
"""ANetPRISM HD gem sprites: writes src/gems_data.c (a PPM sprite sheet and its
PBM mask for each cell size, for SyncTERM's LoadPPM / LoadPBMBlob / Paste).
Needs Pillow.

  python3 tools/make_gems.py [--png sheet.png]

Each tile is one board cell, six character cells by two.  There is a sheet
for each size of character cell SyncTERM's screen modes have (CELLS below):
the fewer or narrower the pixels, the bigger they are on the screen, so the
same drawing is just sampled at another size.
The art is drawn in display space (a VGA pixel is 1.2 times as tall as it is
wide) at 8x, then shrunk, so edges are smooth and shapes look round.  The
mask is the 50% alpha line; edge pixels are pre-blended over the black board.  SyncTERM reads PPM samples as BT.709-encoded and shows them as sRGB,
so the sheet is BT.709-encoded here to come out as drawn.

Sheet layout (4 x 4 tiles): 0-5 ruby sapphire emerald topaz amethyst
diamond, 6 gloom stone, 7-10 the prism gem in four hue phases, 11 a flash
fill (drawn through a gem's mask), 12 flare across, 13 flare down, 14 nova,
15 frost (overlays, each with its own mask)."""
import hashlib, math, pathlib, sys
from PIL import Image, ImageDraw, ImageFilter

TW, TH, COLS, ROWS = 48, 32, 4, 4
CELLS = [(8, 16),       # 80x25, LCD 80x25, 80x30, 132x25 and others
         (9, 16),       # VGA 80x25
         (8, 14),       # EGA 80x25, 80x28, 132x28, 132x34
         (8, 8)]        # 80x43, 80x50, 80x60 and their 132 column ones
S = 8
DW, DH = TW * S, round(TH * 1.2 * S)        # display-space canvas for one tile
CX, CY = DW / 2, DH / 2
BG = (0, 0, 0)
LIGHT = (-0.55, -0.83)

def lerp(a, b, t): return tuple(round(a[i] + (b[i] - a[i]) * t) for i in range(3))
def shade(c, k):
    return lerp(c, (255, 255, 255), k) if k >= 0 else lerp(c, (0, 0, 0), -k)
def hsv(h, s, v):
    import colorsys
    r, g, b = colorsys.hsv_to_rgb((h % 360) / 360, s, v)
    return (round(r * 255), round(g * 255), round(b * 255))

def poly(n, r, rot=0, sx=1.0, sy=1.0, cx=CX, cy=CY):
    return [(cx + math.cos(rot + 2 * math.pi * i / n) * r * sx, cy + math.sin(rot + 2 * math.pi * i / n) * r * sy) for i in range(n)]

def faceted(d, outline, base, table=0.48, shift=(-0.06, -0.08), facet_colors=None, matte=False):
    """outer facets between the outline and a smaller table, lit from the top left"""
    n = len(outline)
    mx = sum(p[0] for p in outline) / n; my = sum(p[1] for p in outline) / n
    tab = [(mx + (x - mx) * table + shift[0] * DW * 0.5, my + (y - my) * table + shift[1] * DH * 0.5) for x, y in outline]
    for i in range(n):
        a, b = outline[i], outline[(i + 1) % n]
        ta, tb = tab[i], tab[(i + 1) % n]
        ex, ey = (a[0] + b[0]) / 2 - mx, (a[1] + b[1]) / 2 - my
        l = math.hypot(ex, ey) or 1
        dot = (ex * LIGHT[0] + ey * LIGHT[1]) / l
        col = facet_colors[i] if facet_colors else base
        k = 0.55 * dot - (0.05 if matte else 0.1)
        d.polygon([a, b, tb, ta], fill=shade(col, max(-0.75, min(0.6, k))))
    tc = facet_colors[0] if facet_colors else base
    d.polygon(tab, fill=shade(tc, 0.18 if not matte else 0.02))
    # facet edges: thin lighter lines toward the light, darker away
    for i in range(n):
        d.line([outline[i], tab[i]], fill=shade(facet_colors[i] if facet_colors else base, 0.35 if i % 2 else -0.35), width=S)
    d.line(tab + [tab[0]], fill=shade(tc, 0.45), width=S)
    d.line(outline + [outline[0]], fill=shade(tc, -0.6), width=round(S * 1.4))
    return tab

def glint(d, x, y, r):
    d.polygon([(x - r, y), (x, y - r * 0.28), (x + r, y), (x, y + r * 0.28)], fill=(255, 255, 255))
    d.polygon([(x, y - r * 1.1), (x + r * 0.28, y), (x, y + r * 1.1), (x - r * 0.28, y)], fill=(255, 255, 255))
    d.ellipse([x - r * 0.3, y - r * 0.3, x + r * 0.3, y + r * 0.3], fill=(255, 255, 255))

R = 0.42 * DH
def gem_ruby(d):        # trillion: a triangle
    o = poly(3, R * 1.12, -math.pi / 2, 1.08, 1.0, CY=None) if False else [(CX, CY - R * 1.05), (CX + R * 1.12, CY + R * 0.82), (CX - R * 1.12, CY + R * 0.82)]
    t = faceted(d, o, (225, 25, 55), 0.5, (0, 0.02)); glint(d, CX - R * 0.22, CY - R * 0.25, R * 0.3)
def gem_sapphire(d):    # cushion: a square with cut corners
    r = R * 0.92; c = r * 0.3
    o = [(CX - r + c, CY - r), (CX + r - c, CY - r), (CX + r, CY - r + c), (CX + r, CY + r - c), (CX + r - c, CY + r), (CX - r + c, CY + r), (CX - r, CY + r - c), (CX - r, CY - r + c)]
    faceted(d, o, (35, 100, 245), 0.55); glint(d, CX - r * 0.45, CY - r * 0.45, R * 0.3)
def gem_emerald(d):     # heart
    o = []
    for i in range(28):
        t = 2 * math.pi * i / 28
        x = 16 * math.sin(t) ** 3; y = -(13 * math.cos(t) - 5 * math.cos(2 * t) - 2 * math.cos(3 * t) - math.cos(4 * t))
        o.append((CX + x * R / 15.5, CY + y * R / 15.5 - R * 0.05))
    o = o[::2]
    faceted(d, o, (25, 195, 85), 0.5, (-0.04, -0.06)); glint(d, CX - R * 0.42, CY - R * 0.4, R * 0.28)
def gem_topaz(d):       # a rhombus, tall
    o = [(CX, CY - R * 1.1), (CX + R * 0.95, CY), (CX, CY + R * 1.1), (CX - R * 0.95, CY)]
    o = [o[0], ((o[0][0] + o[1][0]) / 2 + R * 0.08, (o[0][1] + o[1][1]) / 2 - R * 0.08), o[1], ((o[1][0] + o[2][0]) / 2 + R * 0.06, (o[1][1] + o[2][1]) / 2 + R * 0.06),
         o[2], ((o[2][0] + o[3][0]) / 2 - R * 0.06, (o[2][1] + o[3][1]) / 2 + R * 0.06), o[3], ((o[3][0] + o[0][0]) / 2 - R * 0.08, (o[3][1] + o[0][1]) / 2 - R * 0.08)]
    faceted(d, o, (250, 185, 25), 0.48); glint(d, CX - R * 0.25, CY - R * 0.42, R * 0.3)
def gem_amethyst(d):    # an orb: a glossy sphere
    base = (165, 60, 235)
    for k in range(60, 0, -1):
        f = k / 60
        r = R * 1.0 * f
        ox, oy = -R * 0.32 * (1 - f), -R * 0.36 * (1 - f)
        col = shade(base, -0.55 + (1 - f) * 0.95)
        d.ellipse([CX + ox - r, CY + oy - r, CX + ox + r, CY + oy + r], fill=col)
    d.ellipse([CX - R, CY - R, CX + R, CY + R], outline=shade(base, -0.65), width=round(S * 1.4))
    d.ellipse([CX - R * 0.62, CY - R * 0.7, CX - R * 0.12, CY - R * 0.35], fill=shade(base, 0.75))
    glint(d, CX - R * 0.38, CY - R * 0.52, R * 0.26)
    d.arc([CX - R * 0.8, CY - R * 0.8, CX + R * 0.8, CY + R * 0.8], 20, 110, fill=shade(base, 0.25), width=S)
def gem_diamond(d):     # a brilliant: flat crown, pointed pavilion
    w = R * 1.12
    o = [(CX - w * 0.55, CY - R * 0.8), (CX + w * 0.55, CY - R * 0.8), (CX + w, CY - R * 0.2), (CX, CY + R * 1.05), (CX - w, CY - R * 0.2)]
    base = (150, 230, 250)
    d.polygon(o, fill=shade(base, -0.1))
    girdle = CY - R * 0.2
    pts = [(CX - w, girdle), (CX - w * 0.5, girdle), (CX, girdle), (CX + w * 0.5, girdle), (CX + w, girdle)]
    tip = (CX, CY + R * 1.05)
    for i in range(4):
        d.polygon([pts[i], pts[i + 1], tip], fill=shade(base, [-0.05, 0.25, -0.35, -0.15][i]))
    crown = [(CX - w * 0.55, CY - R * 0.8), (CX - w * 0.18, CY - R * 0.8), (CX + w * 0.18, CY - R * 0.8), (CX + w * 0.55, CY - R * 0.8)]
    d.polygon([pts[0], crown[0], crown[1], pts[1]], fill=shade(base, 0.35))
    d.polygon([pts[1], crown[1], crown[2], pts[3]], fill=shade(base, 0.6))
    d.polygon([pts[3], crown[2], crown[3], pts[4]], fill=shade(base, 0.05))
    for a in pts[1:4]: d.line([a, tip], fill=shade(base, 0.5), width=S)
    d.line([pts[0], pts[4]], fill=shade(base, 0.7), width=S)
    d.line(o + [o[0]], fill=shade(base, -0.55), width=round(S * 1.4))
    glint(d, CX - w * 0.3, CY - R * 0.55, R * 0.32)
def gem_gloom(d):       # a rough, dull stone with cracks
    import random
    rnd = random.Random(7)
    o = [(CX + math.cos(a) * R * (0.85 + rnd.random() * 0.2) * 1.05, CY + math.sin(a) * R * (0.85 + rnd.random() * 0.2)) for a in [2 * math.pi * i / 11 for i in range(11)]]
    faceted(d, o, (92, 92, 106), 0.55, (-0.03, -0.05), matte=True)
    for a, b in [((CX - R * 0.2, CY - R * 0.6), (CX + R * 0.05, CY)), ((CX + R * 0.05, CY), (CX - R * 0.15, CY + R * 0.5)), ((CX + R * 0.05, CY), (CX + R * 0.55, CY + R * 0.2))]:
        d.line([a, b], fill=(30, 30, 38), width=round(S * 1.3))
def gem_prism(phase):   # a ten-point star in every color
    def draw(d):
        o = []
        for i in range(10):
            r = R * (1.12 if i % 2 == 0 else 0.5)
            a = -math.pi / 2 + i * math.pi / 5
            o.append((CX + math.cos(a) * r, CY + math.sin(a) * r))
        cols = [hsv(phase * 90 + i * 36, 0.8, 1.0) for i in range(10)]
        faceted(d, o, cols[0], 0.42, (0, 0), facet_colors=cols)
        glint(d, CX, CY, R * 0.34)
    return draw

def flash(d): d.rectangle([0, 0, DW, DH], fill=(255, 248, 215))
def flare(horizontal):
    def draw(d):
        g = (255, 214, 60)
        if horizontal:
            d.polygon([(DW * 0.03, CY), (DW * 0.16, CY - R * 0.22), (DW * 0.84, CY - R * 0.22), (DW * 0.97, CY), (DW * 0.84, CY + R * 0.22), (DW * 0.16, CY + R * 0.22)], fill=g)
            d.rectangle([DW * 0.18, CY - R * 0.08, DW * 0.82, CY + R * 0.08], fill=(255, 255, 235))
        else:
            d.polygon([(CX, DH * 0.02), (CX + R * 0.28, DH * 0.15), (CX + R * 0.28, DH * 0.85), (CX, DH * 0.98), (CX - R * 0.28, DH * 0.85), (CX - R * 0.28, DH * 0.15)], fill=g)
            d.rectangle([CX - R * 0.1, DH * 0.17, CX + R * 0.1, DH * 0.83], fill=(255, 255, 235))
    return draw
def nova(d):
    for x, y in [(DW * 0.14, DH * 0.17), (DW * 0.86, DH * 0.17), (DW * 0.14, DH * 0.83), (DW * 0.86, DH * 0.83)]:
        glint(d, x, y, R * 0.34)
    glint(d, CX, CY, R * 0.55)
    d.ellipse([CX - R * 0.18, CY - R * 0.18, CX + R * 0.18, CY + R * 0.18], fill=(255, 220, 90))
def frost(d):
    ice = (200, 240, 255)
    w = round(S * 2.2)
    d.rounded_rectangle([w, w, DW - w, DH - w], radius=R * 0.35, outline=ice, width=w)
    for x0, y0, x1, y1 in [(0.2, 0.3, 0.38, 0.12), (0.62, 0.88, 0.8, 0.7), (0.72, 0.2, 0.86, 0.34), (0.12, 0.7, 0.24, 0.82)]:
        d.line([(DW * x0, DH * y0), (DW * x1, DH * y1)], fill=(240, 252, 255), width=round(S * 1.2))

TILES = [gem_ruby, gem_sapphire, gem_emerald, gem_topaz, gem_amethyst, gem_diamond, gem_gloom,
         gem_prism(0), gem_prism(1), gem_prism(2), gem_prism(3), flash, flare(True), flare(False), nova, frost]

def bt709(v):
    s = v / 255
    lin = s / 12.92 if s <= 0.04045 else ((s + 0.055) / 1.055) ** 2.4
    e = 4.5 * lin if lin < 0.018 else 1.099 * lin ** 0.45 - 0.099
    return max(0, min(255, round(e * 255)))

def render(fn, tw, th):
    im = Image.new('RGBA', (DW, DH), (0, 0, 0, 0))
    fn(ImageDraw.Draw(im))
    small = im.convert('RGBa').resize((tw, th), Image.LANCZOS).convert('RGBA')
    rgb, mask = [], []
    for y in range(th):
        for x in range(tw):
            r, g, b, a = small.getpixel((x, y))
            t = a / 255
            on = a >= 128
            mask.append(1 if on else 0)
            rgb.append(lerp(BG, (r, g, b), t) if on else BG)
    return rgb, mask

def make_sheet(tw, th):
    """the sheet with tiles of tw x th pixels: (rgb rows, mask rows, PPM, PBM)"""
    W, H = tw * COLS, th * ROWS
    sheet = [[BG] * W for _ in range(H)]; bits = [[0] * W for _ in range(H)]
    for i, fn in enumerate(TILES):
        rgb, mask = render(fn, tw, th)
        ox, oy = (i % COLS) * tw, (i // COLS) * th
        for y in range(th):
            for x in range(tw):
                sheet[oy + y][ox + x] = rgb[y * tw + x]; bits[oy + y][ox + x] = mask[y * tw + x]
    ppm = bytearray(f'P6\n{W} {H}\n255\n'.encode())
    for y in range(H):
        for x in range(W): ppm += bytes(bt709(c) for c in sheet[y][x])
    pbm = bytearray(f'P4\n{W} {H}\n'.encode())
    for y in range(H):
        for x0 in range(0, W, 8):
            v = 0
            for k in range(8): v = v << 1 | (bits[y][x0 + k] if x0 + k < W else 0)
            pbm.append(v)
    return sheet, bits, ppm, pbm

def main():
    root = pathlib.Path(__file__).resolve().parent.parent
    def arr(b):
        return ',\n'.join(','.join(str(x) for x in b[i:i + 24]) for i in range(0, len(b), 24))
    out = ['/* ANetPRISM -- HD gem sprites.  Generated by tools/make_gems.py: do not edit. */',
           '#include "gems.h"', '']
    table = []
    for cw, ch in CELLS:
        tw, th, n = 6 * cw, 2 * ch, f'{cw}X{ch}'
        sheet, bits, ppm, pbm = make_sheet(tw, th)
        W, H = tw * COLS, th * ROWS
        if '--png' in sys.argv:
            img = Image.new('RGB', (W, H))
            for y in range(H):
                for x in range(W): img.putpixel((x, y), sheet[y][x] if bits[y][x] else (60, 0, 60))
            path = pathlib.Path(sys.argv[sys.argv.index('--png') + 1])
            img.resize((TW * COLS * 3, round(TH * ROWS * 3 * 1.2)), Image.NEAREST).save(path.with_name(f'{path.stem}-{cw}x{ch}{path.suffix}'))
        name = 'aprgem-' + hashlib.sha256(bytes(ppm)).hexdigest()[:10] + '.ppm'
        out += [f'static const unsigned char PPM{n}[{len(ppm)}] = {{', arr(ppm), '};',
                f'static const unsigned char PBM{n}[{len(pbm)}] = {{', arr(pbm), '};']
        table.append(f'    {{ {cw}, {ch}, {tw}, {th}, "{name}", PPM{n}, sizeof PPM{n}, PBM{n}, sizeof PBM{n} }},')
        print(f'{cw}x{ch} cells:', name, len(ppm), 'bytes PPM,', len(pbm), 'bytes PBM')
    out += ['const GemSheet GEM_SHEETS[GEM_NSHEETS] = {'] + table + ['};', '']
    (root / 'src/gems_data.c').write_text('\n'.join(out))

main()
