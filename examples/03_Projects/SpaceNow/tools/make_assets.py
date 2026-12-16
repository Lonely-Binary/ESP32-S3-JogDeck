# Make Assets.h for SpaceNow: the design's font and its small pictures.
#
#   JetBrains Mono (variable font, weight axis), SIL Open Font License 1.1,
#   from fonts.google.com (JetBrainsMono[wght].ttf)
#
# Usage (needs `pip install pillow`):
#   python3 make_assets.py JetBrainsMono[wght].ttf "<design>/Space Now assets" > ../Assets.h
#
# Each glyph is drawn 4 times, a quarter pixel apart, because the letters of a
# monospaced font at 12 px are 7.2 px apart: the drawing picks the copy nearest
# to where the letter really falls, as a browser does.
import os, sys
from PIL import Image, ImageDraw, ImageFont

font_path, art = sys.argv[1], sys.argv[2]
SS = 4                              # drawn 4x larger, then shrunk (smooth edges)
PHASES = 4
ASCII = [chr(c) for c in range(32, 127)]
EXTRA = ["·", "°", "→", "↑", "↓", "×"]   # middle dot, degree, arrows, times
CAPS = list(" -+.,:/%0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ") + ["°", "×", "·"]

# name, weight, pixel size, characters
fonts = [
    ("F12", 500, 12, ASCII + EXTRA),
    ("F12B", 700, 12, ASCII + EXTRA),
    ("F20", 800, 20, CAPS),
    ("F24", 800, 24, CAPS),
    ("F26", 800, 26, CAPS),
    ("F30", 800, 30, CAPS),
    ("F48", 800, 48, list("0123456789")),
]

out = []
out.append("// Made by tools/make_assets.py - do not edit by hand.")
out.append("// Font: JetBrains Mono (SIL Open Font License 1.1). Each glyph is an 8-bit")
out.append("// coverage map placed on its baseline, in 4 copies a quarter pixel apart.")
out.append("// Pictures: from the design (RGB565 + 8-bit alpha).")
out.append("#pragma once")
out.append("#include <stdint.h>")
out.append("")
out.append("struct LGlyph { uint32_t at; uint16_t code; uint8_t w, h; int8_t x, y; };")
out.append("struct LFont  { uint8_t count; const LGlyph *glyphs; const uint8_t *bits; uint8_t size; uint16_t adv16; };")
out.append("struct LImage { uint16_t w, h; const uint16_t *px; const uint8_t *alpha; };")
out.append("")


def dump(name, ctype, data, per=40):
    out.append(f"static const {ctype} {name}[] = {{")
    for i in range(0, len(data), per):
        out.append("  " + ",".join(str(b) for b in data[i:i + per]) + ",")
    out.append("};")


for name, weight, size, chars in fonts:
    f = ImageFont.truetype(font_path, size * SS)
    f.set_variation_by_axes([weight])
    adv = size * 0.6                                 # monospaced: every letter 600/1000 em
    glyphs, bits = [], []
    for ch in chars:
        for ph in range(PHASES):
            pad = 3 * SS
            W, H = int(size * 1.6) * SS + 2 * pad, int(size * 2.2) * SS
            im = Image.new("L", (W, H), 0)
            base = int(size * 1.4) * SS                # the baseline, in the big picture
            ImageDraw.Draw(im).text((pad + ph * SS // PHASES, base), ch, font=f, fill=255, anchor="ls")
            # shrink: each output pixel = the average of SS x SS
            small = im.resize((W // SS, H // SS), Image.BOX)
            bb = small.getbbox()
            if not bb:
                glyphs.append((len(bits), ord(ch), 0, 0, 0, 0))
                continue
            x0, y0, x1, y1 = bb
            px = small.crop(bb)
            data = list(px.getdata())
            glyphs.append((len(bits), ord(ch), x1 - x0, y1 - y0, x0 - pad // SS, y0 - base // SS))
            bits += data
    out.append(f"// {name}: JetBrains Mono {weight}, {size} px, {len(chars)} characters")
    dump(f"{name}_BITS", "uint8_t", bits, 60)
    out.append(f"static const LGlyph {name}_GLYPHS[] = {{")
    for g in glyphs:
        out.append("  {%d,%d,%d,%d,%d,%d}," % g)
    out.append("};")
    out.append(f"static const LFont {name} = {{{len(chars)}, {name}_GLYPHS, {name}_BITS, {size}, {round(adv * 16)}}};")
    out.append("")


def image(name, path, box=None, key=None):
    im = Image.open(path).convert("RGBA")
    if box:
        im = im.crop(box)
    px, al = [], []
    for r, g, b, a in im.getdata():
        if key and (r, g, b) == key:
            a = 0
        px.append(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3))
        al.append(a)
    dump(f"{name}_PX", "uint16_t", px, 24)
    dump(f"{name}_A", "uint8_t", al, 48)
    out.append(f"static const LImage {name} = {{{im.size[0]}, {im.size[1]}, {name}_PX, {name}_A}};")


def strip(name, path, fw, n):
    for i in range(n):
        image(f"{name}{i}", path, (i * fw, 0, i * fw + fw, Image.open(path).size[1]))
    out.append(f"static const LImage *const {name}[{n}] = {{" + ", ".join(f"&{name}{i}" for i in range(n)) + "};")


A = lambda f: os.path.join(art, f)
image("IMG_HOME", A("icon_home_5x5.png"))
image("IMG_TIANGONG", A("icon_tiangong_13x13.png"))
strip("IMG_ISS", A("strip_iss_marker_13x13x2.png"), 13, 2)
strip("IMG_SPIN", A("strip_spinner_12x12x8.png"), 12, 8)
strip("IMG_RING", A("strip_alert_ring_64x64x6.png"), 64, 6)
for p in ["mercury", "venus", "mars", "jupiter", "saturn"]:
    image("IMG_" + p.upper(), A(f"planet_{p}_11x10.png"))
# the crossed-out Wi-Fi sign, cut from the NO WI-FI screen (its background made clear)
screens = os.path.join(os.path.dirname(art.rstrip("/")), "Space Now screens")
image("IMG_NOWIFI", os.path.join(screens, "screen_09b_offline.png"), (234, 19, 268, 51), key=(5, 10, 7))

print("\n".join(out))
