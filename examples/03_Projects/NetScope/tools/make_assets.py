# Make Assets.h for NetScope: the design's font and icons.
#
#   JetBrains Mono Medium (500) and ExtraBold (800), SIL Open Font License 1.1,
#   from fonts.google.com or github.com/JetBrains/JetBrainsMono
#   The icons: the design's 28 px line icons and 10 px Bluetooth type glyphs
#   (direction B, "SONAR"), as transparent PNGs.
#
# Usage (needs `pip install pillow`):
#   python3 make_assets.py <folder with JetBrainsMono-Medium.ttf and -ExtraBold.ttf> <icons folder> > ../Assets.h
#
# <icons folder> holds 28px/*.png and 10px_ble_types/*.png. Each glyph and icon
# is kept as an 8-bit coverage map and tinted when it is drawn.
import os, sys
from PIL import Image, ImageDraw, ImageFont

fonts_dir, icons_dir = sys.argv[1], sys.argv[2]
FILES = {500: "JetBrainsMono-Medium.ttf", 800: "JetBrainsMono-ExtraBold.ttf"}
CHARS = [chr(c) for c in range(32, 127)] + ["·", "…", "→", "—", "°"]
GAMMA = float(os.environ.get("GAMMA", "0.55"))   # the browser draws text a little bolder

# name, weight, pixel size (every size the design uses)
fonts = [("M12", 500, 12), ("M13", 500, 13), ("B12", 800, 12), ("B13", 800, 13), ("B14", 800, 14),
         ("B24", 800, 24), ("B26", 800, 26), ("B32", 800, 32), ("B34", 800, 34), ("B40", 800, 40)]

ICONS28 = ["wifiscan", "channels", "hunt", "whoson", "newdev", "health", "outage", "ports", "ble", "tracker",
           "findit", "guest", "wifioff", "phone", "sound", "apps", "check", "shield", "tag"]
ICONS10 = ["head", "watch", "phone", "tag", "beacon", "unknown"]

out = []
out.append("// Made by tools/make_assets.py - do not edit by hand.")
out.append("// Font: JetBrains Mono Medium and ExtraBold (SIL Open Font License 1.1). Each glyph is an")
out.append("// 8-bit coverage map placed on its baseline. Icons: the design's line icons, 8-bit coverage.")
out.append("#pragma once")
out.append("#include <stdint.h>")
out.append("")
out.append("struct NGlyph { uint32_t at; uint16_t code; uint8_t w, h; int8_t x, y; };")
out.append("// adv16: the advance of every glyph (a monospaced font) in 1/16 px; cap: the height of a capital")
out.append("struct NFont  { uint8_t count; const NGlyph *glyphs; const uint8_t *bits; uint16_t adv16; uint8_t cap, size; };")
out.append("struct NIcon  { uint8_t w, h; const uint8_t *bits; };")
out.append("")


def dump(name, ctype, data, per=40):
    out.append(f"static const {ctype} {name}[] = {{")
    for i in range(0, len(data), per):
        out.append("  " + ",".join(str(b) for b in data[i:i + per]) + ",")
    out.append("};")


for name, weight, size in fonts:
    path = os.path.join(fonts_dir, FILES[weight])
    f4 = ImageFont.truetype(path, size * 4)
    big = ImageFont.truetype(path, size * 16)
    adv16 = round(big.getlength("0"))
    cap = round(size * 0.73)                       # the design places text by the top of its capitals
    glyphs, bits = [], []
    for ch in CHARS:
        at = len(bits)
        X0, Y0, X1, Y1 = f4.getbbox(ch, anchor="ls")
        if X1 > X0 and Y1 > Y0:
            x0, y0 = X0 // 4 - 1, Y0 // 4 - 1
            x1, y1 = -(-X1 // 4) + 1, -(-Y1 // 4) + 1
            im = Image.new("L", ((x1 - x0) * 4, (y1 - y0) * 4), 0)
            d = ImageDraw.Draw(im)
            if ch == "→":                          # not in JetBrains Mono: a thin arrow like the browser's fallback
                a = adv16 / 4                      # one advance, in 4x pixels
                y = -x0 * 0 - y0 * 4 - size * 4 * 0.20
                ox, lw = -x0 * 4, max(4, round(size * 0.30))
                d.line([(ox + a * 0.18, y), (ox + a * 0.80, y)], fill=255, width=lw)
                d.line([(ox + a * 0.58, y - a * 0.22), (ox + a * 0.82, y), (ox + a * 0.58, y + a * 0.22)], fill=255, width=lw)
            else:
                d.text((-x0 * 4, -y0 * 4), ch, font=f4, fill=255, anchor="ls")
            im = im.resize((x1 - x0, y1 - y0), Image.BOX)
            im = im.point(lambda a: round(255 * (a / 255) ** GAMMA))
            bb = im.getbbox()
            if bb:
                im = im.crop(bb)
                x0, y0 = x0 + bb[0], y0 + bb[1]
                bits.extend(im.tobytes())
                glyphs.append((at, ord(ch), im.width, im.height, x0, y0))
                continue
        glyphs.append((at, ord(ch), 0, 0, 0, 0))
    lo = name.lower()
    dump(lo + "_bits", "uint8_t", bits)
    out.append(f"static const NGlyph {lo}_glyphs[] = {{")
    for g in glyphs:
        out.append("  {%d,%d,%d,%d,%d,%d}," % g)
    out.append("};")
    out.append(f"static const NFont {name} = {{ {len(CHARS)}, {lo}_glyphs, {lo}_bits, {adv16}, {cap}, {size} }};")
    out.append("")


def icon(path, cname):
    im = Image.open(path).convert("RGBA")
    a = im.getchannel("A")
    dump(cname + "_bits", "uint8_t", list(a.tobytes()), 28)
    out.append(f"static const NIcon A_{cname.upper()} = {{ {im.width}, {im.height}, {cname}_bits }};")


for n in ICONS28:
    icon(os.path.join(icons_dir, "28px", n + ".png"), "ic_" + n)
for n in ICONS10:
    icon(os.path.join(icons_dir, "10px_ble_types", n + ".png"), "bt_" + n)
out.append("")
print("\n".join(out))
