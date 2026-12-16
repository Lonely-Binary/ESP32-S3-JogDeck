#!/usr/bin/env python3
"""Make Fonts.h: the Oswald letters Memento draws, cut out with Pillow.

    python3 tools/make_fonts.py "Oswald[wght].ttf" > Fonts.h

Needs Pillow 10 or newer with libraqm (the pip wheels have it: pip install pillow).
Oswald (SIL Open Font License 1.1): https://fonts.google.com/specimen/Oswald

Pillow draws each letter at a whole pixel, so one picture per letter is enough.
Each glyph is an 8-bit coverage map; (x, y) place it from the pen position and
the top of the capitals (the y the screens use for text)."""
import sys
from PIL import Image, ImageDraw, ImageFont, features

# name, pixel size, weight (100..700)
FONTS = [
    ('F12R', 12, 400), ('F12M', 12, 500), ('F13M', 13, 500), ('F14M', 14, 500),
    ('F16S', 16, 600), ('F18M', 18, 500), ('F20S', 20, 600), ('F22S', 22, 600),
    ('F24S', 24, 600), ('F26M', 26, 500), ('F26S', 26, 600), ('F34S', 34, 600),
    ('F40S', 40, 600),
]
# capitals, digits and signs (every text on the screen is in capitals)
CHARS = [chr(c) for c in range(32, 96)] + ['·', '—', '–', '›', '’', '‘',
                                            '“', '”', '…', 'é', 'É']
BIG = set('0123456789,.%:-HMDELOY ' + "'" + '!?')   # 34 / 40 px: numbers and a few words

def load(path, size, wght):
    f = ImageFont.truetype(path, size)
    f.set_variation_by_axes([wght])
    return f

def main():
    if not features.check('raqm'):
        sys.exit('Pillow without libraqm: pip install --upgrade pillow')
    path = sys.argv[1]
    out = ['// Made by tools/make_fonts.py - do not edit by hand.',
           '// Font: Oswald (SIL Open Font License 1.1), drawn by Pillow as in the design.',
           '// Each glyph: an 8-bit coverage map; x, y place it from the pen and the top of',
           '// the capitals. adv64 / kern k64 are in 1/64 px.',
           '#pragma once', '#include <stdint.h>', '',
           'struct FGlyph { uint16_t code; uint32_t at; uint8_t w, h; int8_t x, y; uint16_t adv64; };',
           'struct FKern  { uint16_t a, b; int16_t k64; };',
           'struct FFont  { uint16_t count; const FGlyph *glyphs; const uint8_t *bits;',
           '                uint16_t kernCount; const FKern *kerns; uint8_t size, cap; };', '']
    total = 0
    for name, size, wght in FONTS:
        f = load(path, size, wght)
        cap = -f.getbbox('H', anchor='ls')[1]
        chars = [c for c in CHARS if size < 30 or c in BIG]
        chars.sort(key=ord)
        bits, glyphs = [], []
        for c in chars:
            W, H = size * 3, size * 3
            ox, oy = size, size
            im = Image.new('L', (W, H), 0)
            ImageDraw.Draw(im).text((ox, oy + cap), c, font=f, fill=255, anchor='ls')
            bb = im.getbbox()
            adv = round(f.getlength(c) * 64)
            if not bb:
                glyphs.append((ord(c), len(bits), 0, 0, 0, 0, adv)); continue
            x0, y0, x1, y1 = bb
            g = im.crop(bb)
            at = len(bits)
            bits.extend(g.tobytes())
            glyphs.append((ord(c), at, x1 - x0, y1 - y0, x0 - ox, y0 - oy, adv))
        kerns = []
        for a in chars:
            for b in chars:
                if a == ' ' or b == ' ': continue
                k = f.getlength(a + b) - f.getlength(a) - f.getlength(b)
                k64 = round(k * 64)
                if k64: kerns.append((ord(a), ord(b), k64))
        lo = name.lower()
        out.append('static const uint8_t %s_bits[] = {' % lo)
        for i in range(0, len(bits), 32):
            out.append('  ' + ','.join(str(v) for v in bits[i:i + 32]) + ',')
        out.append('};')
        out.append('static const FGlyph %s_glyphs[] = {' % lo)
        for g in glyphs:
            out.append('  {%d, %d, %d, %d, %d, %d, %d},' % g)
        out.append('};')
        if kerns:
            out.append('static const FKern %s_kerns[] = {' % lo)
            for i in range(0, len(kerns), 6):
                out.append('  ' + ' '.join('{%d, %d, %d},' % k for k in kerns[i:i + 6]))
            out.append('};')
        out.append('static const FFont %s = {%d, %s_glyphs, %s_bits, %d, %s, %d, %d};' %
                   (name, len(glyphs), lo, lo, len(kerns), (lo + '_kerns') if kerns else 'nullptr', size, cap))
        out.append('')
        total += len(bits) + len(glyphs) * 12 + len(kerns) * 6
    print('\n'.join(out))
    print('fonts: %d bytes' % total, file=sys.stderr)

if __name__ == '__main__':
    main()
