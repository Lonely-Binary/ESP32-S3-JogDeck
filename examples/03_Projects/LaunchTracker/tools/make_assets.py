# Make Assets.h for LaunchTracker: the design's font and the rocket shapes.
#
#   Big Shoulders Display (variable font, weight axis), SIL Open Font License 1.1,
#   from fonts.google.com
#
# Usage (needs `pip install pillow`):
#   python3 make_assets.py BigShouldersDisplay[wght].ttf > ../Assets.h
#   (needs `pip install pillow numpy matplotlib`)
#
# The rockets (Falcon 9, Falcon Heavy, Starship) are drawn here from their real
# proportions in metres, shaded as lit from above; see "Rockets" below.
import os, sys
from PIL import Image, ImageDraw, ImageFont

font_path = sys.argv[1]
ASCII = [chr(c) for c in range(32, 127)]
UPPER = list(" -+:0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ")
MID_DOT = "\u00b7"
GAMMA = float(os.environ.get("GAMMA", "0.6"))   # the browser draws text a little bolder

# name, weight, pixel size, characters
fonts = [
    ("F12", 700, 12, ASCII + [MID_DOT]),
    ("F12B", 800, 12, ASCII + [MID_DOT]),
    ("F13", 700, 13, ASCII + [MID_DOT]),
    ("F13B", 800, 13, ASCII + [MID_DOT]),
    ("F20B", 800, 20, ASCII + [MID_DOT]),
    ("F22B", 800, 22, ASCII + [MID_DOT]),
    ("F24B", 800, 24, ASCII + [MID_DOT]),
    ("F26B", 800, 26, UPPER),
    ("F28B", 800, 28, ASCII + [MID_DOT]),
    ("F66B", 800, 66, list("0123456789")),
]

out = []
out.append("// Made by tools/make_assets.py - do not edit by hand.")
out.append("// Font: Big Shoulders Display (SIL Open Font License 1.1). Each glyph is an")
out.append("// 8-bit coverage map placed on its baseline. Rockets: drawn from real proportions.")
out.append("#pragma once")
out.append("#include <stdint.h>")
out.append("")
out.append("struct LGlyph { uint32_t at; uint16_t code; uint8_t w, h; int8_t x, y; uint16_t adv16; };")
out.append("struct LFont  { uint8_t count; const LGlyph *glyphs; const uint8_t *bits; uint8_t asc, desc, size; };")
out.append("// A rocket, nose to the right: w x h pixels of two bytes, shade (0 dark .. 255")
out.append("// highlight) and coverage (0..255); the sketch maps the shade onto a colour.")
out.append("struct LRocket { uint8_t w, h; const uint8_t *px; };")
out.append("")


def dump(name, ctype, data, per=40):
    out.append(f"static const {ctype} {name}[] = {{")
    for i in range(0, len(data), per):
        out.append("  " + ",".join(str(b) for b in data[i:i + per]) + ",")
    out.append("};")


for name, weight, size, chars in fonts:
    f = ImageFont.truetype(font_path, size)
    f.set_variation_by_axes([weight])
    big = ImageFont.truetype(font_path, size * 16)          # unhinted advances, in 1/16 px
    f4 = ImageFont.truetype(font_path, size * 4)
    f4.set_variation_by_axes([weight])
    big.set_variation_by_axes([weight])
    asc, desc = f.getmetrics()
    glyphs, bits = [], []
    for ch in chars:
        # drawn 4x and shrunk: unhinted, like the browser that drew the design
        at = len(bits)
        adv16 = round(big.getlength(ch))
        X0, Y0, X1, Y1 = f4.getbbox(ch, anchor="ls")
        if X1 > X0 and Y1 > Y0:
            x0, y0 = X0 // 4 - 1, Y0 // 4 - 1
            x1, y1 = -(-X1 // 4) + 1, -(-Y1 // 4) + 1
            im = Image.new("L", ((x1 - x0) * 4, (y1 - y0) * 4), 0)
            ImageDraw.Draw(im).text((-x0 * 4, -y0 * 4), ch, font=f4, fill=255, anchor="ls")
            im = im.resize((x1 - x0, y1 - y0), Image.BOX)
            im = im.point(lambda a: round(255 * (a / 255) ** GAMMA))   # the browser's text is a little bolder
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
    out.append(f"static const LGlyph {lo}_glyphs[] = {{")
    for g in glyphs:
        out.append("  {%d,%d,%d,%d,%d,%d,%d}," % g)
    out.append("};")
    out.append(f"static const LFont {name} = {{ {len(chars)}, {lo}_glyphs, {lo}_bits, {asc}, {desc}, {size} }};")
    out.append("")


# ── Rockets ─────────────────────────────────────────────────────────────────
# Drawn from the real proportions (in metres), lying down with the nose to the
# right, lit from above: each pixel is a shade (0 dark .. 255 highlight) and a
# coverage. The sketch maps the shade onto any colour (amber, grey, dimmed).
import numpy as np

SS = 8                                    # sub-samples per pixel, each way


def light(v, m, spec=0.35):
    """A cylinder lit from above and in front. v: -1 top .. 1 bottom; m: paint"""
    v = np.clip(v, -1, 1)
    n = np.sqrt(1 - v * v)
    d = np.clip(-0.55 * v + 0.83 * n, 0, 1)
    return np.clip(m * (0.30 + 0.70 * d) + spec * d ** 14 * (m > 0.5), 0, 1)


class Drawing:
    def __init__(self, X, Y):
        self.X, self.Y = X, Y
        self.cover = np.zeros(X.shape, bool)
        self.shade = np.zeros(X.shape)

    def paint(self, mask, shade):
        self.cover |= mask
        self.shade = np.where(mask, shade, self.shade)

    def cyl(self, x0, x1, r, m, cy=0.0, rings=(), ring=0.82, profile=None):
        """A body from x0 to x1: radius r, or r * profile(t) (t 0..1 along it)"""
        X, Y = self.X, self.Y
        rr = r if profile is None else r * profile(np.clip((X - x0) / (x1 - x0), 0, 1))
        mask = (X >= x0) & (X < x1) & (np.abs(Y - cy) <= rr)
        v = (Y - cy) / np.maximum(rr, 1e-6)
        sh = light(v, m)
        for rx in rings:                                       # panel lines
            sh = np.where(np.abs(X - rx) < 0.22, sh * ring, sh)
        self.paint(mask, sh)

    def poly(self, pts, m, flat=0.0):
        """A flat part (fins, flaps, legs): a polygon, lit a little from the top"""
        from matplotlib.path import Path
        pts = np.array(pts)
        mask = Path(pts).contains_points(np.c_[self.X.ravel(), self.Y.ravel()]).reshape(self.X.shape)
        y0, y1 = pts[:, 1].min(), pts[:, 1].max()
        t = (self.Y - y0) / max(y1 - y0, 1e-6)
        self.paint(mask, np.clip(m * (1.15 - 0.45 * t) + flat, 0, 1))


def ogive(t):
    return np.sqrt(np.clip(1 - t ** 1.9, 0, 1))


def falcon_core(d, cy=0.0, side=0, payload=True):
    """One Falcon core. side: 0 the centre/Falcon 9, -1 a top booster, +1 a bottom one"""
    r = 1.85
    d.cyl(-1.8, 0, 1.0, 0.55, cy, profile=lambda t: 1.75 - 0.75 * t)   # engine bells
    d.cyl(0, 41.2, r, 0.86, cy, rings=(10.5, 21, 31.5))               # first stage
    legs = [-1, 1] if side == 0 else [side]
    for s in legs:                                                   # folded legs
        y = cy + s * r
        d.poly([(0.2, y - s * 0.55), (0.2, y + s * 0.35), (10.5, y + s * 0.05), (10.5, y - s * 0.4)], 0.30)
    if not payload:                                                  # side booster: nose cone
        d.cyl(41.2, 47.5, r, 0.86, cy, profile=ogive)
        y = cy + side * r
        d.poly([(38.2, y), (38.2, y + side * 1.9), (40.2, y + side * 1.9), (40.2, y)], 0.40, 0.1)
        return
    d.cyl(41.2, 47.8, r, 0.20, cy)                                    # black interstage
    for s in legs:                                                   # grid fins
        y = cy + s * r
        d.poly([(44.2, y), (44.2, y + s * 1.9), (46.4, y + s * 1.9), (46.4, y)], 0.40, 0.1)
    d.cyl(47.8, 57.6, r, 0.86, cy, rings=(52.5,))                    # second stage
    d.cyl(57.6, 58.8, r, 0.86, cy, profile=lambda t: 1 + 0.4 * t)     # payload adapter
    d.cyl(58.8, 64.4, 2.6, 0.92, cy)                                  # fairing, wider than the body
    d.cyl(64.4, 70.6, 2.6, 0.92, cy, profile=ogive)
    X, Y = d.X, d.Y                                                  # the fairing's seam
    seam = (X > 58.8) & (X < 70.2) & (np.abs(Y - cy) < 0.16)
    d.shade = np.where(seam & d.cover, d.shade * 0.55, d.shade)


def falcon9(d):
    falcon_core(d)


def falcon_heavy(d):
    falcon_core(d)
    falcon_core(d, -4.35, -1, payload=False)
    falcon_core(d, 4.35, 1, payload=False)


def starship(d):
    r = 4.5
    d.cyl(-3.0, 0, 3.0, 0.55, profile=lambda t: 1.35 - 0.35 * t)       # Raptor bells
    d.cyl(0, 69, r, 0.80, rings=(6, 12, 18, 24, 30, 36, 42, 48, 54, 60), ring=0.88)   # Super Heavy
    for s in (-1, 1):                                                 # grid fins
        d.poly([(62.6, s * r), (62.6, s * 7.4), (67.8, s * 7.4), (67.8, s * r)], 0.40, 0.1)
        X, Y = d.X, d.Y
        lattice = (X > 63.2) & (X < 67.6) & (np.abs(Y) > r + 0.2) & (np.abs(Y) < 7.4) & (np.mod(X - 62.6, 1.3) < 0.5)
        d.shade = np.where(lattice, d.shade * 0.5, d.shade)
    d.cyl(69, 72.6, r, 0.34)                                          # hot-staging ring and its vents
    X, Y = d.X, d.Y
    vents = (X > 69.3) & (X < 72.3) & (np.abs(Y) < r * 0.85) & (np.mod(X - 69.3, 0.75) < 0.35)
    d.shade = np.where(vents, d.shade * 0.45, d.shade)
    shield = lambda: (d.Y > -0.3)                                     # the black heat shield, underneath
    d.cyl(72.6, 108, r, 0.84, rings=(80, 88, 96, 104), ring=0.9)      # Ship
    d.cyl(108, 121, r, 0.84, profile=ogive)
    tiles = (d.X > 72.6) & shield() & d.cover
    d.shade = np.where(tiles, light((d.Y) / r, 0.17), d.shade)
    for s in (-1, 1):
        d.poly([(73.0, s * r), (74.6, s * 8.2), (81.0, s * 8.2), (83.4, s * r)], 0.30)        # aft flaps
        d.poly([(103.4, s * r * 0.98), (105.4, s * 7.0), (109.8, s * 7.0), (111.6, s * r * 0.86)], 0.30)  # forward


SHAPES = {   # draw, x from, x to, half height (all in metres)
    "f9": (falcon9, -1.8, 70.6, 3.8),
    "fh": (falcon_heavy, -1.8, 70.6, 8.2),
    "ss": (starship, -3.0, 121, 8.3),
}


def make_rocket(kind, w):
    draw, x0, x1, hh = SHAPES[kind]
    s = w / (x1 - x0)                       # pixels per metre
    fat = 1.7 if w <= 64 else 1.35          # stouter than real (an icon, not a drawing), to read at a glance
    h = int(np.ceil(2 * hh * s * fat)) + 1
    xs = x0 + (np.arange(w * SS) + 0.5) / (SS * s)
    ys = (np.arange(h * SS) + 0.5) / (SS * s * fat) - h / (2 * s * fat)
    X, Y = np.meshgrid(xs, ys)
    d = Drawing(X, Y)
    draw(d)
    c = d.cover.reshape(h, SS, w, SS).astype(float)
    sh = (d.shade * d.cover).reshape(h, SS, w, SS)
    cov = c.sum(axis=(1, 3))
    shade = np.where(cov > 0, sh.sum(axis=(1, 3)) / np.maximum(cov, 1), 0)
    alpha = cov / (SS * SS)
    px = []
    for j in range(h):
        for i in range(w):
            px += [int(round(shade[j, i] * 255)), int(round(alpha[j, i] * 255))]
    return w, h, px


rockets = [
    ("RK_F9_HDR", make_rocket("f9", 64)), ("RK_SS_HDR", make_rocket("ss", 64)), ("RK_FH_HDR", make_rocket("fh", 40)),
    ("RK_F9_SM", make_rocket("f9", 40)), ("RK_SS_SM", make_rocket("ss", 40)), ("RK_FH_SM", make_rocket("fh", 40)),
    ("RK_F9_LG", make_rocket("f9", 112)), ("RK_SS_LG", make_rocket("ss", 112)), ("RK_FH_LG", make_rocket("fh", 112)),
    ("RK_SS_MID", make_rocket("ss", 60)), ("RK_F9_MID", make_rocket("f9", 96)),
]
for name, (w, h, px) in rockets:
    lo = name.lower()
    dump(lo + "_px", "uint8_t", px, 2 * w)
    out.append(f"static const LRocket {name} = {{ {w}, {h}, {lo}_px }};")
    out.append("")

print("\n".join(out))
