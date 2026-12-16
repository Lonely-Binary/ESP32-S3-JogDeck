#!/usr/bin/env python3
"""Make Assets.h: the small shapes Memento draws (faces, sun discs, the house),
as Pillow draws them in the design. Each is a mask (0..255); the firmware
paints it in the colour of the moment.

    python3 tools/make_assets.py > Assets.h        (pip install pillow)"""
from PIL import Image, ImageDraw

def mask(w, h, fn):
    im = Image.new('L', (w, h), 0)
    fn(ImageDraw.Draw(im))
    return im

def face(d, size, kind):
    """The design's face(): 2 px circle, 2 x 3 eyes, 2 px mouth."""
    x = y = 0
    col = 255
    d.ellipse([x, y, x + size - 1, y + size - 1], outline=col, width=2)
    e = round(size * .32); ey = round(size * .36)
    d.rectangle([x + e - 1, y + ey, x + e, y + ey + 2], fill=col)
    d.rectangle([x + size - e - 1, y + ey, x + size - e, y + ey + 2], fill=col)
    m0, m1 = round(size * .3), round(size * .7)
    if kind == 'good':
        d.arc([x + m0, y + round(size * .42), x + m1 - 1, y + round(size * .74)], 20, 160, fill=col, width=2)
    elif kind == 'okay':
        d.rectangle([x + m0, y + round(size * .64), x + m1 - 1, y + round(size * .64) + 1], fill=col)
    else:
        d.arc([x + m0, y + round(size * .6), x + m1 - 1, y + round(size * .9)], 200, 340, fill=col, width=2)

def house(d):
    x = y = 0
    for p in [((x, y + 7), (x + 7, y)), ((x + 7, y), (x + 14, y + 7)), ((x + 2, y + 6), (x + 2, y + 14)),
              ((x + 12, y + 6), (x + 12, y + 14)), ((x + 2, y + 14), (x + 12, y + 14)), ((x + 6, y + 14), (x + 6, y + 10)),
              ((x + 8, y + 14), (x + 8, y + 10)), ((x + 6, y + 10), (x + 8, y + 10))]:
        d.line(p, fill=255, width=1)

ITEMS = []
for kind in ('good', 'okay', 'low'):
    for s in (22, 36):
        ITEMS.append(('face_%s_%d' % (kind, s), mask(s, s, lambda d, s=s, k=kind: face(d, s, k))))
for r in (1, 2, 4, 6, 7):     # the sun's disc: ellipse [x-r, y-r, x+r, y+r]
    ITEMS.append(('disc_%d' % r, mask(2 * r + 1, 2 * r + 1, lambda d, r=r: d.ellipse([0, 0, 2 * r, 2 * r], fill=255))))
ITEMS.append(('ring_13', mask(13, 13, lambda d: d.ellipse([0, 0, 12, 12], outline=255, width=1))))
ITEMS.append(('house_15', mask(15, 15, house)))

out = ['// Made by tools/make_assets.py - do not edit by hand.',
       '// Masks (0..255) of the design\'s small shapes, drawn by Pillow as in the design.',
       '#pragma once', '#include <stdint.h>', '',
       'struct AMask { uint8_t w, h; const uint8_t *bits; };', '']
for name, im in ITEMS:
    b = im.tobytes()
    out.append('static const uint8_t %s_bits[] = {' % name)
    for i in range(0, len(b), 36):
        out.append('  ' + ','.join(str(v) for v in b[i:i + 36]) + ',')
    out.append('};')
    out.append('static const AMask A_%s = {%d, %d, %s_bits};' % (name.upper(), im.width, im.height, name))
print('\n'.join(out))
