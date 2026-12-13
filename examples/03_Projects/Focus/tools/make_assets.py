#!/usr/bin/env python3
"""Builds ../assets.h for Focus from the "Tide" design.

    python3 make_assets.py            (needs Pillow)

Inputs, all in this folder:
  glyphs.json        every glyph of the two design fonts, as the design page
                     draws them: Big Shoulders Display ExtraBold at 79 px
                     (digits 64 px tall) and Space Grotesk Bold at 12 px.
                     Both fonts are under the SIL Open Font License.
                     Each glyph: advance, offset from the pen and baseline,
                     size, and 16 levels of coverage.
  design/label-*.png the design's fixed labels, as drawn by the design page
                     (alpha masks, 14 px tall)
  design/screens/    the design's screens, to compare with (tools/preview.cpp)

Everything else on the screen (the colour block, its edge, the bars, the
chevrons, the battery) is drawn in code, as the design page draws it.
"""
import json
import os

from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, '..', 'assets.h')

# file name -> the text it shows
LABELS = {
    'focus': 'FOCUS', 'break': 'BREAK', 'long': 'LONG', 'last-min': 'LAST MIN',
    'paused': 'PAUSED', 'done': 'DONE', 'today': 'TODAY', 'set': 'SET',
    'press': 'PRESS', 'press-to': 'PRESS TO', 'start': 'START',
    'next-break': '\\x7f BREAK', 'next-focus': '\\x7f FOCUS', 'over': 'OVER',
    'since': 'SINCE', 'power-on': 'POWER ON', 'low': 'LOW', 'battery': 'BATTERY',
    'plug-in': 'PLUG IN', 'charging': 'CHARGING', 'focus-on': 'FOCUS ON',
    'usb-c': 'USB-C', 'to-stay': 'TO STAY',
}


def where(mask):
    """Left edge of a label right-aligned to x, so its ink ends on x - 1."""
    w, h = mask.size
    a = mask.load()
    last = max(i for i in range(w) for j in range(h) if a[i, j] > 40)
    return -1 - last


def pack4(levels):
    """16-level values, two to a byte, high nibble first."""
    if len(levels) % 2:
        levels = levels + [0]
    return bytes((levels[i] << 4) | levels[i + 1] for i in range(0, len(levels), 2))


def font(name, glyphs, bits):
    rows = []
    for code in range(32, 128):
        ch = '›' if code == 127 else chr(code)
        g = glyphs.get(ch)
        if not g:
            rows.append('  {0, 0, 0, 0, 0, 0},')
            continue
        levels = [int(c, 16) for c in g['a']]
        off = len(bits)
        bits.extend(pack4(levels))
        adv16 = round(g['adv'] * 16)
        rows.append('  {%d, %d, %d, %d, %d, %d},   // %s' % (
            adv16, g['xo'], g['yo'], g['w'], g['h'], off, repr(ch)))
    return 'static const FocusGlyph %s[96] = {\n%s\n};\n' % (name, '\n'.join(rows))


def array(name, data):
    lines = []
    for i in range(0, len(data), 24):
        lines.append('  ' + ','.join('0x%02x' % b for b in data[i:i + 24]) + ',')
    return 'static const uint8_t %s[%d] PROGMEM = {\n%s\n};\n' % (name, len(data), '\n'.join(lines))


def main():
    g = json.load(open(os.path.join(HERE, 'glyphs.json')))
    out = ['// assets.h - made by tools/make_assets.py from the "Tide" design. Do not edit.',
           '//',
           '// Fonts: Big Shoulders Display ExtraBold (79 px, digits 64 px tall) and',
           '// Space Grotesk Bold (12 px), both SIL Open Font License, drawn as 16-level',
           '// coverage masks. Glyph 127 is the "next" arrow.',
           '#pragma once',
           '#include <stdint.h>',
           '#ifndef PROGMEM',
           '#define PROGMEM',
           '#endif',
           '',
           'struct FocusGlyph { int16_t adv16; int8_t xo, yo; uint8_t w, h; uint32_t off; };',
           'struct FocusLabel { const char *text; int8_t rx; uint8_t w, h; uint32_t off; };   // rx: left edge when right-aligned to x',
           '',
           '#define BIG_SIZE   %d' % g['BIG']['size'],
           '#define BIG_ASCENT %d' % g['BIG']['ascent'],
           '#define BIG_COLON  %d' % g['BIG']['colon'],
           '// the width of each digit cell in the time, as the design lays it out',
           'static const uint8_t BIG_DIGIT_W[10] = {%s};' % ', '.join(str(g['GW'][str(d)]) for d in range(10)),
           '']
    bits = bytearray()
    out.append(font('BIG_GLYPHS', g['big'], bits))
    out.append(array('BIG_BITS', bits))
    bits = bytearray()
    out.append(font('SMALL_GLYPHS', g['small'], bits))
    out.append(array('SMALL_BITS', bits))

    bits = bytearray()
    rows = []
    for fname, text in LABELS.items():
        im = Image.open(os.path.join(HERE, 'design', 'label-%s.png' % fname)).convert('RGBA')
        w, h = im.size
        levels = [round(a / 17) for (_, _, _, a) in im.getdata()]
        off = len(bits)
        bits.extend(pack4(levels))
        rx = where(im.getchannel('A'))
        rows.append('  {"%s", %d, %d, %d, %d},' % (text, rx, w, h, off))
    out.append('static const FocusLabel LABELS[%d] = {\n%s\n};' % (len(rows), '\n'.join(rows)))
    out.append(array('LABEL_BITS', bits))
    open(OUT, 'w').write('\n'.join(out) + '\n')
    print('wrote', os.path.normpath(OUT), os.path.getsize(OUT), 'bytes')


if __name__ == '__main__':
    main()
