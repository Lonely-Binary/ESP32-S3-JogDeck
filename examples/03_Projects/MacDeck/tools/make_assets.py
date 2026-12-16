# Make Assets.h for MacDeck from the design folder (direction B, "Phosphor VFD").
#
#   python3 tools/make_assets.py <design folder MacDeck_B> > Assets.h
#
# Needs Pillow and qrcode (pip install pillow qrcode).
#
# - The dot-grid background, as RGB565.
# - Share Tech Mono (tools/fonts, SIL Open Font License 1.1) as anti-aliased bitmaps, drawn by
#   FreeType through Pillow exactly as the design's own drawing program did.
# - The control, alert and status icons as 8-bit masks (their glow is in the mask),
#   coloured when drawn.
# - The "done" animation strip (10 frames of 52 x 52), as RGB565.
# - The QR code for the Helper download page.
import os, sys
from PIL import Image, ImageFont
import qrcode

D = sys.argv[1]
HELPER_URL = os.environ.get("HELPER_URL", "https://github.com/Lonely-Binary/ESP32-S3-JogDeck/releases/latest")
TTF = os.path.join(os.path.dirname(__file__), "fonts", "ShareTechMono-Regular.ttf")   # SIL OFL 1.1, see fonts/
out = ["// Made by tools/make_assets.py from the design folder - do not edit by hand.",
       "// Font: Share Tech Mono (SIL Open Font License 1.1).",
       "#pragma once", "#include <stdint.h>", ""]


def rgb565(r, g, b):
    return (r >> 3) << 11 | (g >> 2) << 5 | b >> 3


def dump(name, ctype, data, per=24):
    out.append(f"static const {ctype} {name}[] = {{")
    for i in range(0, len(data), per):
        out.append("  " + ",".join(str(v) for v in data[i:i + per]) + ",")
    out.append("};")


# ── background ──
bg = Image.open(os.path.join(D, "assets", "background", "bg_dotgrid_284x76.png")).convert("RGB")
dump("BG", "uint16_t", [rgb565(*p) for p in bg.getdata()])
out.append("")

# ── fonts ──
ASCII = "".join(chr(c) for c in range(32, 127)) + "·°"
NUM = " 0123456789.%:-/+GMKBTC°"
SIZES = [(12, ASCII), (16, ASCII), (24, ASCII), (28, NUM), (32, NUM), (40, NUM), (48, NUM)]
out.append("struct MGlyph { uint16_t code; uint32_t at; uint8_t w, h; int8_t x, y; };")
out.append("struct MFont { uint8_t size; uint8_t count; const MGlyph *glyphs; const uint8_t *bits; uint16_t adv256; uint8_t capH; };")
for size, chars in SIZES:
    f = ImageFont.truetype(TTF, size)
    cap = f.getbbox("H")
    capTop, capH = cap[1], cap[3] - cap[1]
    bits, table = bytearray(), []
    for c in chars:
        bb = f.getbbox(c)
        if c == " " or bb[2] <= bb[0]:
            table.append((ord(c), 0, 0, 0, 0, 0))
            continue
        w, h = bb[2] - bb[0], bb[3] - bb[1]
        im = Image.new("L", (w, h), 0)
        from PIL import ImageDraw
        ImageDraw.Draw(im).text((-bb[0], -bb[1]), c, font=f, fill=255)
        table.append((ord(c), len(bits), w, h, bb[0], bb[1] - capTop))
        bits += im.tobytes()
    table.sort()
    dump(f"F{size}_BITS", "uint8_t", list(bits), 32)
    out.append(f"static const MGlyph F{size}_GLYPHS[] = {{")
    for g in table:
        out.append("  {%d,%d,%d,%d,%d,%d}," % g)
    out.append("};")
    adv = round(0.54 * size * 256)
    out.append(f"static const MFont F{size} = {{ {size}, {len(table)}, F{size}_GLYPHS, F{size}_BITS, {adv}, {capH} }};")
    out.append("")

# ── icons: masks ──
ACTIONS = ["awake", "mic", "focus", "lock", "screen", "snap", "theme", "eject", "trash"]


def mask(path):
    im = Image.open(path).convert("RGBA")
    return im.size, list(im.getchannel("A").getdata()), im


names = []
for a in ACTIONS:
    for kind in ("on_36", "off_36", "off_24"):
        (w, h), m, im = mask(os.path.join(D, "assets", "icons", f"{a}_{kind}.png"))
        nm = f"IC_{a.upper()}_{kind.upper()}"
        dump(nm, "uint8_t", m, 44)
        names.append(nm)
        if kind == "off_24":       # the neighbours: their own colour at 20 %
            px = [p for p in im.getdata() if p[3] > 200]
            r = sum(p[0] for p in px) // len(px); g = sum(p[1] for p in px) // len(px); b = sum(p[2] for p in px) // len(px)
            out.append(f"static const uint16_t {nm}_COLOR = 0x{rgb565(r, g, b):04X};")
for a in ("backup", "battery", "disk", "memory"):
    (w, h), m, _ = mask(os.path.join(D, "assets", "icons", f"alert_{a}_36.png"))
    dump(f"ALI_{a.upper()}", "uint8_t", m, 44)
for a, f in (("CUP", "keep_awake_cup_12.png"), ("MUTED", "mic_muted_12.png")):
    (w, h), m, _ = mask(os.path.join(D, "assets", "status", f))
    dump(f"ST_{a}", "uint8_t", m, 12)
out.append("")

# ── two small drawings that are only in the screens: the Wi-Fi sign and the
#    charging bolt, lifted off the design (their glow included) ──
scr = lambda n: Image.open(os.path.join(D, "screens", "1x", n + ".png")).convert("RGB")
net = scr("network")
wifi = []
for y in range(18, 34):
    for x in range(208, 224):
        g, g0 = net.getpixel((x, y))[1], bg.getpixel((x, y))[1]
        wifi.append(max(0, min(255, round((g - g0) * 255 / (244 - g0)))))
dump("WIFI16", "uint8_t", wifi, 16)
chg = scr("battery_charging")
bolt = []
for y in range(31, 47):
    for x in range(125, 141):
        under = 72 if (x - 99) % 7 < 5 and 27 <= y < 51 else bg.getpixel((x, y))[0]
        r = chg.getpixel((x, y))[0]
        bolt.append(max(0, min(255, round((r - under) * 255 / (232 - under))) if r > under else 0))
dump("BOLT16", "uint8_t", bolt, 16)
out.append("")

# ── the "done" animation ──
strip = Image.open(os.path.join(D, "assets", "animation", "done_strip_52x52x10.png")).convert("RGB")
dump("DONE_STRIP", "uint16_t", [rgb565(*p) for p in strip.getdata()], 26)
out.append("#define DONE_FRAMES 10")
out.append("#define DONE_MS 40")
out.append("")

# ── the QR code for the Helper download page ──
qr = qrcode.QRCode(error_correction=qrcode.constants.ERROR_CORRECT_L, border=0)
qr.add_data(HELPER_URL)
qr.make(fit=True)
mat = qr.get_matrix()
n = len(mat)
out.append(f"// {HELPER_URL}")
out.append(f"#define HELPER_QR_N {n}")
dump("HELPER_QR", "uint8_t", [1 if v else 0 for row in mat for v in row], n)
print("\n".join(out))
