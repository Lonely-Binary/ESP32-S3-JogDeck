# Make Assets.h for Cosmos: the design's font and its pictures.
#
#   Space Grotesk (variable font, weight axis), SIL Open Font License 1.1,
#   from fonts.google.com (SpaceGrotesk[wght].ttf)
#   Pictures: the design's 1x PNGs (direction B "Planetarium"), all original art.
#
# Usage (needs `pip install pillow`):
#   python3 make_assets.py SpaceGrotesk[wght].ttf "<design>/JogDeck-Cosmos-assets" > ../Assets.h
import os, sys
from PIL import Image, ImageDraw, ImageFont

font_path, art = sys.argv[1], sys.argv[2]
ASCII = [chr(c) for c in range(32, 127)]
EXTRA = ["·", "×", "°", "–", "’"]   # middle dot, times, degree, en dash, apostrophe
GAMMA = float(os.environ.get("GAMMA", "0.55"))               # the browser draws text a little bolder

# name, weight, pixel size, characters
fonts = [
    ("F12", 500, 12, ASCII + EXTRA),
    ("F12B", 700, 12, ASCII + EXTRA),
    ("F24B", 700, 24, ASCII + EXTRA),
    ("F36B", 700, 36, list("0123456789:.")),        # the clock
]

out = []
out.append("// Made by tools/make_assets.py - do not edit by hand.")
out.append("// Font: Space Grotesk (SIL Open Font License 1.1). Each glyph is an 8-bit")
out.append("// coverage map placed on its baseline. Pictures: the design's own art,")
out.append("// RGB565 + 8-bit alpha (opaque pictures: RGB565 only).")
out.append("#pragma once")
out.append("#include <stdint.h>")
out.append("")
out.append("struct LGlyph { uint32_t at; uint16_t code; uint8_t w, h; int8_t x, y; uint16_t adv16; };")
out.append("struct LFont  { uint8_t count; const LGlyph *glyphs; const uint8_t *bits; uint8_t size; };")
out.append("struct LImage { uint16_t w, h; const uint16_t *px; const uint8_t *alpha; };")
out.append("")


def dump(name, ctype, data, per=40):
    out.append(f"static const {ctype} {name}[] = {{")
    for i in range(0, len(data), per):
        out.append(",".join(str(b) for b in data[i:i + per]) + ",")
    out.append("};")


for name, weight, size, chars in fonts:
    big = ImageFont.truetype(font_path, size * 16)           # unhinted advances, in 1/16 px
    big.set_variation_by_axes([weight])
    f4 = ImageFont.truetype(font_path, size * 4)
    f4.set_variation_by_axes([weight])
    glyphs, bits = [], []
    for ch in chars:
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
    out.append(f"// {name}: Space Grotesk {weight}, {size} px")
    dump(lo + "_bits", "uint8_t", bits)
    out.append(f"static const LGlyph {lo}_glyphs[] = {{")
    for g in glyphs:
        out.append("  {%d,%d,%d,%d,%d,%d,%d}," % g)
    out.append("};")
    out.append(f"static const LFont {name} = {{ {len(chars)}, {lo}_glyphs, {lo}_bits, {size} }};")
    out.append("")


def rgb565(r, g, b):
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)


def image(name, im, opaque=False):
    im = im.convert("RGBA")
    px, al = [], []
    for r, g, b, a in im.getdata():
        px.append(rgb565(r, g, b) if a else 0)
        al.append(a)
    dump(f"{name}_PX", "uint16_t", px, 24)
    if opaque:
        out.append(f"static const LImage {name} = {{{im.size[0]}, {im.size[1]}, {name}_PX, nullptr}};")
    else:
        dump(f"{name}_A", "uint8_t", al, 48)
        out.append(f"static const LImage {name} = {{{im.size[0]}, {im.size[1]}, {name}_PX, {name}_A}};")


def strip(name, path, fw, n):
    s = Image.open(path)
    for i in range(n):
        image(f"{name}{i}", s.crop((i * fw, 0, i * fw + fw, s.size[1])))
    out.append(f"static const LImage *const {name}[{n}] = {{" + ", ".join(f"&{name}{i}" for i in range(n)) + "};")


A = lambda *p: os.path.join(art, *p)
T = lambda f: Image.open(A("transparent", f))
image("IMG_BG_ORRERY", Image.open(A("opaque", "bg_orrery_284x76.png")), True)
image("IMG_BG_SPACE", Image.open(A("opaque", "bg_space_284x76.png")), True)
BODIES = ["sun", "mercury", "venus", "earth", "mars", "jupiter", "saturn", "uranus", "neptune", "pluto", "moon"]
for b in BODIES:
    image(f"IMG_{b.upper()}_L", T(f"body_{b}_L.png"))
    image(f"IMG_{b.upper()}_S", T(f"body_{b}_S.png"))
out.append("static const LImage *const BODY_L[11] = {" + ", ".join(f"&IMG_{b.upper()}_L" for b in BODIES) + "};")
out.append("static const LImage *const BODY_S[11] = {" + ", ".join(f"&IMG_{b.upper()}_S" for b in BODIES) + "};")
for e in ["annular", "full", "meteor", "new", "opposition_jupiter", "total"]:
    image(f"IMG_EV_{e.split('_')[0].upper()}", T(f"event_{e}.png"))
MENU = ["orrery", "sky", "planets", "events", "birthday", "phone", "sound", "apps"]
for m in MENU:
    image(f"IMG_MENU_{m.upper()}", T(f"menu_{m}.png"))
out.append("static const LImage *const MENU_ICON[8] = {" + ", ".join(f"&IMG_MENU_{m.upper()}" for m in MENU) + "};")
for i in range(8):
    image(f"IMG_PHASE{i}", T(f"moon_phase_{i}.png"))
out.append("static const LImage *const PHASE[8] = {" + ", ".join(f"&IMG_PHASE{i}" for i in range(8)) + "};")
for i, m in enumerate(["neg1", "0", "1", "2", "3"]):
    image(f"IMG_STAR{i}", T(f"star_mag_{m}.png"))
out.append("static const LImage *const STAR_IMG[5] = {" + ", ".join(f"&IMG_STAR{i}" for i in range(5)) + "};")
strip("IMG_JUPITER_SPIN", A("strips", "strip_jupiter_spin_64x64x12.png"), 64, 12)
strip("IMG_EARTH_SPIN", A("strips", "strip_earth_spin_64x64x12.png"), 64, 12)
strip("IMG_CONFETTI", A("strips", "strip_quiz_confetti_64x64x10.png"), 64, 10)
strip("IMG_PULSE", A("strips", "strip_reminder_pulse_76x76x8.png"), 76, 8)

print("\n".join(out))
