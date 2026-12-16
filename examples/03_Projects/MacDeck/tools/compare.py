# Compare the host renders (tools/preview.cpp) with the design's screens.
#
#   python3 tools/compare.py <render dir> <design screens/1x dir> [sheet.png]
#
# Prints the mean difference per screen (0..255 per channel) and, with a third
# argument, writes a sheet: design above, render below, difference (x4) right.
import os, sys
from PIL import Image, ImageChops

rd, dd = sys.argv[1], sys.argv[2]
rows = []
for f in sorted(os.listdir(dd)):
    if not f.endswith(".png"):
        continue
    n = f[:-4]
    p = os.path.join(rd, n + ".ppm")
    if not os.path.exists(p):
        print(f"{n:24s} (no render)")
        continue
    a = Image.open(os.path.join(dd, f)).convert("RGB")
    b = Image.open(p).convert("RGB")
    d = ImageChops.difference(a, b)
    h = d.histogram()
    mean = sum(i * c for k in range(3) for i, c in enumerate(h[k * 256:(k + 1) * 256])) / (284 * 76 * 3)
    print(f"{n:24s} {mean:5.2f}")
    rows.append((n, a, b, d.point(lambda v: min(255, v * 4))))
if len(sys.argv) > 3 and rows:
    S = 2
    sheet = Image.new("RGB", (284 * 2 * S + 8, len(rows) * (152 * S + 10)), (60, 60, 60))
    for i, (n, a, b, d) in enumerate(rows):
        y = i * (152 * S + 10)
        sheet.paste(a.resize((284 * S, 76 * S), Image.NEAREST), (0, y))
        sheet.paste(b.resize((284 * S, 76 * S), Image.NEAREST), (0, y + 76 * S))
        sheet.paste(d.resize((284 * S, 76 * S), Image.NEAREST), (284 * S + 8, y + 38 * S))
    sheet.save(sys.argv[3])
