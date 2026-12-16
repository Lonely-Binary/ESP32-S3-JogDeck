#!/usr/bin/env python3
"""Draw every screen with tools/preview.cpp and compare them with the design's PNGs.

    python3 tools/compare.py <design screens folder> [out folder]

Prints, per screen, how many pixels differ by more than one RGB565 step (9 of 255), and writes
out/<screen>.png plus out/compare.png (design above, ours below)."""
import os, random, subprocess, sys
from PIL import Image, ImageChops

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
design = sys.argv[1]
out = sys.argv[2] if len(sys.argv) > 2 else os.path.join(ROOT, 'out')
os.makedirs(out, exist_ok=True)

# the design's mood-map sample (render.py mood_map(), random.seed(7))
random.seed(7)
m = []
for d in range(365):
    if d < 349:
        r = random.random()
        c = 1 if r < .55 else 2 if r < .85 else 3
        if random.random() < .08: c = 0
    elif d == 349: c = 1
    else: c = 0
    m.append(c)
open(os.path.join(out, 'mood_sample.bin'), 'wb').write(bytes(m))

exe = os.path.join(out, 'preview')
subprocess.check_call(['c++', '-std=c++17', '-O2', '-Wall', os.path.join(HERE, 'preview.cpp'),
                       os.path.join(ROOT, 'Ui.cpp'), '-o', exe])
subprocess.check_call([exe, out + '/'])
rows, bad_total = [], 0
for f in sorted(os.listdir(out)):
    if not f.endswith('.ppm'): continue
    name = f[:-4]
    ours = Image.open(os.path.join(out, f)).convert('RGB')
    ours.save(os.path.join(out, name + '.png'))
    os.remove(os.path.join(out, f))
    p = os.path.join(design, name + '.png')
    if not os.path.exists(p): print('%-24s (no design screen)' % name); continue
    ref = Image.open(p).convert('RGB')
    if name == 'first_qr':   # the code is drawn by the library on the board
        for im in (ours, ref): im.paste((0, 0, 0), (208, 0, 284, 76))
    d = ImageChops.difference(ref, ours)
    bad = sum(1 for px in d.getdata() if max(px) > 9)
    bad_total += bad
    print('%-24s %5d px differ%s' % (name, bad, '' if not bad else '  ' + str(d.getbbox())))
    rows.append((ref, ours))
print('total', bad_total)
S = 2
sheet = Image.new('RGB', (284 * S * 2 + 12, len(rows[::2]) * (76 * S * 2 + 12)), (60, 60, 60))
for i, (ref, ours) in enumerate(rows):
    x = (i % 2) * (284 * S + 12); y = (i // 2) * (76 * S * 2 + 12)
    sheet.paste(ref.resize((284 * S, 76 * S), Image.NEAREST), (x, y))
    sheet.paste(ours.resize((284 * S, 76 * S), Image.NEAREST), (x, y + 76 * S))
sheet.save(os.path.join(out, 'compare.png'))
