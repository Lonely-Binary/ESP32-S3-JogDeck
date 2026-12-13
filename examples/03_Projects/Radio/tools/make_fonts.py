# Turn the design's two fonts into anti-aliased bitmap fonts for Radio.
#
#   VT323      (SIL OFL 1.1, Peter Hull)            32 px, 56 px, 72 px
#   Silkscreen (SIL OFL 1.1, Jason Kottke)          12 px
#
# Usage: python3 make_fonts.py VT323.ttf Silkscreen.ttf > Fonts.h
import sys
from PIL import Image, ImageDraw, ImageFont

vt, silk = sys.argv[1], sys.argv[2]
ASCII = "".join(chr(c) for c in range(32, 127))
DIGITS = "0123456789:%"

fonts = [
    ("FONT_BIG",   vt,   32, ASCII),    # station names
    ("FONT_HUGE",  vt,   56, DIGITS),   # volume, countdown
    ("FONT_CLOCK", vt,   72, DIGITS),   # night clock
    ("FONT_SMALL", silk, 12, ASCII),    # everything else
]

out = []
out.append("// Made by tools/make_fonts.py from VT323 and Silkscreen (both SIL Open Font")
out.append("// License 1.1). Each glyph is an 8-bit coverage map, drawn on its baseline.")
out.append("#pragma once")
out.append("#include <stdint.h>")
out.append("")
out.append("struct RGlyph { uint32_t at; uint8_t w, h; int8_t x, y; uint16_t adv16; };")
out.append("struct RFont  { const char *chars; uint8_t count; const RGlyph *glyphs; const uint8_t *bits; uint8_t ascent; };")
out.append("")

for name, path, size, chars in fonts:
    f = ImageFont.truetype(path, size)
    asc, desc = f.getmetrics()
    glyphs, bits = [], []
    for ch in chars:
        adv = f.getlength(ch)
        box = f.getbbox(ch, anchor="ls")
        x0, y0, x1, y1 = box
        w, h = max(0, x1 - x0), max(0, y1 - y0)
        at = len(bits)
        if w and h:
            im = Image.new("L", (w, h), 0)
            ImageDraw.Draw(im).text((-x0, -y0), ch, font=f, fill=255, anchor="ls")
            bits.extend(im.tobytes())
        glyphs.append((at, w, h, x0, y0, round(adv * 16)))
    lo = name.lower()
    out.append(f"static const uint8_t {lo}_bits[] = {{")
    for i in range(0, len(bits), 24):
        out.append("  " + ",".join(str(b) for b in bits[i:i + 24]) + ",")
    out.append("};")
    out.append(f"static const RGlyph {lo}_glyphs[] = {{")
    for g in glyphs:
        out.append("  {%d,%d,%d,%d,%d,%d}," % g)
    out.append("};")
    esc = chars.replace("\\", "\\\\").replace('"', '\\"')
    out.append(f'static const RFont {name} = {{ "{esc}", {len(chars)}, {lo}_glyphs, {lo}_bits, {asc} }};')
    out.append("")
print("\n".join(out))
