# Make Assets.h (the design's fonts) and Companion.h (the computer-side
# script, which the board hands out at http://<board>:8080/agentlight.py).
#
#   Oswald (variable, weight axis) and JetBrains Mono (variable), both SIL
#   Open Font License 1.1, from fonts.google.com
#
# Usage (needs `pip install pillow fonttools`), from the AgentLight folder:
#   python3 tools/make_assets.py "Oswald[wght].ttf" "JetBrainsMono[wght].ttf"
#
# Run it again after changing tools/agentlight.py, so the board serves the new one.
import io, os, sys
from PIL import Image, ImageDraw, ImageFont
from fontTools.ttLib import TTFont
from fontTools.varLib.instancer import instantiateVariableFont

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
osw_path, jb_path = sys.argv[1:3]

ASCII = [chr(c) for c in range(32, 127)]
EXTRA = ["…", "·"]

# name, file, weight, pixel size, characters, what for
FONTS = [
    ("F_O34B", osw_path, 700, 34, ASCII, "NEEDS YOU, DONE, ERROR, the clock"),
    ("F_O32B", osw_path, 700, 32, list(" NEEDSYOU"), "NEEDS YOU next to the approve hints (version 2)"),
    ("F_O24B", osw_path, 700, 24, ASCII, "THINKING, EDIT, OFFLINE, menu item"),
    ("F_O24S", osw_path, 600, 24, list(" 0123456789:-h"), "the time a turn has taken"),
    ("F_O14B", osw_path, 700, 14, ASCII, "ALLOW / DENY (version 2)"),
    ("F_O14S", osw_path, 600, 14, ASCII, "menu values"),
    ("F_O12B", osw_path, 700, 12, ASCII, "list states"),
    ("F_O12S", osw_path, 600, 12, ASCII + EXTRA, "small labels"),
    ("F_J12", jb_path, 500, 12, ASCII + EXTRA, "commands, files, projects"),
    ("F_J14", jb_path, 500, 14, ASCII + EXTRA, "the file or command being worked on"),
]

out = []
out.append("// Made by tools/make_assets.py - do not edit by hand.")
out.append("// Fonts: Oswald and JetBrains Mono (SIL Open Font License 1.1).")
out.append("// Each glyph is an 8-bit coverage map placed on its baseline; advances in 1/16 px.")
out.append("#pragma once")
out.append("#include <stdint.h>")
out.append("")
out.append("struct AGlyph { uint32_t at; uint16_t code; uint8_t w, h; int8_t x, y; uint16_t adv16; };")
out.append("struct AFont  { uint8_t count; const AGlyph *glyphs; const uint8_t *bits; uint8_t capH, size; };")
out.append("")


def dump(name, ctype, data, per=40):
    out.append(f"static const {ctype} {name}[] = {{")
    for i in range(0, len(data), per):
        out.append("  " + ",".join(str(b) for b in data[i:i + per]) + ",")
    out.append("};")


# Edges a little fuller, as the design's browser draws them (and easier to read on the small screen)
GAMMA = [round(255 * (i / 255) ** 0.8) for i in range(256)]

static_cache = {}


def static_font(path, weight):
    """The variable font at one weight, as a static font (for exact advances)."""
    key = (path, weight)
    if key not in static_cache:
        vf = TTFont(path)
        inst = instantiateVariableFont(vf, {"wght": weight})
        buf = io.BytesIO()
        inst.save(buf)
        static_cache[key] = buf.getvalue()
    return static_cache[key]


for name, path, weight, size, chars, what in FONTS:
    data = static_font(path, weight)
    tt = TTFont(io.BytesIO(data))
    upm = tt["head"].unitsPerEm
    cmap = tt.getBestCmap()
    hmtx = tt["hmtx"]
    f = ImageFont.truetype(io.BytesIO(data), size)
    cap = -f.getbbox("H", anchor="ls")[1]
    glyphs, bits = [], []
    for ch in chars:
        at = len(bits)
        adv = hmtx[cmap[ord(ch)]][0] * size / upm
        x0, y0, x1, y1 = f.getbbox(ch, anchor="ls")
        w, h = max(0, x1 - x0), max(0, y1 - y0)
        if w and h:
            im = Image.new("L", (w, h), 0)
            ImageDraw.Draw(im).text((-x0, -y0), ch, font=f, fill=255, anchor="ls")
            bits.extend(GAMMA[b] for b in im.tobytes())
        glyphs.append((at, ord(ch), w, h, x0, y0, round(adv * 16)))
    lo = name.lower()
    out.append(f"// {name}: {os.path.basename(path).split('[')[0]} {weight}, {size} px - {what}")
    dump(lo + "_bits", "uint8_t", bits or [0])
    out.append(f"static const AGlyph {lo}_glyphs[] = {{")
    for g in glyphs:
        out.append("  {%d,%d,%d,%d,%d,%d,%d}," % g)
    out.append("};")
    out.append(f"static const AFont {name} = {{ {len(chars)}, {lo}_glyphs, {lo}_bits, {cap}, {size} }};")
    out.append("")

open(os.path.join(ROOT, "Assets.h"), "w").write("\n".join(out) + "\n")

# ── the companion script, served by the board ───────────────────────────────
script = open(os.path.join(HERE, "agentlight.py"), "rb").read()
c = ["// Made by tools/make_assets.py from tools/agentlight.py - do not edit by hand.",
     "// The board serves it at http://<board>:8080/agentlight.py.",
     "#pragma once",
     "#include <stdint.h>",
     "#include <stddef.h>",
     ""]
c.append("static const uint8_t COMPANION_PY[] = {")
for i in range(0, len(script), 32):
    c.append("  " + ",".join(str(b) for b in script[i:i + 32]) + ",")
c.append("};")
c.append(f"static const size_t COMPANION_PY_LEN = {len(script)};")
open(os.path.join(ROOT, "Companion.h"), "w").write("\n".join(c) + "\n")
print("Assets.h and Companion.h written", file=sys.stderr)
