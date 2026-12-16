# Make Assets.h for FitBuddy: the design's shapes as 8-bit coverage masks.
#
# Each shape is drawn by Google Chrome from the same SVG as on the design page
# (white on black), then cut out: the program colours it when it draws it.
#   chevrons, pills, cups, the four stretch figures, the menu's selected row,
#   the 8 milestone sparkle frames (lime and white parts apart), and the
#   last-3-second digits 3, 2, 1 at their pulse sizes.
#
# Usage (needs Google Chrome and `pip install pillow`), from the sketch folder:
#   python3 tools/make_assets.py "BigShouldersDisplay[wght].ttf" > Assets.h
import json, os, subprocess, sys, tempfile
from PIL import Image

CHROME = os.environ.get("CHROME", "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome")
bs_path = os.path.abspath(sys.argv[1])
W, B = "#fff", "#000"


def svg(w, h, body, extra=""):
    return f'<svg width="{w}" height="{h}" viewBox="0 0 {w} {h}" {extra} style="position:absolute;left:0;top:0">{body}</svg>'


assets = []   # name, w, h, inner html (drawn at 0,0 of a w x h box), crop to ink (with offset)
assets.append(("A_CHEV_UP", 14, 8, svg(14, 8, f'<path d="M1 7L7 1L13 7" fill="none" stroke="{W}" stroke-width="2"/>'), False))
assets.append(("A_CHEV_DN", 14, 8, svg(14, 8, f'<path d="M1 1L7 7L13 1" fill="none" stroke="{W}" stroke-width="2"/>'), False))
assets.append(("A_PILL46", 46, 24, f'<div style="position:absolute;left:0;top:0;width:46px;height:24px;background:{W};border-radius:12px"></div>', False))
assets.append(("A_PILL48", 48, 24, f'<div style="position:absolute;left:0;top:0;width:48px;height:24px;background:{W};border-radius:12px"></div>', False))
assets.append(("A_ROW", 214, 22, f'<div style="position:absolute;left:0;top:0;width:214px;height:22px;background:{W};border-radius:3px"></div>', False))
assets.append(("A_CUP_FULL", 12, 18, svg(12, 18, f'<path d="M1 1H11L10 17H2Z" fill="{W}" stroke="{W}" stroke-width="2" stroke-linejoin="miter"/>'), False))
assets.append(("A_CUP_EMPTY", 12, 18, svg(12, 18, f'<path d="M1 1H11L10 17H2Z" fill="none" stroke="{W}" stroke-width="2" stroke-linejoin="miter"/>'), False))

POSES = ["M20 40L20 20M20 22L12 6M20 22L28 6M20 40L14 60M20 40L26 60",
         "M20 40L18 20M18 22L8 8M18 22L12 4M20 40L14 60M20 40L26 60",
         "M20 40L22 20M22 22L32 8M22 22L28 4M20 40L14 60M20 40L26 60",
         "M20 40L20 20M20 24L10 30M20 24L30 30M20 40L14 60M20 40L26 60"]
HEAD = [(20, 13), (17, 13), (23, 13), (20, 13)]
for i, (p, h) in enumerate(zip(POSES, HEAD)):
    body = (f'<circle cx="{h[0]}" cy="{h[1]}" r="5" fill="none" stroke="{W}" stroke-width="2"/>'
            f'<path d="{p}" fill="none" stroke="{W}" stroke-width="2" stroke-linecap="square"/>')
    assets.append((f"A_FIG{i}", 40, 64, svg(40, 64, body), False))


def sparkle(f, want):
    """The design's sparkle frame f (0..7): only the rects of one colour (lime or white)."""
    s, cx, cy, r = "", 48, 38, 6 + f * 5
    a = 1 if f < 6 else (8 - f) / 3
    pts = [(0, -1), (1, 0), (0, 1), (-1, 0), (.7, -.7), (.7, .7), (-.7, .7), (-.7, -.7)]
    for i, p in enumerate(pts):
        big = i < 4
        rr = r if big else r * .75
        x, y = js_round(cx + p[0] * rr), js_round(cy + p[1] * rr)
        sz = (4 if f < 5 else 2) if big else 2
        col = "w" if i % 2 else "l"
        if col == want:
            s += f'<rect x="{x - sz / 2}" y="{y - sz / 2}" width="{sz}" height="{sz}" fill="{W}" opacity="{a}"/>'
        if big and 1 < f < 6 and want == "l":
            s += (f'<rect x="{js_round(cx + p[0] * (rr - 6)) - 1}" y="{js_round(cy + p[1] * (rr - 6)) - 1}" '
                  f'width="2" height="2" fill="{W}" opacity="{a * .6}"/>')
    if f < 3 and want == "l":
        s += f'<rect x="{cx - 2 - f}" y="{cy - 2 - f}" width="{4 + 2 * f}" height="{4 + 2 * f}" fill="{W}"/>'
    return svg(96, 76, s, 'shape-rendering="crispEdges"')


def js_round(v):   # Math.round: halves go up
    import math
    return math.floor(v + 0.5)


for f in range(8):
    assets.append((f"A_SPARK_L{f}", 96, 76, sparkle(f, "l"), False))
    assets.append((f"A_SPARK_W{f}", 96, 76, sparkle(f, "w"), False))

# last-3-second digit: box 126 x 72 at (150, 2) of the screen, text right-aligned,
# scaled about 90 % / 50 %; the strip covers x 150..279. Scales of the prototype's
# first 250 ms of each second (50 ms a frame), then 1.00 (the plain font).
PULSE = [1.15, 1.12, 1.09, 1.06, 1.03]
for d in "123":
    for k, sc in enumerate(PULSE):
        body = (f'<p style="position:absolute;margin:0;white-space:nowrap;left:150px;top:2px;width:126px;'
                f'text-align:right;font:800 72px/72px BS;color:{W};font-variant-numeric:tabular-nums;'
                f'transform:scale({sc:.2f});transform-origin:90% 50%">{d}</p>')
        assets.append((f"A_PULSE{d}_{k}", 284, 76, body, True))

PAGE_W, GAP = 1200, 8
cells, x, y, rowh = [], 0, 0, 0
for a in assets:
    w, h = a[1], a[2]
    if x + w + GAP > PAGE_W:
        x, y, rowh = 0, y + rowh + GAP, 0
    cells.append((x + GAP, y + GAP))
    x += w + GAP
    rowh = max(rowh, h)
PAGE_H = y + rowh + 2 * GAP

html = [f"""<!doctype html><html><head><meta charset="utf-8"><style>
@font-face{{font-family:BS;src:url("file://{bs_path}");font-weight:100 900}}
html,body{{margin:0;background:{B};width:{PAGE_W}px;height:{PAGE_H}px;overflow:hidden}}
.c{{position:absolute;overflow:hidden;-webkit-font-smoothing:antialiased}}
</style></head><body>"""]
for (name, w, h, inner, _), (cx, cy) in zip(assets, cells):
    html.append(f'<div class="c" style="left:{cx}px;top:{cy}px;width:{w}px;height:{h}px">{inner}</div>')
html.append("</body></html>")

tmp = tempfile.mkdtemp()
page = os.path.join(tmp, "assets.html")
open(page, "w", encoding="utf-8").write("\n".join(html))
shot = os.path.join(tmp, "assets.png")
subprocess.run([CHROME, "--headless=new", "--disable-gpu", "--hide-scrollbars", "--force-device-scale-factor=1",
                "--allow-file-access-from-files", "--virtual-time-budget=10000", f"--user-data-dir={tmp}/profile",
                f"--window-size={PAGE_W},{PAGE_H}", f"--screenshot={shot}", "file://" + page],
               check=True, capture_output=True)
atlas = Image.open(shot).convert("L")
if os.environ.get("KEEP_ATLAS"):
    atlas.save(os.environ["KEEP_ATLAS"])

out = ["// Made by tools/make_assets.py - do not edit by hand.",
       "// Shapes of the design as 8-bit coverage masks, coloured when drawn.",
       "#pragma once", "#include <stdint.h>", "",
       "struct FMask { int16_t x, y; uint16_t w, h; const uint8_t *bits; };   // x, y: offset in its box", ""]
for (name, w, h, inner, crop), (cx, cy) in zip(assets, cells):
    im = atlas.crop((cx, cy, cx + w, cy + h))
    ox = oy = 0
    if crop:
        bb = im.getbbox()
        im = im.crop(bb)
        ox, oy = bb[0], bb[1]
    data = im.tobytes()
    lo = name.lower()
    out.append(f"static const uint8_t {lo}_bits[] = {{")
    for i in range(0, len(data), 32):
        out.append("  " + ",".join(str(b) for b in data[i:i + 32]) + ",")
    out.append("};")
    out.append(f"static const FMask {name} = {{ {ox}, {oy}, {im.width}, {im.height}, {lo}_bits }};")
out.append("")
out.append("static const FMask *const A_FIG[4] = { &A_FIG0, &A_FIG1, &A_FIG2, &A_FIG3 };")
out.append("static const FMask *const A_SPARK_L[8] = { " + ", ".join(f"&A_SPARK_L{f}" for f in range(8)) + " };")
out.append("static const FMask *const A_SPARK_W[8] = { " + ", ".join(f"&A_SPARK_W{f}" for f in range(8)) + " };")
out.append("static const FMask *const A_PULSE[3][5] = {")
for d in "123":
    out.append("  { " + ", ".join(f"&A_PULSE{d}_{k}" for k in range(5)) + " },")
out.append("};")
print("\n".join(out))
