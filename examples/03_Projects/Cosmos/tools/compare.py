# Compare the preview's screens (tools/preview.cpp) with the design's PNGs.
#   python3 compare.py <preview out folder> <design screens folder> <sheet.png> [name ...]
# Writes a sheet: design | this firmware | difference, 3x, one row per screen,
# and prints how many pixels differ noticeably.
import glob, os, sys
from PIL import Image, ImageChops, ImageDraw

out, design, sheet = sys.argv[1:4]
only = sys.argv[4:]
names = sorted(os.path.basename(p)[:-4] for p in glob.glob(os.path.join(design, "*.png")))
if only:
    names = [n for n in names if any(n.startswith(o) for o in only)]
S = 3
rows = []
for n in names:
    p = os.path.join(out, n + ".ppm")
    if not os.path.exists(p):
        continue
    a = Image.open(os.path.join(design, n + ".png")).convert("RGB")
    b = Image.open(p).convert("RGB")
    d = ImageChops.difference(a, b).convert("L")
    bad = sum(1 for v in d.get_flattened_data() if v > 48)
    print(f"{n:42s} {bad:5d} px differ")
    rows.append((n, a, b, d.point(lambda v: 255 if v > 48 else v * 2).convert("RGB")))
W = 284 * S
im = Image.new("RGB", (W * 3 + 20, len(rows) * (76 * S + 16)), (40, 40, 40))
dr = ImageDraw.Draw(im)
for i, (n, a, b, d) in enumerate(rows):
    y = i * (76 * S + 16)
    dr.text((4, y + 2), n, fill=(255, 255, 0))
    for j, x in enumerate((a, b, d)):
        im.paste(x.resize((W, 76 * S), Image.NEAREST), (j * (W + 10), y + 14))
im.save(sheet)
