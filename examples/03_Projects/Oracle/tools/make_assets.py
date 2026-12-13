#!/usr/bin/env python3
"""Turn the Oracle design assets (art/*.png, art/*.json) into assets.h and content.h.

    python3 -I tools/make_assets.py            (run from the Oracle folder)

Images become RGB565 arrays. Every image in the design has either full or no
alpha, so transparent pixels get one key colour (KEY) that no image uses.
The three Jersey 10 bitmap fonts become 1-bit atlases with the design's metrics.
"""
import json, os, sys
from PIL import Image

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ART = os.path.join(HERE, 'art')
KEY = 0xF81F

def c565(r, g, b):
    return ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)

def hex565(h):
    h = h.lstrip('#')
    return c565(int(h[0:2], 16), int(h[2:4], 16), int(h[4:6], 16))

IMAGES = ['shell_bg', 'shell_fg', 'shell_fg_tick', 'skin_decide', 'skin_tarot', 'skin_fortune',
          'skin_paper', 'skin_menu', 'skin_flash', 'lamp_on', 'lamp_red', 'arrow_up', 'arrow_down',
          'dot', 'sparkle_strip', 'icons_mode', 'card_back', 'stick', 'cylinder'] + \
         ['tarot_%02d' % i for i in range(22)]

def words(vals, per=16, fmt='0x%04X'):
    out = []
    for i in range(0, len(vals), per):
        out.append('  ' + ','.join(fmt % v for v in vals[i:i + per]) + ',')
    return '\n'.join(out)

def cstr(s):
    return '"' + s.replace('\\', '\\\\').replace('"', '\\"') + '"'

def main():
    meta = json.load(open(os.path.join(ART, 'font_metrics_and_palette.json')))
    content = json.load(open(os.path.join(ART, 'content.json')))
    out = ['// assets.h - made by tools/make_assets.py from the design (direction A). Do not edit.',
           '#pragma once', '#include <stdint.h>', '',
           'struct OImg { uint16_t w, h; bool opaque; const uint16_t *px; };',
           'struct OGlyph { uint16_t x; uint8_t w, ox, adv; };',
           'struct OFont { uint8_t h, capTop, capH; uint16_t stride; const uint8_t *bits; const OGlyph *g; };',
           '#define OKEY 0x%04X  // transparent pixel' % KEY, '']
    out.append('// Palette (already RGB565 in the design)')
    for k, v in meta['palette'].items():
        out.append('#define P_%s 0x%04X  // %s' % (k, hex565(v), v))
    out.append('')
    total = 0
    for name in IMAGES:
        im = Image.open(os.path.join(ART, name + '.png')).convert('RGBA')
        w, h = im.size
        px, opaque = [], True
        for r, g, b, a in im.getdata():
            if a < 128:
                px.append(KEY); opaque = False
            else:
                v = c565(r, g, b)
                if v == KEY: sys.exit('key colour used in ' + name)
                px.append(v)
        total += len(px) * 2
        out.append('static const uint16_t IMG_%s_px[%d] = {\n%s\n};' % (name, len(px), words(px)))
        out.append('static const OImg IMG_%s = {%d, %d, %s, IMG_%s_px};' % (name, w, h, 'true' if opaque else 'false', name))
    out.append('static const OImg *const TAROT_IMG[22] = {' + ','.join('&IMG_tarot_%02d' % i for i in range(22)) + '};')
    out.append('')
    for fk, f in meta['fonts'].items():
        im = Image.open(os.path.join(ART, 'font_%s.png' % fk)).convert('RGBA')
        w, h = im.size
        stride = (w + 7) // 8
        bits = [0] * (stride * h)
        for y in range(h):
            for x in range(w):
                if im.getpixel((x, y))[3] >= 128:
                    bits[y * stride + (x >> 3)] |= 0x80 >> (x & 7)
        total += len(bits)
        out.append('static const uint8_t FONT_%s_bits[%d] = {\n%s\n};' % (fk, len(bits), words(bits, 24, '0x%02X')))
        gl = []
        for c in range(32, 127):
            g = f['g'].get(chr(c), f['g'][' '])
            gl.append('{%d,%d,%d,%d}' % tuple(g))
        out.append('static const OGlyph FONT_%s_g[95] = {%s};' % (fk, ','.join(gl)))
        out.append('static const OFont FONT_%s = {%d, %d, %d, %d, FONT_%s_bits, FONT_%s_g};' %
                   (fk, f['h'], f['capTop'], f['capH'], stride, fk, fk))
    out.append('// %d bytes of pixels' % total)
    open(os.path.join(HERE, 'assets.h'), 'w').write('\n'.join(out) + '\n')

    c = ['// content.h - made by tools/make_assets.py from art/content.json. Do not edit.',
         '#pragma once', '#include <stdint.h>', '',
         'struct OSetDef { const char *name; uint8_t n; const char *items[12]; };',
         'struct OTarot { const char *name, *up, *rev; };',
         'struct OFortune { const char *label; uint8_t pct; int8_t lamps; uint16_t color; const char *lines[3]; };',
         '  // lamps: 0-3 lit, -1 = blink all, -2 = bottom one red', '']
    sets = content['sets']
    c.append('#define BUILTIN_SETS %d' % len(sets))
    c.append('static const OSetDef BUILTIN[BUILTIN_SETS] = {')
    for s in sets:
        c.append('  {%s, %d, {%s}},' % (cstr(s['name']), len(s['items']), ', '.join(cstr(i) for i in s['items'])))
    c.append('};')
    c.append('static const OTarot TAROT[22] = {')
    for t in content['tarot']:
        c.append('  {%s, %s, %s},' % (cstr(t['name']), cstr(t['up']), cstr(t['rev'])))
    c.append('};')
    c.append('static const OFortune FORTUNE[5] = {')
    for f in content['fortune']:
        lamps = {'blink': -1, 'red': -2}.get(f['lamps'], f['lamps'])
        c.append('  {%s, %d, %d, 0x%04X, {%s}},' % (cstr(f['label']), round(f['p'] * 100), lamps, hex565(f['color']),
                                                  ', '.join(cstr(l) for l in f['lines'])))
    c.append('};')
    open(os.path.join(HERE, 'content.h'), 'w').write('\n'.join(c) + '\n')
    print('assets.h, content.h written; %d bytes of pixels' % total)

main()
