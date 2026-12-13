# Make fonts.h for Weather, in one of three styles:
#
#   pixel   the pixel font in tools/pixel_font.py, one bit, whole-number scales
#   sans    Noto Sans Condensed Bold (SIL OFL 1.1), anti-aliased at its real size
#   design  Pixelify Sans + VT323 as in the design page (SIL OFL 1.1)
#
# Usage: python3 tools/make_fonts.py pixel > fonts.h      (from the sketch folder)
#
# Every style gives the same eight fonts; ui.cpp steps down FONT_MID -> FONT_MID2
# and FONT_SM16 -> 15 -> 14 -> 13 when a text is too wide for its place.
import math, os, sys
from fontTools.ttLib import TTFont
from PIL import Image, ImageDraw, ImageFont

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pixel_font

here = os.path.dirname(os.path.abspath(__file__))
style = sys.argv[1] if len(sys.argv) > 1 else "pixel"
ASCII = "".join(chr(c) for c in range(32, 127)) + "°"
NUM = " -0123456789°"
NAMES = ["FONT_BIG", "FONT_MID", "FONT_MID2", "FONT_HI", "FONT_SM16", "FONT_SM15", "FONT_SM14", "FONT_SM13"]
CHARS = [NUM, ASCII, ASCII, NUM, ASCII, ASCII, ASCII, ASCII]


def pixel_glyph(ch, scale, tall):
    """(w, h, x, y, adv, bytes) of one glyph of the pixel font."""
    r = pixel_font.rows(ch, tall) or pixel_font.rows("?", tall)
    w, h = len(r[0]), len(r)
    adv = (w + 1) * scale
    if ch == " ":
        return 0, 0, 0, 0, adv, b""
    bits = bytearray()
    for row in r:
        line = bytearray()
        for c in row:
            line += (b"\xff" if c == "#" else b"\x00") * scale
        bits += line * scale
    return w * scale, h * scale, 0, -h * scale, adv, bytes(bits)


def outline_glyphs(path, size, chars, axes=None, true_adv=False, hinted=False):
    """Drawn 4x larger and box-shrunk: no hinting, like a browser. hinted: drawn
    at its size, so every letter gets a whole-pixel width (even gaps when small)."""
    S = 1 if hinted else 4
    f = ImageFont.truetype(path, size * S)
    if axes:
        f.set_variation_by_axes(axes)
    tt = TTFont(path) if true_adv else None
    out = []
    for ch in chars:
        if tt:
            adv = tt["hmtx"][tt.getBestCmap()[ord(ch)]][0] * size / tt["head"].unitsPerEm
        else:
            adv = f.getlength(ch) / S
        x0, y0, x1, y1 = f.getbbox(ch, anchor="ls")
        X0, Y0 = math.floor(x0 / S) * S, math.floor(y0 / S) * S
        X1, Y1 = math.ceil(x1 / S) * S, math.ceil(y1 / S) * S
        w, h = max(0, (X1 - X0) // S), max(0, (Y1 - Y0) // S)
        data = b""
        if w and h:
            im = Image.new("L", (X1 - X0, Y1 - Y0), 0)
            ImageDraw.Draw(im).text((-X0, -Y0), ch, font=f, fill=255, anchor="ls")
            data = im.reduce(S).tobytes()
        out.append((w, h, X0 // S, Y0 // S, adv, data))
    return out


fonts = []
if style == "pixel":
    # scale, tall: temperature x5 (35 px), values x3 (21 px) or x2, 7-day highs x2,
    # small text the 5 x 9 version at x1
    spec = [(5, False), (3, False), (2, False), (2, False), (1, True), (1, True), (1, True), (1, True)]
    for (sc, tall), chars in zip(spec, CHARS):
        fonts.append([pixel_glyph(ch, sc, tall) for ch in chars])
    note = "the pixel font in tools/pixel_font.py, one bit, at whole-number scales"
elif style == "sans":
    noto = os.path.expanduser("~/Library/Fonts/NotoSans-VariableFont_wdth,wght.ttf")
    axes = [700, 75]                                   # Bold, Condensed
    sizes = [50, 25, 21, 17, 14, 13, 12, 11]
    for size, chars in zip(sizes, CHARS):
        fonts.append(outline_glyphs(noto, size, chars, axes, hinted=size <= 18))
    note = "Noto Sans Condensed Bold (SIL Open Font License 1.1), anti-aliased"
else:
    pix = os.path.join(here, "fonts", "PixelifySans.ttf")
    vt = os.path.join(here, "fonts", "VT323.ttf")
    spec = [(pix, 44), (pix, 24), (pix, 20), (pix, 16), (vt, 16), (vt, 15), (vt, 14), (vt, 13)]
    for (path, size), chars in zip(spec, CHARS):
        fonts.append(outline_glyphs(path, size, chars, true_adv=True))
    note = "Pixelify Sans and VT323 (SIL Open Font License 1.1), anti-aliased"

out = [f"// Made by tools/make_fonts.py {style}: {note}.",
       "// Each glyph is an 8-bit coverage map placed on the baseline.",
       "#pragma once", '#include "ui.h"', ""]
for name, chars, glyphs in zip(NAMES, CHARS, fonts):
    lo = name.lower()
    bits, table = bytearray(), []
    for ch, (w, h, x, y, adv, data) in zip(chars, glyphs):
        table.append((ord(ch), len(bits), w, h, x, y, round(adv * 16)))
        bits += data
    out.append(f"static const uint8_t {lo}_bits[] = {{")
    for i in range(0, len(bits), 32):
        out.append("  " + ",".join(str(b) for b in bits[i:i + 32]) + ",")
    if not bits:
        out.append("  0,")
    out.append("};")
    out.append(f"static const UiGlyph {lo}_glyphs[] = {{")
    for g in table:
        out.append("  {%d,%d,%d,%d,%d,%d,%d}," % g)
    out.append("};")
    out.append(f"static const UiFont {name} = {{ {len(chars)}, 0, {lo}_glyphs, {lo}_bits }};")
    out.append("")
print("\n".join(out))
