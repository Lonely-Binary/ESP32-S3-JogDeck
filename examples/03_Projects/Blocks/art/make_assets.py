#!/usr/bin/env python3
"""Write ../assets.h for BLOCKS: the colour palette and the two text sizes.

    python3 make_assets.py /path/to/Jersey10-Regular.ttf   (or .woff2)

Colours follow the design's own maths (RGB565-exact, JavaScript rounding), so
every tile edge, highlight and halo is the same value the design page shows.

Text is Jersey 10 Regular (SIL Open Font License, Google Fonts), drawn 1-bit
(alpha >= 128) at the design's two sizes: 37.333 px (cap height 20) and 56 px
(cap height 30). Only the bitmaps go into the sketch, not the font file.
Needs Pillow.
"""
import math
import os
import sys

from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "assets.h")
CHARS = " !-.:0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ"
SIZES = [("SMALL", 37.333), ("BIG", 56.0)]


def jsround(x):
    return math.floor(x + 0.5)


def q(rgb):
    return tuple(jsround(jsround(v * 31 / 255) * 255 / 31) if i != 1 else
                 jsround(jsround(v * 63 / 255) * 255 / 63) for i, v in enumerate(rgb))


def hx(s):
    n = int(s.lstrip("#"), 16)
    return q((n >> 16 & 255, n >> 8 & 255, n & 255))


def shade(c, k):
    return q(tuple(max(0, min(255, jsround(v + (255 - v) * k if k > 0 else v * (1 + k)))) for v in c))


def mix(a, b, t):
    return q(tuple(jsround(a[i] * (1 - t) + b[i] * t) for i in range(3)))


def c565(c):
    return ((c[0] >> 3) << 11) | ((c[1] >> 2) << 5) | (c[2] >> 3)


def palette():
    C = {k: hx(v) for k, v in dict(bg="#08061A", scan="#0E0B26", well="#05040F", white="#FFFFFF",
                                   text="#F2F0FF", dim="#8C88B8", gold="#FFD03A", ghost="#6E6A9E",
                                   grey="#5A5870", cyan="#22E6FF", magenta="#FF2BD6").items()}
    C["seg"] = mix(C["bg"], C["cyan"], .18)
    C["nextb"] = mix(C["bg"], C["cyan"], .7)
    C["quadbg"] = mix(C["bg"], C["cyan"], .14)
    C["haloWhite"] = mix(C["bg"], C["white"], .35)
    pieces = [hx(v) for v in ["#FF4F8B", "#FFD03A", "#A55CFF", "#3AA8FF", "#A8F03A", "#2EE6D0", "#DDE6FF"]]
    pieces.append(C["grey"])  # index 7: game-over grey
    tubes = [hx(v) for v in ["#FF2BD6", "#22E6FF", "#FFD03A", "#A8F03A", "#A55CFF", "#FF6A3D"]]
    gems = [[shade(p, -.35), p, shade(p, .7), shade(p, .35), shade(p, -.2)] for p in pieces]
    halos = [mix(C["bg"], t, .35) for t in tubes]
    return C, gems, tubes, halos


def glyphs(font_path, size):
    f = ImageFont.truetype(font_path, size)
    out = []
    for ch in CHARS:
        im = Image.new("L", (140, 110), 0)
        ImageDraw.Draw(im).text((20, 80), ch, font=f, fill=255, anchor="ls")
        px = im.load()
        pts = [(x - 20, y - 80) for y in range(110) for x in range(140) if px[x, y] >= 128]
        adv = f.getlength(ch)
        assert adv == int(adv), (ch, adv)
        if pts:
            x0 = min(p[0] for p in pts); x1 = max(p[0] for p in pts)
            y0 = min(p[1] for p in pts); y1 = max(p[1] for p in pts)
        else:
            x0 = y0 = 0; x1 = y1 = -1
        rows = []
        for y in range(y0, y1 + 1):
            m = 0
            for (x, yy) in pts:
                if yy == y:
                    m |= 1 << (x - x0)
            rows.append(m)
        assert x1 - x0 < 32
        out.append((ch, int(adv), x0, y0, x1 - x0 + 1, y1 - y0 + 1, rows))
    return out


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    font = sys.argv[1]
    C, gems, tubes, halos = palette()
    L = ["// assets.h - made by art/make_assets.py, do not edit by hand.",
         "// Colours: the BLOCKS design palette, RGB565. Text: Jersey 10 (SIL OFL), 1-bit.",
         "#pragma once", "#include <stdint.h>", ""]
    for k, v in C.items():
        L.append(f"#define COL_{k.upper():10s} 0x{c565(v):04X}  // #{v[0]:02X}{v[1]:02X}{v[2]:02X}")
    L.append("")
    L.append("// Gem colours per piece I O T S Z J L, grey: edge, base, highlight, mid, low")
    L.append("static const uint16_t GEM[8][5] = {")
    for g in gems:
        L.append("  {" + ", ".join(f"0x{c565(c):04X}" for c in g) + "},")
    L.append("};")
    L.append("static const uint16_t TUBE[6] = {" + ", ".join(f"0x{c565(c):04X}" for c in tubes) + "};")
    L.append("static const uint16_t HALO[6] = {" + ", ".join(f"0x{c565(c):04X}" for c in halos) + "};")
    L.append("")
    L.append("struct Glyph { int8_t adv, x, y; uint8_t w, h; uint16_t row; };  // y: top, from the baseline")
    L.append(f'static const char FONT_CHARS[] = "{CHARS}";')
    for name, size in SIZES:
        gl = glyphs(font, size)
        rows = []
        L.append(f"static const Glyph FONT_{name}[{len(gl)}] = {{")
        for ch, adv, x0, y0, w, h, rr in gl:
            L.append(f"  {{{adv}, {x0}, {y0}, {w}, {h}, {len(rows)}}},  // '{ch}'")
            rows += rr
        L.append("};")
        L.append(f"static const uint32_t FONT_{name}_ROWS[{len(rows)}] = {{")
        for i in range(0, len(rows), 8):
            L.append("  " + ", ".join(f"0x{r:X}" for r in rows[i:i + 8]) + ",")
        L.append("};")
    open(OUT, "w").write("\n".join(L) + "\n")
    print("wrote", os.path.normpath(OUT))


if __name__ == "__main__":
    main()
