#!/usr/bin/env python3
"""Turn the Lucky Reels design (direction B) into assets.h.

    python3 -I tools/make_assets.py          (run from the LuckyReels folder)

Inputs in art/:
  symbols.json   the 8 symbols as 10 x 10 grids of 4 px cells, taken from the design's SVGs
  atlas4x.png    every glyph of Silkscreen 400/700 at 12/24 px, drawn by Chrome at 4x exactly
                 like the design page draws its text (scale(4) on a 284 x 76 box)
  metrics.json   the advance of every glyph, measured in the same Chrome
  design/12_symbols.png  the design's own motion-blurred symbols (bottom row)

Text: the design is drawn at 4x and we show it at 1x, so every glyph is box-filtered 4x4 into
16 alpha levels, for a pen on .0, .25, .5 and .75 of a pixel (12 px Silkscreen advances
in steps of 1.5 px, and centred text lands on quarters).
"""
import json, os
from PIL import Image

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ART = os.path.join(HERE, 'art')

CHARS = " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789+-!:/.?,x'%▲▼"
FONTS = [(400, 12), (700, 12), (400, 24), (700, 24)]
NAMES = ['cherry', 'lemon', 'bell', 'clover', 'star', 'diamond', 'seven', 'special']


def c565(r, g, b):
    return ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)


def hexrgb(h):
    h = h.lstrip('#')
    return int(h[0:2], 16), int(h[2:4], 16), int(h[4:6], 16)


def words(vals, per=16, fmt='0x%04X'):
    return '\n'.join('  ' + ','.join(fmt % v for v in vals[i:i + per]) + ','
                     for i in range(0, len(vals), per))


def fonts(out):
    atlas = Image.open(os.path.join(ART, 'atlas4x.png')).convert('L')
    metrics = json.load(open(os.path.join(ART, 'metrics.json')))
    y = 0
    for fi, (weight, size) in enumerate(FONTS):
        cell = size * 2                      # 1x cell in the atlas page
        m = metrics['%d_%d' % (weight, size)]
        glyphs, data = [], []
        for i, ch in enumerate(CHARS):
            big = atlas.crop((i * cell * 4, y * 4, (i + 1) * cell * 4, (y + cell) * 4))
            adv4 = int(round(m[ch] * 4))     # advance in quarter pixels
            for phase in (0, 1, 2, 3):       # pen at x.0, .25, .5, .75
                # shift right by `phase` device px, then box filter 4x4
                sh = Image.new('L', (big.width + 4, big.height), 0)
                sh.paste(big, (phase, 0))
                w1, h1 = sh.width // 4, sh.height // 4
                a = []
                for yy in range(h1):
                    row = []
                    for xx in range(w1):
                        s = 0
                        for dy in range(4):
                            for dx in range(4):
                                s += sh.getpixel((xx * 4 + dx, yy * 4 + dy))
                        row.append(int(s / 16 / 255 * 15 + 0.5))
                    a.append(row)
                xs = [xx for xx in range(w1) if any(a[yy][xx] for yy in range(h1))]
                ys = [yy for yy in range(h1) if any(a[yy][xx] for xx in range(w1))]
                if not xs:
                    glyphs.append((0, 0, 0, 0, len(data), adv4)); continue
                x0, x1, y0, y1 = xs[0], xs[-1] + 1, ys[0], ys[-1] + 1
                off = len(data)
                nib = [a[yy][xx] for yy in range(y0, y1) for xx in range(x0, x1)]
                if len(nib) % 2: nib.append(0)
                for k in range(0, len(nib), 2):
                    data.append(nib[k] | (nib[k + 1] << 4))
                glyphs.append((x0, y0, x1 - x0, y1 - y0, off, adv4))
        y += cell
        nm = 'F%d_%d' % (size, weight)
        out.append('static const uint8_t %s_bits[] = {' % nm)
        out.append(words(data, 24, '0x%02X'))
        out.append('};')
        out.append('static const LGlyph %s_g[] = {  // per char: pen at .0 .25 .5 .75' % nm)
        for g in glyphs:
            out.append('  {%d,%d,%d,%d,%d,%d},' % g)
        out.append('};')
        out.append('static const LFont %s = {%s_bits, %s_g};' % (nm, nm, nm))
        out.append('')


def grid_rgba(cells, scale):
    """Draw a 10x10 grid with cells of `scale` device px (rounded edges like crispEdges)."""
    n = int(round(10 * scale))
    im = Image.new('RGBA', (n, n), (0, 0, 0, 0))
    px = im.load()
    for cx, cy, f in cells:
        r, g, b = hexrgb(f)
        x0, x1 = int(round(cx * scale)), int(round((cx + 1) * scale))
        y0, y1 = int(round(cy * scale)), int(round((cy + 1) * scale))
        for yy in range(y0, y1):
            for xx in range(x0, x1):
                px[xx, yy] = (r, g, b, 255)
    return im


def box(im, f):
    """Premultiplied box filter by f."""
    w, h = im.width // f, im.height // f
    src = im.load()
    out = []
    for y in range(h):
        for x in range(w):
            r = g = b = a = 0
            for dy in range(f):
                for dx in range(f):
                    pr, pg, pb, pa = src[x * f + dx, y * f + dy]
                    r += pr * pa; g += pg * pa; b += pb * pa; a += pa
            if a:
                out.append((r // a, g // a, b // a, a // (f * f)))
            else:
                out.append((0, 0, 0, 0))
    return w, h, out


def blur_v(rgb, sigma):
    """Vertical gaussian on a 40x40 premultiplied-over-black image, clipped to 40x40."""
    import math
    k = [math.exp(-(i * i) / (2 * sigma * sigma)) for i in range(-12, 13)]
    s = sum(k); k = [v / s for v in k]
    res = []
    for y in range(40):
        for x in range(40):
            acc = [0.0, 0.0, 0.0]
            for j, kv in enumerate(k):
                yy = y + j - 12
                if 0 <= yy < 40:
                    p = rgb[yy * 40 + x]
                    for c in range(3): acc[c] += p[c] * kv
            res.append(tuple(int(min(255, v + 0.5)) for v in acc))
    return res


def sprites(out):
    sym = json.load(open(os.path.join(ART, 'symbols.json')))
    design = Image.open(os.path.join(ART, 'design', '12_symbols.png')).convert('RGB')
    sharp, blur1, blur2, s60, s50 = [], [], [], [], []
    for k, n in enumerate(NAMES):
        im = grid_rgba(sym[n], 4)
        rgb = [(r, g, b) if a else (0, 0, 0) for r, g, b, a in im.getdata()]
        sharp.append([c565(*p) for p in rgb])
        # the design's own blur (sigma 3.5), cut from its symbol sheet
        d = design.crop((8 + 48 * k, 60, 8 + 48 * k + 40, 100))
        blur2.append([c565(*p) for p in d.getdata()])
        blur1.append([c565(*p) for p in blur_v(rgb, 1.6)])
        # small versions with alpha: 0.6 (attract, jackpot) and 0.5 (pay table)
        for lst, sc in ((s60, 2.4), (s50, 2.0)):
            w, h, px = box(grid_rgba(sym[n], 4 * sc), 4)
            lst.append((w, [c565(r, g, b) for r, g, b, a in px], [a for r, g, b, a in px]))
    for nm, lst in (('SYM', sharp), ('SYM_B1', blur1), ('SYM_B2', blur2)):
        out.append('static const uint16_t %s[8][1600] = {' % nm)
        for v in lst:
            out.append(' {'); out.append(words(v, 20)); out.append(' },')
        out.append('};')
    for nm, lst in (('SYM60', s60), ('SYM50', s50)):
        w = lst[0][0]
        out.append('#define %s_W %d' % (nm, w))
        out.append('static const uint16_t %s_px[8][%d] = {' % (nm, w * w))
        for v in lst:
            out.append(' {'); out.append(words(v[1], 24)); out.append(' },')
        out.append('};')
        out.append('static const uint8_t %s_a[8][%d] = {' % (nm, w * w))
        for v in lst:
            out.append(' {'); out.append(words(v[2], 24, '%d')); out.append(' },')
        out.append('};')


def main():
    out = ['// assets.h - made by tools/make_assets.py from the Lucky Reels design (B). Do not edit.',
           '#pragma once', '#include <stdint.h>', '',
           '// One glyph: box from the pen (x, y = top of the text line), 4-bit alpha, two per byte',
           'struct LGlyph { int8_t x, y; uint8_t w, h; uint32_t off; uint8_t adv4; };',
           'struct LFont { const uint8_t *bits; const LGlyph *g; };',
           'static const char LCHARS[] = "%s";' % CHARS.replace('▲', '^').replace('▼', '_'),
           '']
    fonts(out)
    sprites(out)
    open(os.path.join(HERE, 'assets.h'), 'w').write('\n'.join(out) + '\n')
    print('assets.h written')


main()
