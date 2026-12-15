# Make Assets.h for RateDesk: the design's fonts and the 31 pixel flags.
#
#   Big Shoulders Display (variable, weight axis) and Barlow Condensed
#   SemiBold / Bold, all SIL Open Font License 1.1, from fonts.google.com
#
# Usage (needs `pip install pillow`):
#   python3 make_assets.py BigShouldersDisplay[wght].ttf BarlowCondensed-SemiBold.ttf \
#       BarlowCondensed-Bold.ttf > ../Assets.h
#
# The flags are drawn here, rectangle by rectangle, exactly as in the design
# ("11 FLAGS - 31 currencies", 24 x 16 pixels each).
import math, sys
from PIL import Image, ImageDraw, ImageFont

big_path, semi_path, bold_path = sys.argv[1:4]
ASCII = [chr(c) for c in range(32, 127)]
EXTRA = list("·≥≤…›×") + ["→", "✓"]          # the last two are drawn here (not in Barlow)
NUM = list(" 0123456789.,-+")

# name, file, weight (None: static font), pixel size, characters
fonts = [
    ("F_TILE", big_path, 700, 32, NUM),            # the flap digits (cards 38 high)
    ("F_D30", big_path, 800, 30, ASCII),           # menu items
    ("F_D24", big_path, 800, 24, ASCII),           # amounts, setup titles
    ("F_D20", big_path, 800, 20, ASCII),           # PRESS, addresses, the word mark
    ("F_D18", big_path, 800, 18, ASCII),           # the step box
    ("F_S12", semi_path, None, 12, ASCII + EXTRA), # every small text
    ("F_B12", bold_path, None, 12, ASCII + EXTRA), # small titles
    ("F_B14", bold_path, None, 14, ASCII + EXTRA), # option boxes
]

out = []
out.append("// Made by tools/make_assets.py - do not edit by hand.")
out.append("// Fonts: Big Shoulders Display and Barlow Condensed (SIL Open Font License 1.1).")
out.append("// Each glyph is an 8-bit coverage map placed on its baseline. Flags: RGB565, 24 x 16.")
out.append("#pragma once")
out.append("#include <stdint.h>")
out.append("")
out.append("struct RGlyph { uint32_t at; uint16_t code; uint8_t w, h; int8_t x, y; uint16_t adv16; };")
out.append("struct RFont  { uint8_t count; const RGlyph *glyphs; const uint8_t *bits; uint8_t asc, desc, size; };")
out.append("")


def dump(name, ctype, data, per=32):
    out.append(f"static const {ctype} {name}[] = {{")
    for i in range(0, len(data), per):
        out.append("  " + ",".join(str(b) for b in data[i:i + per]) + ",")
    out.append("};")


def drawn(ch, size):
    """Arrow and tick for Barlow, which has neither: 1 px strokes on the pixel grid."""
    s = size / 12
    if ch == "→":
        w, h = round(9 * s), round(7 * s)
        im = Image.new("L", (w, h), 0)
        d = ImageDraw.Draw(im)
        m = h // 2
        d.line([(0, m), (w - 1, m)], fill=255)
        d.line([(w - 1 - m, 0), (w - 1, m), (w - 1 - m, h - 1)], fill=255)
        return im, 0, -round(7.5 * s), w + round(2 * s)
    if ch == "✓":
        w, h = round(8 * s), round(7 * s)
        im = Image.new("L", (w, h), 0)
        d = ImageDraw.Draw(im)
        d.line([(0, h - 4), (2, h - 1), (w - 1, 0)], fill=255, width=max(1, round(1.4 * s)))
        return im, 0, -round(8 * s), w + round(2 * s)
    return None


for name, path, weight, size, chars in fonts:
    f = ImageFont.truetype(path, size)
    if weight:
        f.set_variation_by_axes([weight])
    asc, desc = f.getmetrics()
    glyphs, bits = [], []
    for ch in chars:
        d = drawn(ch, size) if path != big_path else None
        at = len(bits)
        if d:
            im, x0, y0, adv = d
            bits.extend(im.tobytes())
            glyphs.append((at, ord(ch), im.width, im.height, x0, y0, adv * 16))
            continue
        adv = f.getlength(ch)
        x0, y0, x1, y1 = f.getbbox(ch, anchor="ls")
        w, h = max(0, x1 - x0), max(0, y1 - y0)
        if w and h:
            im = Image.new("L", (w, h), 0)
            ImageDraw.Draw(im).text((-x0, -y0), ch, font=f, fill=255, anchor="ls")
            bits.extend(im.tobytes())
        glyphs.append((at, ord(ch), w, h, x0, y0, round(adv * 16)))
    lo = name.lower()
    dump(lo + "_bits", "uint8_t", bits)
    out.append(f"static const RGlyph {lo}_glyphs[] = {{")
    for g in glyphs:
        out.append("  {%d,%d,%d,%d,%d,%d,%d}," % g)
    out.append("};")
    out.append(f"static const RFont {name} = {{ {len(chars)}, {lo}_glyphs, {lo}_bits, {asc}, {desc}, {size} }};")
    out.append("")

# ── Flags (the design's Flags board, drawn the same way) ─────────────────────
W, RD, BL, NV, GR, YL, BK = '#F4F4F4', '#D0263A', '#1B3F9A', '#0B2A6B', '#1E8E4A', '#FFD21F', '#111111'


def rgb(h):
    h = h.lstrip('#')
    return tuple(int(h[i:i + 2], 16) for i in (0, 2, 4))


flags = []


def add(code, bg, fn):
    im = Image.new("RGB", (24, 16), rgb(bg))
    d = ImageDraw.Draw(im)

    def R(x, y, w, h, c):
        x0, y0 = int(math.floor(x + 0.5)), int(math.floor(y + 0.5))
        x1, y1 = int(math.floor(x + w + 0.5)), int(math.floor(y + h + 0.5))
        if x1 > x0 and y1 > y0:
            d.rectangle([x0, y0, x1 - 1, y1 - 1], fill=rgb(c))

    def jsround(v):
        return int(math.floor(v + 0.5))

    def H(cs):
        for i, c in enumerate(cs):
            a, b = jsround(i * 16 / len(cs)), jsround((i + 1) * 16 / len(cs))
            R(0, a, 24, b - a, c)

    def V(cs):
        for i, c in enumerate(cs):
            R(i * 8, 0, 8, 16, c)

    def disc(cx, cy, r, c, frm=None, to=None):
        for yy in range(-r, r):
            if frm is not None and (yy < frm or yy >= to):
                continue
            hh = jsround(math.sqrt(r * r - (yy + .5) * (yy + .5)))
            if hh > 0:
                R(cx - hh, cy + yy, 2 * hh, 1, c)

    def S(x, y, c):
        R(x - 1, y, 3, 1, c)
        R(x, y - 1, 1, 3, c)

    def tri(w, c):
        for y in range(16):
            k = jsround(w * (1 - abs(y + .5 - 8) / 8))
            if k > 0:
                R(0, y, k, 1, c)

    def union():
        R(0, 0, 12, 8, NV)
        for x in range(12):
            y = math.floor(x * 8 / 12)
            R(x, y, 1, 1, W)
            R(x, 7 - y, 1, 1, W)
        R(0, 3, 12, 2, W)
        R(5, 0, 2, 8, W)
        R(0, 3, 12, 1, RD)
        R(5, 0, 1, 8, RD)

    fn(dict(R=R, H=H, V=V, disc=disc, S=S, tri=tri, union=union))
    flags.append((code, im))


def f_eur(g):
    for k in range(12):
        a = k / 12 * math.pi * 2
        g['R'](12 + round(5 * math.cos(a) + 1e-9), 8 + int(math.floor(5 * math.sin(a) + 0.5)) - 1, 1, 1, YL)


add('EUR', '#1E3A9C', f_eur)


def f_usd(g):
    for i in range(8):
        if i % 2 == 0:
            g['R'](0, i * 2, 24, 2, '#C8233C')
    g['R'](0, 0, 11, 8, '#203A7A')
    for x, y in [[2, 2], [5, 2], [8, 2], [3, 5], [6, 5]]:
        g['R'](x, y, 1, 1, W)


add('USD', W, f_usd)
add('JPY', W, lambda g: g['disc'](12, 8, 5, '#C8102E'))


def f_gbp(g):
    R = g['R']
    for x in range(24):
        y = math.floor(x * 16 / 24)
        R(x, y - 1, 1, 3, W); R(x, 14 - y, 1, 3, W); R(x, y, 1, 1, RD); R(x, 15 - y, 1, 1, RD)
    R(9, 0, 6, 16, W); R(0, 5, 24, 6, W); R(10, 0, 4, 16, RD); R(0, 6, 24, 4, RD)


add('GBP', NV, f_gbp)
add('CHF', '#DA291C', lambda g: (g['R'](10, 3, 4, 10, W), g['R'](7, 6, 10, 4, W)))


def f_cny(g):
    R = g['R']; Y = '#FFDE00'
    R(2, 5, 5, 1, Y); R(4, 3, 1, 5, Y); R(3, 4, 3, 3, Y)
    for x, y in [[9, 2], [11, 4], [11, 7], [9, 9]]:
        R(x, y, 1, 1, Y)


add('CNY', '#DE2910', f_cny)


def f_aud(g):
    R, S = g['R'], g['S']
    g['union'](); R(3, 11, 5, 1, W); R(5, 9, 1, 5, W)
    S(18, 3, W); S(21, 7, W); S(15, 8, W); S(18, 13, W)


add('AUD', BL, f_aud)


def f_nzd(g):
    S = g['S']
    g['union'](); S(18, 4, W); S(18, 4, RD); S(21, 8, RD); S(15, 8, RD); S(18, 13, RD)


add('NZD', NV, f_nzd)


def f_cad(g):
    R = g['R']
    R(0, 0, 6, 16, RD); R(18, 0, 6, 16, RD); R(11, 3, 2, 11, RD); R(9, 5, 6, 5, RD); R(8, 6, 8, 2, RD); R(10, 4, 4, 1, RD)


add('CAD', W, f_cad)


def f_hkd(g):
    R = g['R']
    R(11, 3, 2, 4, W); R(14, 6, 4, 2, W); R(13, 9, 2, 3, W); R(9, 9, 2, 3, W); R(6, 6, 4, 2, W); R(11, 7, 2, 2, '#DE2910')


add('HKD', '#DE2910', f_hkd)


def f_sgd(g):
    R, disc = g['R'], g['disc']
    R(0, 0, 24, 8, '#EF3340'); disc(5, 4, 3, W); disc(6, 4, 3, '#EF3340')
    for x, y in [[8, 2], [10, 2], [11, 4], [9, 5], [7, 4]]:
        R(x, y, 1, 1, W)


add('SGD', W, f_sgd)


def f_krw(g):
    R, disc = g['R'], g['disc']
    disc(12, 8, 4, '#CD2E3A'); disc(12, 8, 4, '#0047A0', 0, 4)
    for x, y in [[3, 2], [3, 4], [17, 2], [17, 4], [3, 11], [3, 13], [17, 11], [17, 13]]:
        R(x, y, 4, 1, BK)


add('KRW', W, f_krw)
add('THB', W, lambda g: (g['R'](0, 0, 24, 3, '#A51931'), g['R'](0, 5, 24, 6, '#2D2A4A'), g['R'](0, 13, 24, 3, '#A51931')))


def f_inr(g):
    R = g['R']
    R(0, 0, 24, 5, '#FF9933'); R(0, 11, 24, 5, '#138808'); g['disc'](12, 8, 2, '#000080'); R(11, 7, 2, 2, W)


add('INR', W, f_inr)
add('IDR', W, lambda g: g['R'](0, 0, 24, 8, '#CE1126'))


def f_myr(g):
    R, disc = g['R'], g['disc']
    for i in range(8):
        if i % 2 == 0:
            R(0, i * 2, 24, 2, '#CC0001')
    R(0, 0, 12, 9, '#010066'); disc(4, 4, 3, YL); disc(5, 4, 3, '#010066'); g['S'](9, 4, YL)


add('MYR', W, f_myr)


def f_php(g):
    g['R'](0, 8, 24, 8, '#CE1126'); g['tri'](11, W); g['disc'](4, 8, 2, '#FCD116')


add('PHP', '#0038A8', f_php)


def f_ils(g):
    R = g['R']; B = '#0038B8'
    R(0, 2, 24, 2, B); R(0, 12, 24, 2, B); R(11, 5, 2, 1, B); R(10, 6, 1, 1, B); R(13, 6, 1, 1, B); R(9, 7, 6, 1, B)
    R(9, 8, 1, 1, B); R(14, 8, 1, 1, B); R(9, 9, 6, 1, B); R(10, 10, 1, 1, B); R(13, 10, 1, 1, B); R(11, 11, 2, 1, B)


add('ILS', W, f_ils)
add('TRY', '#E30A17', lambda g: (g['disc'](9, 8, 5, W), g['disc'](10, 8, 4, '#E30A17'), g['S'](16, 8, W)))


def f_zar(g):
    R = g['R']
    R(0, 0, 24, 8, '#E03C31'); R(0, 5, 24, 6, W); R(0, 6, 24, 4, '#007749'); g['tri'](11, '#FFB612'); g['tri'](9, BK)


add('ZAR', '#001489', f_zar)


def f_brl(g):
    for y in range(2, 14):
        h = int(math.floor(10 * (1 - abs(y + .5 - 8) / 6) + 0.5))
        if h > 0:
            g['R'](12 - h, y, 2 * h, 1, '#FEDF00')
    g['disc'](12, 8, 3, '#002776')


add('BRL', '#009C3B', f_brl)
add('MXN', W, lambda g: (g['V'](['#006847', W, '#CE1126']), g['R'](11, 6, 2, 4, '#8C5A2B'), g['R'](10, 9, 4, 1, '#3A7D44')))
add('SEK', '#006AA7', lambda g: (g['R'](7, 0, 3, 16, '#FECC02'), g['R'](0, 6, 24, 3, '#FECC02')))
add('NOK', '#BA0C2F', lambda g: (g['R'](6, 0, 4, 16, W), g['R'](0, 6, 24, 4, W), g['R'](7, 0, 2, 16, '#00205B'), g['R'](0, 7, 24, 2, '#00205B')))
add('DKK', '#C8102E', lambda g: (g['R'](7, 0, 2, 16, W), g['R'](0, 7, 24, 2, W)))
add('ISK', '#02529C', lambda g: (g['R'](6, 0, 4, 16, W), g['R'](0, 6, 24, 4, W), g['R'](7, 0, 2, 16, '#DC1E35'), g['R'](0, 7, 24, 2, '#DC1E35')))
add('PLN', W, lambda g: g['R'](0, 8, 24, 8, '#DC143C'))
add('CZK', W, lambda g: (g['R'](0, 8, 24, 8, '#D7141A'), g['tri'](12, '#11457E')))
add('HUF', W, lambda g: g['H'](['#CE2939', W, '#477050']))
add('RON', W, lambda g: g['V'](['#002B7F', '#FCD116', '#CE1126']))
add('BGN', W, lambda g: g['H']([W, '#00966E', '#D62612']))

px = []
for code, im in flags:
    for y in range(16):
        for x in range(24):
            r, g_, b = im.getpixel((x, y))
            px.append(((r >> 3) << 11) | ((g_ >> 2) << 5) | (b >> 3))
out.append(f"#define FLAG_COUNT {len(flags)}")
out.append("static const char FLAG_CODES[] = \"" + "".join(c for c, _ in flags) + "\";   // 3 letters each")
dump("flag_rgb", "uint16_t", px, 24)
print("\n".join(out))

if len(sys.argv) > 4:                 # also save the flags as a picture, to check them
    sheet = Image.new("RGB", (8 * 32, 4 * 24), (10, 10, 11))
    for i, (c, im) in enumerate(flags):
        sheet.paste(im, ((i % 8) * 32 + 4, (i // 8) * 24 + 4))
    sheet.save(sys.argv[4])
