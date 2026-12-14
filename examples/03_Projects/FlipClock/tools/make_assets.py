#!/usr/bin/env python3
"""Make assets.h for FlipClock: the card digits and the small info-row font.

    python3 tools/make_assets.py [path/to/NotoSans-VariableFont_wdth,wght.ttf]

Font: Noto Sans (SIL Open Font License 1.1), variable weight and width.
Every glyph is drawn at 4x and box-filtered down, so the edges are anti-aliased.
Output: 8-bit alpha masks. The sketch builds the coloured cards from them at
start-up, in PSRAM.
"""
import os
import sys

from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
FONT = sys.argv[1] if len(sys.argv) > 1 else os.path.expanduser(
    '~/Library/Fonts/NotoSans-VariableFont_wdth,wght.ttf')
SS = 4                                    # supersampling

# card sizes: must match CARD_* in clock_ui.cpp
CARDS = [
    # name, card w, card h, digit height (px), weight, width axis
    ('S', 40, 56, 40, 760, 74),           # six cards: HH MM SS
    ('L', 60, 56, 42, 760, 88),           # four cards: HH MM
]
SMALL = ('F', 11.6, 640, 90)             # info row: size px, weight, width
SMALL_H = 13                              # line box height
SMALL_ASC = 10                            # baseline from the top of the box
MED = ('M', 17.0, 640, 92, 20, 15)        # menu: size px, weight, width, box height, baseline


def font(size, wght, wdth):
    f = ImageFont.truetype(FONT, size)
    f.set_variation_by_axes([wght, wdth])
    return f


def digit_masks(cw, ch, dh, wght, wdth):
    # find the font size whose '0' is dh pixels tall
    size = dh * 1.4
    for _ in range(6):
        f = font(size * SS, wght, wdth)
        b = f.getbbox('0')
        size *= dh * SS / (b[3] - b[1])
    f = font(size * SS, wght, wdth)
    ref = f.getbbox('0')
    out = []
    for d in '0123456789':
        im = Image.new('L', (cw * SS, ch * SS), 0)
        dr = ImageDraw.Draw(im)
        b = f.getbbox(d)
        gw = b[2] - b[0]
        x = (cw * SS - gw) / 2 - b[0]
        y = (ch * SS - (ref[3] - ref[1])) / 2 - ref[1]
        dr.text((x, y), d, font=f, fill=255)
        out.append(im.resize((cw, ch), Image.BOX))
    return out


def small_font(size, wght, wdth, box_h=None, base=None):
    global SMALL_H, SMALL_ASC
    keep = (SMALL_H, SMALL_ASC)
    if box_h:
        SMALL_H, SMALL_ASC = box_h, base
    try:
        return _small_font(size, wght, wdth)
    finally:
        SMALL_H, SMALL_ASC = keep


def _small_font(size, wght, wdth):
    f = font(size * SS, wght, wdth)
    asc = f.getmetrics()[0]
    glyphs = []
    for c in range(32, 127):
        ch = chr(c)
        adv = f.getlength(ch) / SS
        b = f.getbbox(ch)
        x0 = int(b[0] // SS) if ch != ' ' else 0
        x1 = int(-(-b[2] // SS)) + 1 if ch != ' ' else 0
        w = max(0, x1 - x0)
        if w:
            im = Image.new('L', (w * SS, SMALL_H * SS), 0)
            ImageDraw.Draw(im).text((-x0 * SS, SMALL_ASC * SS - asc), ch, font=f, fill=255)
            im = im.resize((w, SMALL_H), Image.BOX)
            data = list(im.getdata())
        else:
            data = []
        glyphs.append((x0, w, round(adv * 16), data))
    return glyphs


def c_bytes(data, indent='  '):
    lines = []
    for i in range(0, len(data), 24):
        lines.append(indent + ','.join(str(v) for v in data[i:i + 24]) + ',')
    return '\n'.join(lines)


def main():
    out = ['// Made by tools/make_assets.py - do not edit.',
           '// Glyphs from Noto Sans, SIL Open Font License 1.1 (see README.md).',
           '#pragma once', '#include <stdint.h>', '']
    for name, cw, ch, dh, wght, wdth in CARDS:
        masks = digit_masks(cw, ch, dh, wght, wdth)
        out.append(f'#define DIGIT_{name}_W {cw}')
        out.append(f'#define DIGIT_{name}_H {ch}')
        out.append(f'static const uint8_t DIGIT_{name}[10][{cw * ch}] = {{')
        for m in masks:
            out.append('  {')
            out.append(c_bytes(list(m.getdata()), '    '))
            out.append('  },')
        out.append('};')
        out.append('')
        prev = Image.new('L', (cw * 10, ch))
        for i, m in enumerate(masks):
            prev.paste(m, (i * cw, 0))
        prev.save(os.path.join(HERE, f'preview_digits_{name}.png'))

    name, size, wght, wdth = SMALL
    glyphs = small_font(size, wght, wdth)
    data, offs = [], []
    for x0, w, adv, d in glyphs:
        offs.append(len(data))
        data += d
    out.append(f'#define SMALL_H {SMALL_H}')
    out.append(f'#define SMALL_BASE {SMALL_ASC}')
    out.append('struct SmallGlyph { int8_t x0; uint8_t w; uint16_t adv16; uint16_t off; };')
    out.append('static const SmallGlyph SMALL_GLYPHS[95] = {')
    for (x0, w, adv, _), o in zip(glyphs, offs):
        out.append(f'  {{{x0},{w},{adv},{o}}},')
    out.append('};')
    out.append(f'static const uint8_t SMALL_DATA[{max(1, len(data))}] = {{')
    out.append(c_bytes(data))
    out.append('};')
    name, size, wght, wdth, bh, base = MED
    glyphs = small_font(size, wght, wdth, bh, base)
    data, offs = [], []
    for x0, w, adv, d in glyphs:
        offs.append(len(data))
        data += d
    out.append(f'#define MED_H {bh}')
    out.append(f'#define MED_BASE {base}')
    out.append('static const SmallGlyph MED_GLYPHS[95] = {')
    for (x0, w, adv, _), o in zip(glyphs, offs):
        out.append(f'  {{{x0},{w},{adv},{o}}},')
    out.append('};')
    out.append(f'static const uint8_t MED_DATA[{max(1, len(data))}] = {{')
    out.append(c_bytes(data))
    out.append('};')
    path = os.path.join(HERE, '..', 'assets.h')
    with open(path, 'w') as fh:
        fh.write('\n'.join(out) + '\n')
    print('wrote', os.path.normpath(path))


if __name__ == '__main__':
    main()
