#!/usr/bin/env python3
"""Compare the preview's screens with the design (art/design/*.png, already 1x).

    python3 -I tools/compare.py PREVIEW_DIR [OUT_DIR]

Both are reduced to RGB565 first (the screen cannot show more). Prints how many pixels
differ and by how much, and writes OUT_DIR/cmp_<name>.png: design | ours | difference, 3x.
"""
import os, sys
from PIL import Image

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DESIGN = os.path.join(HERE, 'art', 'design')


def q565(im):
    px = []
    for r, g, b in im.getdata():
        r, g, b = r >> 3 << 3, g >> 2 << 2, b >> 3 << 3
        px.append((r | r >> 5, g | g >> 6, b | b >> 5))
    o = Image.new('RGB', im.size); o.putdata(px)
    return o


def main():
    src = sys.argv[1]
    out = sys.argv[2] if len(sys.argv) > 2 else src
    total = 0
    for f in sorted(os.listdir(DESIGN)):
        name = f[:-4]
        p = os.path.join(src, name + '.ppm')
        if not os.path.exists(p):
            continue
        d = q565(Image.open(os.path.join(DESIGN, f)).convert('RGB'))
        o = Image.open(p).convert('RGB')
        if d.size != o.size:
            d = d.crop((0, 0) + o.size)
        dd, oo = d.load(), o.load()
        diff = Image.new('RGB', o.size)
        df = diff.load()
        n = big = 0
        for y in range(o.height):
            for x in range(o.width):
                a, b = dd[x, y], oo[x, y]
                m = max(abs(a[i] - b[i]) for i in range(3))
                if m > 8:
                    n += 1
                    if m > 48: big += 1
                    df[x, y] = (255, 0, 0) if m > 48 else (255, 200, 0)
        total += big
        print('%-18s differ %5d  (big %5d)' % (name, n, big))
        s = 3
        sheet = Image.new('RGB', (o.width * s, o.height * s * 3 + 8), (60, 60, 60))
        sheet.paste(d.resize((o.width * s, o.height * s), Image.NEAREST), (0, 0))
        sheet.paste(o.resize((o.width * s, o.height * s), Image.NEAREST), (0, o.height * s + 4))
        sheet.paste(diff.resize((o.width * s, o.height * s), Image.NEAREST), (0, o.height * s * 2 + 8))
        sheet.save(os.path.join(out, 'cmp_%s.png' % name))
    print('total big differences', total)


main()
