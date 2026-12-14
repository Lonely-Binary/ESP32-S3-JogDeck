# Make Assets.h for Ticker: JetBrains Mono bitmap fonts and the design's icons.
#
#   JetBrains Mono (SIL Open Font License 1.1, JetBrains), the variable font
#   with a weight axis, from fonts.google.com/specimen/JetBrains+Mono
#
# Usage: python3 make_assets.py JetBrainsMono-VariableFont_wght.ttf > ../Assets.h
# Icons are read from art/ next to this script (exported from the design).
import os, sys
from PIL import Image, ImageDraw, ImageFont

here = os.path.dirname(os.path.abspath(__file__))
font_path = sys.argv[1]
ASCII = "".join(chr(c) for c in range(32, 127))
PRICE = " 0123456789.,-+%KMBe?"

# name, weight, pixel size, line height, characters
fonts = [
    ("FONT_12",  800, 12, 12, ASCII),   # codes, percentages, labels
    ("FONT_12R", 500, 12, 12, ASCII),   # change amount, high / low, help lines
    ("FONT_24",  800, 24, 26, ASCII),   # titles: SET UP WI-FI, STALE
    ("FONT_26",  800, 26, 28, PRICE),   # prices in the ticker
    ("FONT_28",  800, 28, 32, PRICE),   # the price in the detail view
    ("FONT_54",  800, 54, 58, PRICE),   # one price filling the screen
]

out = []
out.append("// Made by tools/make_assets.py - do not edit by hand.")
out.append("// Fonts: JetBrains Mono (SIL Open Font License 1.1). Each glyph is an 8-bit")
out.append("// coverage map placed on its baseline. Icons: RGB565 + 8-bit alpha.")
out.append("#pragma once")
out.append("#include <stdint.h>")
out.append("")
out.append("struct TGlyph { uint32_t at; uint8_t w, h; int8_t x, y; uint16_t adv16; };")
out.append("struct TFont  { const char *chars; uint8_t count; const TGlyph *glyphs; const uint8_t *bits; uint8_t base; uint8_t line; };")
out.append("struct TIcon  { uint8_t w, h, frames; const uint16_t *rgb; const uint8_t *alpha; };")
out.append("")

def dump(name, ctype, data, per=24):
    out.append(f"static const {ctype} {name}[] = {{")
    for i in range(0, len(data), per):
        out.append("  " + ",".join(str(b) for b in data[i:i + per]) + ",")
    out.append("};")

for name, weight, size, line, chars in fonts:
    f = ImageFont.truetype(font_path, size)
    f.set_variation_by_axes([weight])
    asc, desc = f.getmetrics()
    # baseline inside a CSS line box of height `line` (half-leading on both sides)
    base = round((line - (asc + desc)) / 2 + asc)
    glyphs, bits = [], []
    for ch in chars:
        adv = f.getlength(ch)
        x0, y0, x1, y1 = f.getbbox(ch, anchor="ls")
        w, h = max(0, x1 - x0), max(0, y1 - y0)
        at = len(bits)
        if w and h:
            im = Image.new("L", (w, h), 0)
            ImageDraw.Draw(im).text((-x0, -y0), ch, font=f, fill=255, anchor="ls")
            bits.extend(im.tobytes())
        glyphs.append((at, w, h, x0, y0, round(adv * 16)))
    lo = name.lower()
    dump(lo + "_bits", "uint8_t", bits)
    out.append(f"static const TGlyph {lo}_glyphs[] = {{")
    for g in glyphs:
        out.append("  {%d,%d,%d,%d,%d,%d}," % g)
    out.append("};")
    esc = chars.replace("\\", "\\\\").replace('"', '\\"')
    out.append(f'static const TFont {name} = {{ "{esc}", {len(chars)}, {lo}_glyphs, {lo}_bits, {base}, {line} }};')
    out.append("")

icons = [
    ("ICON_WIFI", "wifi_12x10.png", 1),
    ("ICON_WIFI_OFF", "wifi_off_12x10.png", 1),
    ("ICON_BATTERY", "battery_strip_14x8_x4.png", 4),
    ("ICON_SPINNER", "spinner_strip_12x12_x4.png", 4),
    ("ICON_ARROW_UP", "arrow_up_8x6.png", 1),
    ("ICON_ARROW_DOWN", "arrow_down_8x6.png", 1),
]
for name, file, frames in icons:
    im = Image.open(os.path.join(here, "art", file)).convert("RGBA")
    w, h = im.size
    rgb, alpha = [], []
    for y in range(h):
        for x in range(w):
            r, g, b, a = im.getpixel((x, y))
            rgb.append(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3))
            alpha.append(a)
    lo = name.lower()
    dump(lo + "_rgb", "uint16_t", rgb, 16)
    dump(lo + "_alpha", "uint8_t", alpha)
    out.append(f"static const TIcon {name} = {{ {w // frames}, {h}, {frames}, {lo}_rgb, {lo}_alpha }};")
    out.append("")

print("\n".join(out))
