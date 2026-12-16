# Make Assets.h for SkySpotter: the design's font and the aircraft shapes.
#
#   Rajdhani Medium (500) and Bold (700), SIL Open Font License 1.1, from
#   fonts.google.com (the design ships them as rajdhani-latin-500/700-normal.woff2)
#
# Usage (needs `pip install pillow`):
#   python3 make_assets.py <folder with the two Rajdhani fonts> > ../Assets.h
#
# The aircraft are the design's own 24 x 24 shapes (direction C, "Glass
# cockpit"), kept as polygons so the program can turn them to any heading and
# draw them at any size.
import math, os, re, sys
from PIL import Image, ImageDraw, ImageFont

folder = sys.argv[1]


def font_file(weight):
    for name in (f"rajdhani-latin-{weight}-normal.woff2", "Rajdhani-Medium.ttf" if weight == 500 else "Rajdhani-Bold.ttf"):
        p = os.path.join(folder, name)
        if os.path.exists(p):
            return p
    sys.exit(f"Rajdhani {weight} not found in {folder}")


CHARS = [chr(c) for c in range(32, 127)] + ["·", "—", "°", "›"]
GAMMA = float(os.environ.get("GAMMA", "0.75"))   # the browser draws text a little bolder

# name, weight, pixel size
fonts = [("B32", 700, 32), ("B30", 700, 30), ("B28", 700, 28), ("B26", 700, 26), ("B24", 700, 24),
         ("B22", 700, 22), ("B21", 700, 21), ("B18", 700, 18), ("B16", 700, 16), ("B14", 700, 14),
         ("B13", 700, 13), ("B12", 700, 12), ("M14", 500, 14), ("M13", 500, 13), ("M12", 500, 12)]

out = []
out.append("// Made by tools/make_assets.py - do not edit by hand.")
out.append("// Font: Rajdhani Medium and Bold (SIL Open Font License 1.1). Each glyph is an")
out.append("// 8-bit coverage map placed on its baseline. Aircraft: the design's 24 x 24 shapes as polygons.")
out.append("#pragma once")
out.append("#include <stdint.h>")
out.append("")
out.append("struct SGlyph { uint32_t at; uint16_t code; uint8_t w, h; int8_t x, y; uint16_t adv16; };")
out.append("// asc16 / desc16: the font's ascent and descent in 1/16 px (for CSS-like line boxes)")
out.append("struct SFont  { uint8_t count; const SGlyph *glyphs; const uint8_t *bits; uint16_t asc16, desc16; uint8_t size; };")
out.append("// One filled polygon of an aircraft: n points (x, y in 1/16 of the 24-unit box); bg = painted in")
out.append("// the background colour (the cargo mark's inside)")
out.append("struct SPoly  { uint8_t n, bg; const int16_t *pt; };")
out.append("struct SShape { uint8_t count; const SPoly *polys; };")
out.append("")


def dump(name, ctype, data, per=40):
    out.append(f"static const {ctype} {name}[] = {{")
    for i in range(0, len(data), per):
        out.append("  " + ",".join(str(b) for b in data[i:i + per]) + ",")
    out.append("};")


for name, weight, size in fonts:
    path = font_file(weight)
    f4 = ImageFont.truetype(path, size * 4)
    big = ImageFont.truetype(path, size * 16)          # unhinted advances, in 1/16 px
    asc16, desc16 = big.getmetrics()
    glyphs, bits = [], []
    for ch in CHARS:
        at = len(bits)
        adv16 = round(big.getlength(ch))
        X0, Y0, X1, Y1 = f4.getbbox(ch, anchor="ls")
        if X1 > X0 and Y1 > Y0:
            x0, y0 = X0 // 4 - 1, Y0 // 4 - 1
            x1, y1 = -(-X1 // 4) + 1, -(-Y1 // 4) + 1
            im = Image.new("L", ((x1 - x0) * 4, (y1 - y0) * 4), 0)
            ImageDraw.Draw(im).text((-x0 * 4, -y0 * 4), ch, font=f4, fill=255, anchor="ls")
            im = im.resize((x1 - x0, y1 - y0), Image.BOX)
            im = im.point(lambda a: round(255 * (a / 255) ** GAMMA))
            bb = im.getbbox()
            if bb:
                im = im.crop(bb)
                x0, y0 = x0 + bb[0], y0 + bb[1]
                bits.extend(im.tobytes())
                glyphs.append((at, ord(ch), im.width, im.height, x0, y0, adv16))
                continue
        glyphs.append((at, ord(ch), 0, 0, 0, 0, adv16))
    lo = name.lower()
    dump(lo + "_bits", "uint8_t", bits)
    out.append(f"static const SGlyph {lo}_glyphs[] = {{")
    for g in glyphs:
        out.append("  {%d,%d,%d,%d,%d,%d,%d}," % g)
    out.append("};")
    out.append(f"static const SFont {name} = {{ {len(CHARS)}, {lo}_glyphs, {lo}_bits, {asc16}, {desc16}, {size} }};")
    out.append("")


# ── Aircraft (the design's C5 "Silhouettes", 24 x 24 viewBox) ───────────────
def path_points(d):
    """M/L/V/H/Z paths only (all the design's aircraft are drawn this way)"""
    pts, x, y = [], 0.0, 0.0
    for cmd, args in re.findall(r"([MLVHZ])([^MLVHZ]*)", d):
        nums = [float(v) for v in re.findall(r"-?\d*\.?\d+", args)]
        if cmd in "ML":
            for i in range(0, len(nums), 2):
                x, y = nums[i], nums[i + 1]
                pts.append((x, y))
        elif cmd == "V":
            for v in nums:
                y = v
                pts.append((x, y))
        elif cmd == "H":
            for v in nums:
                x = v
                pts.append((x, y))
    return pts


def rect(x, y, w, h, rot=0, cx=12, cy=10):
    p = [(x, y), (x + w, y), (x + w, y + h), (x, y + h)]
    if rot:
        a = math.radians(rot)
        p = [(cx + (px - cx) * math.cos(a) - (py - cy) * math.sin(a), cy + (px - cx) * math.sin(a) + (py - cy) * math.cos(a)) for px, py in p]
    return p


def ellipse(cx, cy, rx, ry, n=24):
    return [(cx + rx * math.cos(2 * math.pi * i / n), cy + ry * math.sin(2 * math.pi * i / n)) for i in range(n)]


NARROW = "M12 2L13 4V9.5L20 13.5V15L13 13L12.8 18.5L15 20.2V21.4L12 20.6L9 21.4V20.2L11.2 18.5L11 13L4 15V13.5L11 9.5V4Z"
WIDE = "M12 1L13.2 3V9L22 14V15.6L13.2 13L13 19L15.6 21V22.2L12 21.3L8.4 22.2V21L11 19L10.8 13L2 15.6V14L10.8 9V3Z"
SUPER = "M12 0.5L14 3V8.5L23 14V16L14 13.5L13.8 19L17 21.2V22.6L12 21.6L7 22.6V21.2L10.2 19L10 13.5L1 16V14L10 8.5V3Z"
PROP = "M12 2L13 4V9H22V11.5H13L12.8 18L16 19.5V21H8V19.5L11.2 18L11 11.5H2V9H11V4Z"
BIZ = "M12 2L12.9 4V11L19 15V16.2L12.9 14.5L12.8 18L15.5 20V21.2H8.5V20L11.2 18L11.1 14.5L5 16.2V15L11.1 11V4Z"
LIGHT = "M12 4L13 5.5V8H22V10.5H13L12.6 17H15V19H9V17H11.4L11 10.5H2V8H11V5.5Z"

shapes = [
    ("SH_NARROW", [(path_points(NARROW), 0)]),
    ("SH_WIDE", [(path_points(WIDE), 0)]),
    ("SH_SUPER", [(path_points(SUPER), 0), (rect(5, 11.6, 1.6, 2.6), 0), (rect(17.4, 11.6, 1.6, 2.6), 0)]),
    ("SH_PROP", [(path_points(PROP), 0), (rect(5, 7, 4, 1.2), 0), (rect(15, 7, 4, 1.2), 0)]),
    ("SH_BIZ", [(path_points(BIZ), 0)]),
    ("SH_LIGHT", [(path_points(LIGHT), 0), (rect(10, 3, 4, 1), 0)]),
    ("SH_HELI", [(ellipse(12, 10, 3, 4.5), 0), (rect(11.3, 13, 1.4, 9), 0), (rect(9, 20.5, 6, 1.4), 0),
                 (rect(2, 9.2, 20, 1.6, 30), 0), (rect(2, 9.2, 20, 1.6, -30), 0)]),
    # the cargo mark: a box with a 1.4 outline over the right wing
    ("SH_CARGO", [(path_points(WIDE), 0), (rect(14.3, 1.3, 8.4, 7.4), 0), (rect(15.7, 2.7, 5.6, 4.6), 1),
                  (rect(17.6, 2, 1.8, 6), 0)]),
]
for name, polys in shapes:
    lo = name.lower()
    for i, (pts, bg) in enumerate(polys):
        dump(f"{lo}_{i}", "int16_t", [v for p in pts for v in (round(p[0] * 16), round(p[1] * 16))], 24)
    out.append(f"static const SPoly {lo}_polys[] = {{")
    for i, (pts, bg) in enumerate(polys):
        out.append(f"  {{{len(pts)}, {bg}, {lo}_{i}}},")
    out.append("};")
    out.append(f"static const SShape {name} = {{ {len(polys)}, {lo}_polys }};")
    out.append("")

print("\n".join(out))
