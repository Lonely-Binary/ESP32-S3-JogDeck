# Make Fonts.h for FitBuddy: the design's two fonts as anti-aliased bitmap fonts.
#
#   Big Shoulders Display (variable, weight axis) and Inter (variable),
#   both SIL Open Font License 1.1, from fonts.google.com
#
# The letters are drawn by Google Chrome, exactly as the design page draws them
# (same anti-aliasing, tabular digits, kerning), then cut out one by one.
#
# Usage (needs Google Chrome and `pip install pillow`), from the sketch folder:
#   python3 tools/make_fonts.py "BigShouldersDisplay[wght].ttf" "Inter[opsz,wght].ttf" > Fonts.h
import json, os, subprocess, sys, tempfile
from PIL import Image

CHROME = os.environ.get("CHROME", "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome")
bs_path, in_path = (os.path.abspath(p) for p in sys.argv[1:3])

ASCII = "".join(chr(c) for c in range(32, 127))
EXTRA = "·−±×●▼—"            # the last four come from the system font, as on the design page
UPPER = " !%'+-./0123456789:ABCDEFGHIJKLMNOPQRSTUVWXYZ·−±"
DIGITS = " 0123456789:"

# name, family, weight, pixel size, characters
FONTS = [
    ("F_B72", "BS", 800, 72, DIGITS),           # the workout timer
    ("F_B56", "BS", 800, 56, UPPER),            # weight, cups, stands, milestone
    ("F_B48", "BS", 800, 48, UPPER),            # STAND UP
    ("F_B40", "BS", 800, 40, UPPER),            # HELLO, TRAIN, the preset's name
    ("F_B32", "BS", 800, 32, ASCII + EXTRA),    # today's tiles, next-in, stretch moves
    ("F_B24", "BS", 800, 24, ASCII + EXTRA),    # deltas, WORK / REST, the AVG value
    ("F_B20", "BS", 800, 20, ASCII + EXTRA),    # menu items, stat values
    ("F_I12", "IN", 600, 12, ASCII + EXTRA),    # every label
    ("F_I12B", "IN", 700, 12, ASCII + EXTRA),   # pills, rail text
    ("F_I16B", "IN", 700, 16, ASCII + EXTRA),   # the Wi-Fi name
]

# where each letter goes on the atlas page: each one phases() times, a quarter (or
# half) pixel further right each time, as Chrome places letters at quarter pixels
import os as _os
BIG_PHASES = int(_os.environ.get("BIG_PHASES", "4"))   # 2 or 1: smaller, a little less exact
phases = lambda size: 4 if size <= 24 else BIG_PHASES
PAGE_W = 2400
cells, y = [], 0
for fi, (name, fam, wt, size, chars) in enumerate(FONTS):
    cw, ch = size * 2, int(size * 1.7)
    x = 0
    for c in chars:
        for ph in range(phases(size)):
            if x + cw > PAGE_W:
                x, y = 0, y + ch
            cells.append((fi, c, ph, x + size // 2, y + size // 3))
            x += cw
    y += ch
PAGE_H = y + 10

esc = lambda c: c.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")
html = [f"""<!doctype html><html><head><meta charset="utf-8"><style>
@font-face{{font-family:BS;src:url("file://{bs_path}");font-weight:100 900}}
@font-face{{font-family:IN;src:url("file://{in_path}");font-weight:100 900}}
html,body{{margin:0;background:#000;width:{PAGE_W}px;height:{PAGE_H}px;overflow:hidden}}
p{{position:absolute;margin:0;white-space:pre;color:#fff;font-variant-numeric:tabular-nums;-webkit-font-smoothing:antialiased}}
#m{{position:absolute;left:0;top:{PAGE_H + 100}px;white-space:pre;font-variant-numeric:tabular-nums}}
</style></head><body>"""]
for fi, c, ph, x, yy in cells:
    _, fam, wt, size, _ = FONTS[fi]
    html.append(f'<p style="left:{x + ph / phases(size)}px;top:{yy}px;font:{wt} {size}px/{size}px {fam};font-variant-numeric:tabular-nums">{esc(c)}</p>')
html.append('<span id="m"></span><pre id="out"></pre><script>')
html.append("const FONTS=" + json.dumps([[f[1], f[2], f[3], f[4]] for f in FONTS]) + ";")
html.append(r"""
const KERN=" ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789.,:-/'·−";
document.fonts.ready.then(()=>{
 const m=document.getElementById('m'),res=[];
 const W=t=>{m.textContent=t;return m.getBoundingClientRect().width};
 for(const [fam,wt,size,chars] of FONTS){
  m.style.font=`${wt} ${size}px/${size}px ${fam}`;m.style.fontVariantNumeric='tabular-nums';   // after font: it resets it
  const adv={};for(const c of chars)adv[c]=W(c);
  const kern=[];const ks=[...KERN].filter(c=>chars.includes(c));
  for(const a of ks)for(const b of ks){const k=W(a+b)-adv[a]-adv[b];if(Math.abs(k)>=1/32)kern.push([a,b,k])}
  res.push({adv,kern})}
 document.getElementById('out').textContent=JSON.stringify(res);
});</script></body></html>""")

tmp = tempfile.mkdtemp()
page = os.path.join(tmp, "atlas.html")
open(page, "w", encoding="utf-8").write("\n".join(html))
base = [CHROME, "--headless=new", "--disable-gpu", "--hide-scrollbars", "--force-device-scale-factor=1",
        "--allow-file-access-from-files", "--virtual-time-budget=20000", f"--user-data-dir={tmp}/profile"]
shot = os.path.join(tmp, "atlas.png")
subprocess.run(base + [f"--window-size={PAGE_W},{PAGE_H}", f"--screenshot={shot}", "file://" + page],
               check=True, capture_output=True)
dom = subprocess.run(base + ["--dump-dom", "file://" + page], check=True, capture_output=True, text=True).stdout
start = dom.index('<pre id="out">') + len('<pre id="out">')
metrics = json.loads(dom[start:dom.index("</pre>", start)].replace("&amp;", "&").replace("&lt;", "<").replace("&gt;", ">"))
atlas = Image.open(shot).convert("L")
if os.environ.get("KEEP_ATLAS"):
    atlas.save(os.environ["KEEP_ATLAS"])

out = ["// Made by tools/make_fonts.py - do not edit by hand.",
       "// Fonts: Big Shoulders Display and Inter (SIL Open Font License 1.1), drawn by",
       "// Chrome as on the design page. Each glyph is an 8-bit coverage map; x, y place",
       "// it from the top-left of the line box (as CSS line-height = font size). Each letter",
       "// comes `phases` times, drawn 0, 1/4, 2/4, 3/4 px to the right of a whole pixel.",
       "#pragma once", "#include <stdint.h>", "",
       "struct FGlyph { uint16_t code; uint32_t at; uint8_t w, h; int8_t x, y; uint16_t adv64; };",
       "struct FKern  { uint16_t a, b; int16_t k64; };",
       "struct FFont  { uint16_t count; uint8_t phases; const FGlyph *glyphs; const uint8_t *bits;",
       "                uint16_t kernCount; const FKern *kerns; uint8_t size; };", ""]


def dump(name, ctype, data, per=32):
    out.append(f"static const {ctype} {name}[] = {{")
    for i in range(0, len(data), per):
        out.append("  " + ",".join(str(b) for b in data[i:i + per]) + ",")
    if not data:
        out.append("  0,")
    out.append("};")


for fi, (name, fam, wt, size, chars) in enumerate(FONTS):
    adv, kern = metrics[fi]["adv"], metrics[fi]["kern"]
    bits, table = bytearray(), []
    pad = size // 2
    for (f2, c, ph, x, yy) in cells:
        if f2 != fi:
            continue
        box = (x - pad, yy - size // 3, x + size * 2 - pad, yy - size // 3 + int(size * 1.7))
        im = atlas.crop(box)
        bb = im.point(lambda v: 255 if v > 0 else 0).getbbox()
        if c == " " or not bb:
            table.append((ord(c), ph, 0, 0, 0, 0, 0, round(adv[c] * 64)))
            continue
        g = im.crop(bb)
        gx, gy = box[0] + bb[0] - x, box[1] + bb[1] - yy
        table.append((ord(c), ph, len(bits), g.width, g.height, gx, gy, round(adv[c] * 64)))
        bits += g.tobytes()
    table.sort(key=lambda t: (t[0], t[1]))
    lo = name.lower()
    dump(lo + "_bits", "uint8_t", bits)
    out.append(f"static const FGlyph {lo}_glyphs[] = {{")
    for g in table:
        out.append("  {%d,%d,%d,%d,%d,%d,%d}," % ((g[0],) + g[2:]))   # the phase is the place in the list
    out.append("};")
    ks = sorted((ord(a), ord(b), round(k * 64)) for a, b, k in kern if round(k * 64))
    out.append(f"static const FKern {lo}_kerns[] = {{")
    out.extend("  {%d,%d,%d}," % k for k in ks)
    if not ks:
        out.append("  {0,0,0},")
    out.append("};")
    out.append(f"static const FFont {name} = {{ {len(table) // phases(size)}, {phases(size)}, {lo}_glyphs, {lo}_bits, {len(ks)}, {lo}_kerns, {size} }};")
    out.append("")
print("\n".join(out))
