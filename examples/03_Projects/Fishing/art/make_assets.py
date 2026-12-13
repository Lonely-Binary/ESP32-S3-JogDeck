#!/usr/bin/env python3
"""Builds ../assets.h for the Fishing game.

    python3 make_assets.py            (needs Pillow)

Inputs, all in this folder:
  design_3_near.png   the sky and hills, palettes (noon)
  design_1_bite.png   the darker "bite" palette
  design_5_card.png   the dimmed "catch card" palette, the Moon Carp card art
  design_2_jump.png   the Moon Carp jump art
  design_4_landed.png the Moon Carp hanging art

Everything else (the other seven fish, the dawn / dusk / night palettes, the
font) is drawn here in code, in the same style. preview_*.png are written next
to this script so the art can be checked without a board.
"""
import math
import os
import random
import struct

from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, '..', 'assets.h')
W, H = 284, 76
HORIZON = 29          # first water row

def load(name):
    return Image.open(os.path.join(HERE, name)).convert('RGB')

def hx(s):
    return tuple(int(s[i:i + 2], 16) for i in (0, 2, 4))

def rgb565(c):
    r, g, b = c
    return ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)

KEY = 0xF81F   # transparent in sprites

# ── Background slots ────────────────────────────────────────────────────────
# Every background pixel is one of these slots; a palette gives each a colour.
SLOTS = [
    # name        noon colour (from the design)
    ('sky0',   '298df6'), ('sky1', '4aa5f6'), ('sky2', '7bc2ff'), ('sky3', 'b4e2ff'),
    ('cloud',  'ffffff'), ('cloudsh', 'd5eaff'),
    ('hill0',  '5a997b'), ('hill1', '29794a'), ('hill2', '185d39'), ('shore', '000000'),
    ('wat0',   '7bd2ee'), ('wat1', '39b6d5'), ('wat2', '188dbd'), ('wat3', '106da4'),
    ('glint',  'eefaff'), ('glint2', 'bdf2ff'), ('dark', '085983'),
]
SLOT = {n: i for i, (n, _) in enumerate(SLOTS)}
NOON = {n: hx(c) for n, c in SLOTS}

# Palettes for the other times of day: same slots, new colours.
DAWN = {
    'sky0': hx('4a4a8b'), 'sky1': hx('7b6aa4'), 'sky2': hx('c58bac'), 'sky3': hx('f6b49c'),
    'cloud': hx('ffd5c5'), 'cloudsh': hx('e69c9c'),
    'hill0': hx('5a6a83'), 'hill1': hx('41526a'), 'hill2': hx('29394a'), 'shore': hx('101820'),
    'wat0': hx('b49cbd'), 'wat1': hx('8383ac'), 'wat2': hx('5a6a9c'), 'wat3': hx('41528b'),
    'glint': hx('ffe6d5'), 'glint2': hx('f6bdb4'), 'dark': hx('29315a'),
}
DUSK = {
    'sky0': hx('29316a'), 'sky1': hx('6a3c7b'), 'sky2': hx('d5605a'), 'sky3': hx('ffa441'),
    'cloud': hx('ffc583'), 'cloudsh': hx('de6a5a'),
    'hill0': hx('523c62'), 'hill1': hx('392c4a'), 'hill2': hx('201c31'), 'shore': hx('080810'),
    'wat0': hx('e6835a'), 'wat1': hx('a45a6a'), 'wat2': hx('6a3c62'), 'wat3': hx('3c2c52'),
    'glint': hx('fff2a4'), 'glint2': hx('ffbd6a'), 'dark': hx('29203c'),
}
NIGHT = {
    'sky0': hx('080c20'), 'sky1': hx('0c1431'), 'sky2': hx('141f45'), 'sky3': hx('1f2c5a'),
    'cloud': hx('4a5a83'), 'cloudsh': hx('31416a'),
    'hill0': hx('1c2c3c'), 'hill1': hx('121f2c'), 'hill2': hx('0a141c'), 'shore': hx('000000'),
    'wat0': hx('1f3460'), 'wat1': hx('17284f'), 'wat2': hx('101e40'), 'wat3': hx('0a1431'),
    'glint': hx('e6eeff'), 'glint2': hx('8ba4d5'), 'dark': hx('050a1c'),
}
TIMES = [('DAWN', DAWN), ('NOON', NOON), ('DUSK', DUSK), ('NIGHT', NIGHT)]

def mapping(src_img, dst_img):
    """For each noon colour, the colour the same pixels have in another frame."""
    from collections import Counter, defaultdict
    a, b = src_img.load(), dst_img.load()
    m = defaultdict(Counter)
    for y in range(H):
        for x in range(W):
            m[a[x, y]][b[x, y]] += 1
    return {k: v.most_common(1)[0][0] for k, v in m.items()}

def to_bite(c):
    # the design's bite frame: everything a little darker and less saturated
    r, g, b = c
    return (int(r * 0.80), int(g * 0.82), int(b * 0.88))

def to_dim(c):
    # the design's catch card: dark, blue
    r, g, b = c
    lum = 0.3 * r + 0.59 * g + 0.11 * b
    return (int(r * 0.30 + lum * 0.05), int(g * 0.38 + lum * 0.05), int(b * 0.52 + lum * 0.05 + 12))

# ── Sky and hills: taken from the design ────────────────────────────────────
near = load('design_3_near.png')
bite_img = load('design_1_bite.png')
card_img = load('design_5_card.png')
noon_rev = {v: k for k, v in NOON.items()}
sky_idx = []
for y in range(HORIZON):
    for x in range(W):
        c = near.getpixel((x, y))
        if c not in noon_rev:
            raise SystemExit('unexpected colour %s at %d,%d' % (c, x, y))
        sky_idx.append(SLOT[noon_rev[c]])

# Water: each row repeats a 4-pixel dither pattern of the four water slots.
water_pat = []
water_slots = {NOON[n]: n for n in ('wat0', 'wat1', 'wat2', 'wat3')}
for y in range(HORIZON, H):
    from collections import Counter
    cols = [Counter() for _ in range(4)]
    for x in range(W):
        c = near.getpixel((x, y))
        if c in water_slots and x < 120:
            cols[x % 4][water_slots[c]] += 1
    row = []
    for i in range(4):
        row.append(SLOT[cols[i].most_common(1)[0][0]] if cols[i] else SLOT['wat3'])
    water_pat.append(row)

# Check the noon -> bite and noon -> card maps the design uses, then use them
# for noon. For the other times the same idea is applied as a colour change.
m_bite = mapping(near, bite_img)
m_card = mapping(near, card_img)
BITE_NOON = {n: m_bite.get(c, to_bite(c)) for n, c in NOON.items()}
CARD_NOON = {n: m_card.get(c, to_dim(c)) for n, c in NOON.items()}
# a few slots are hidden under text in those frames; fix them by rule
for n in ('cloud', 'cloudsh', 'glint', 'glint2', 'sky2', 'hill1', 'wat0'):
    if sum(BITE_NOON[n]) > 600 or BITE_NOON[n] == hx('ffd608'):
        BITE_NOON[n] = to_bite(NOON[n])
for n in CARD_NOON:
    c = CARD_NOON[n]
    if c[0] > c[2] + 20 or sum(c) > 500:           # landed on the fish or text
        CARD_NOON[n] = to_dim(NOON[n])

palettes = []   # [time][mode] -> list of colours
for tname, pal in TIMES:
    normal = [pal[n] for n, _ in SLOTS]
    if pal is NOON:
        bite = [BITE_NOON[n] for n, _ in SLOTS]
        card = [CARD_NOON[n] for n, _ in SLOTS]
    else:
        bite = [to_bite(pal[n]) for n, _ in SLOTS]
        card = [to_dim(pal[n]) for n, _ in SLOTS]
    palettes.append((normal, bite, card))

# ── Fish ────────────────────────────────────────────────────────────────────
BAYER = [[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]

def lerp(a, b, t):
    return a + (b - a) * t

def mix(c1, c2, t):
    return tuple(int(lerp(c1[i], c2[i], t)) for i in range(3))

class Fish:
    def __init__(self, **k):
        self.__dict__.update(k)

SPECIES = [
    Fish(key='minnow', name='SILVER DACE', aspect=0.30, hump=0.45, tail='fork',
         back=hx('4a6d8b'), mid=hx('9cb4c5'), belly=hx('eef2f6'), outline=hx('182839'),
         fin=hx('8ba4b4'), pattern='stripe', pcol=hx('5a7d9c'), dorsal=0.25),
    Fish(key='perch', name='REED PERCH', aspect=0.36, hump=0.40, tail='fork',
         back=hx('4a6d29'), mid=hx('a4b441'), belly=hx('f6eeb4'), outline=hx('182810'),
         fin=hx('ee5a29'), pattern='bars', pcol=hx('31411c'), dorsal=0.45),
    Fish(key='bream', name='SUN BREAM', aspect=0.58, hump=0.45, tail='fork',
         back=hx('29615a'), mid=hx('62a48b'), belly=hx('ffa441'), outline=hx('102420'),
         fin=hx('41837b'), pattern='spots', pcol=hx('ffd508'), dorsal=0.40),
    Fish(key='trout', name='DAWN TROUT', aspect=0.30, hump=0.40, tail='square',
         back=hx('5a6d41'), mid=hx('b4b494'), belly=hx('f6f2e6'), outline=hx('202818'),
         fin=hx('8b8d62'), pattern='trout', pcol=hx('ee6a8b'), dorsal=0.30),
    Fish(key='catfish', name='MUD CATFISH', aspect=0.27, hump=0.25, tail='round',
         back=hx('4a3c29'), mid=hx('8b7352'), belly=hx('d5c5a4'), outline=hx('180c08'),
         fin=hx('62523c'), pattern='mottle', pcol=hx('31281c'), dorsal=0.30, whiskers=True),
    Fish(key='pike', name='NEEDLE PIKE', aspect=0.20, hump=0.50, tail='fork',
         back=hx('31522c'), mid=hx('7b9c52'), belly=hx('e6eec5'), outline=hx('101c0c'),
         fin=hx('9c8b41'), pattern='pikespots', pcol=hx('d5e69c'), dorsal=0.20, snout=True),
    Fish(key='carp', name='MOON CARP', aspect=0.36, hump=0.38, tail='fork',
         back=hx('ee7908'), mid=hx('ffae29'), belly=hx('fff2cd'), outline=hx('391400'),
         fin=hx('ff8d18'), pattern='scales', pcol=hx('cd5908'), dorsal=0.45),
    Fish(key='lantern', name='LANTERN KING', aspect=0.40, hump=0.30, tail='round',
         back=hx('201431'), mid=hx('41316a'), belly=hx('7b6aa4'), outline=hx('05040c'),
         fin=hx('31296a'), pattern='glow', pcol=hx('6af6ff'), dorsal=0.35, lantern=True),
]

def fish_shape(f, u, v, wag=0.0):
    """Which part of the fish is at (u, v): u 0 = nose ... 1 = tail tip,
    v -1 = top ... +1 = bottom, both in body heights. Returns a part name."""
    # tail swing
    if u > 0.62:
        v -= wag * (u - 0.62) * 2.2
    body_end = 0.80
    if u < 0 or u > 1:
        return None
    if u <= body_end:
        t = u / body_end
        # thick near the front, thin at the tail
        if t < f.hump:
            h = math.sin(t / f.hump * math.pi / 2) ** 0.75
        else:
            k = (t - f.hump) / (1 - f.hump)
            h = 1 - 0.78 * (k ** 1.35)
        if getattr(f, 'snout', False) and t < 0.18:
            h *= 0.75 + t
        top, bot = -h * 0.95, h * 1.05
        if top <= v <= bot:
            return 'body'
        # dorsal fin
        d0, d1 = 0.30, 0.30 + f.dorsal
        if d0 < t < d1 and v < top:
            k = (t - d0) / (d1 - d0)
            fh = 0.42 * math.sin(k * math.pi) ** 0.6 * (1.15 - k * 0.5)
            if v >= top - fh:
                return 'fin'
        # pectoral / anal fins under the body
        for a0, a1, fh in ((0.38, 0.52, 0.30), (0.62, 0.76, 0.26)):
            if a0 < t < a1 and v > bot:
                k = (t - a0) / (a1 - a0)
                if v <= bot + fh * math.sin(k * math.pi):
                    return 'fin'
        return None
    # tail fin
    k = (u - body_end) / (1 - body_end)
    stem = 0.22 + 0.10 * (1 - k)
    if f.tail == 'fork':
        spread = 0.25 + 0.95 * k
        notch = 0.55 * max(0, k - 0.35) / 0.65
        if abs(v) <= spread and abs(v) >= notch * 0.9 or abs(v) <= stem:
            return 'tail'
    elif f.tail == 'square':
        if abs(v) <= stem + 0.75 * min(1, k * 1.6):
            return 'tail'
    else:  # round
        r = 0.25 + 0.75 * math.sin(min(1, k * 1.2) * math.pi * 0.6)
        if abs(v) <= r * (1.1 - 0.4 * k ** 3):
            return 'tail'
    return None

def render_fish(f, length, angle=0.0, wag=0.0, bend=0.0, pad=2, detail=True):
    """Draws a fish facing right, `length` pixels long, turned `angle` radians
    (positive = nose up). Returns an RGBA image."""
    height = length * f.aspect
    size = int(length * 1.15 + pad * 2 + 4)
    img = Image.new('RGBA', (size, size), (0, 0, 0, 0))
    px = img.load()
    cx, cy = size / 2, size / 2
    ca, sa = math.cos(angle), math.sin(angle)
    parts = {}
    for y in range(size):
        for x in range(size):
            # screen -> fish: rotate back, nose on the right
            dx, dy = x + 0.5 - cx, y + 0.5 - cy
            lx = dx * ca - dy * sa
            ly = dx * sa + dy * ca
            u = 0.5 - lx / length                      # nose at +x
            v = ly / (height / 2)
            v -= bend * ((u - 0.45) ** 2) * 4
            p = fish_shape(f, u, v, wag)
            if p:
                parts[(x, y)] = (p, u, v)
    rnd = random.Random(f.key)
    spots = [(rnd.random(), rnd.uniform(-0.7, 0.5)) for _ in range(9)]
    for (x, y), (p, u, v) in parts.items():
        th = BAYER[y % 4][x % 4] / 16.0
        if p == 'body':
            # back -> mid -> belly, dithered
            t = (v + 1) / 2
            if t < 0.35:
                c = f.back if t < 0.35 * th + 0.05 else f.mid
                c = f.back if (0.35 - t) / 0.35 > th else f.mid
            elif t < 0.62:
                c = f.mid
            else:
                c = f.belly if (t - 0.62) / 0.25 > th else f.mid
            pat = f.pattern
            if pat == 'scales' and 0.12 < u < 0.78 and -0.75 < v < 0.35:
                if (x + y) % 2 == 0 and ((x // 2 + y) % 3 == 0):
                    c = f.pcol
            elif pat == 'bars' and v < 0.45:
                if int(u * 9) % 2 == 1 and 0.15 < u < 0.8:
                    c = f.pcol
            elif pat == 'stripe' and abs(v + 0.05) < 0.12 and u > 0.12:
                c = f.pcol
            elif pat == 'spots':
                if v < 0.4 and 0.15 < u < 0.75 and (x % 4 == 1) and (y % 4 == (x // 4) % 2 * 2):
                    c = f.pcol
            elif pat == 'trout':
                if abs(v - 0.05) < 0.16 and u > 0.1:
                    c = f.pcol
                elif v < -0.15 and (x * 7 + y * 13) % 11 == 0:
                    c = f.outline
            elif pat == 'mottle' and v < 0.3:
                if (x * 5 + y * 3 + (x * y) % 7) % 9 < 2:
                    c = f.pcol
            elif pat == 'pikespots' and v < 0.5 and u > 0.15:
                if (x + 2 * y) % 5 == 0 and y % 2 == 0:
                    c = f.pcol
            elif pat == 'glow':
                for su, sv in spots:
                    if (u - (0.12 + su * 0.66)) ** 2 * 40 + (v - sv * 0.8) ** 2 < 0.02:
                        c = f.pcol
            px[x, y] = c + (255,)
        else:
            base = f.fin
            # fin rays
            if detail and (x + y) % 3 == 0:
                base = mix(base, f.outline, 0.35)
            px[x, y] = base + (255,)
    # outline: transparent pixels next to the fish
    filled = set(parts)
    for y in range(size):
        for x in range(size):
            if (x, y) in filled:
                continue
            for ddx, ddy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                if (x + ddx, y + ddy) in filled:
                    px[x, y] = f.outline + (255,)
                    break
    # eye and gill
    def at(u, v):
        lx = (0.5 - u) * length
        ly = v * height / 2
        ly += bend * ((u - 0.45) ** 2) * 4 * height / 2
        x = cx + lx * ca + ly * sa
        y = cy - lx * sa + ly * ca
        return int(x), int(y)
    ex, ey = at(0.10, -0.22)
    if length >= 40:
        for dx2 in (0, 1):
            for dy2 in (0, 1):
                px[ex + dx2, ey + dy2] = (16, 8, 8, 255)
        px[ex, ey] = (255, 255, 255, 255)
        # gill: a short curve of the outline colour
        for i in range(-3, 4):
            gx, gy = at(0.22 - abs(i) * 0.008, i * 0.16)
            if px[gx, gy][3]:
                px[gx, gy] = mix(f.mid, f.outline, 0.6) + (255,)
    elif length >= 18:
        px[ex, ey] = (16, 8, 8, 255)
    if getattr(f, 'whiskers', False):
        n = max(2, int(length / 9))
        for i in range(n):
            for s in (-1, 1):
                wx, wy = at(0.02 - i * 0.012, 0.15 + s * 0.05 + i * 0.09)
                if 0 <= wx < size and 0 <= wy < size and not px[wx, wy][3]:
                    px[wx, wy] = f.outline + (255,)
    if getattr(f, 'lantern', False):
        # a stalk over the head ending in a glowing bulb
        n = max(3, int(length / 7))
        for i in range(n):
            sx, sy = at(0.12 - i * 0.025, -1.05 - i * 0.18 + (i * i) * 0.02)
            if 0 <= sx < size and 0 <= sy < size:
                px[sx, sy] = (90, 80, 140, 255)
        bx, by = at(0.12 - n * 0.025, -1.05 - n * 0.18 + n * n * 0.02)
        r = max(1, int(length / 30))
        for yy in range(-r - 2, r + 3):
            for xx in range(-r - 2, r + 3):
                d = math.hypot(xx, yy)
                X, Y = bx + xx, by + yy
                if not (0 <= X < size and 0 <= Y < size):
                    continue
                if d <= r:
                    px[X, Y] = (230, 255, 255, 255)
                elif d <= r + 1.5 and (X + Y) % 2 == 0 and not px[X, Y][3]:
                    px[X, Y] = (106, 246, 255, 255)
    return img.crop(img.getbbox())

def silhouette(img, col):
    out = img.copy()
    p = out.load()
    for y in range(out.height):
        for x in range(out.width):
            if p[x, y][3]:
                p[x, y] = col + (255,)
    return out

def extract(img, box):
    """Cut a fish out of a design frame: the warm pixels and whatever they enclose."""
    im = img.crop(box)
    w, h = im.size
    p = im.load()
    def fishy(c):
        return c[0] > c[2] + 40 or c in ((0x39, 0x14, 0), (0x10, 4, 0), (0, 0, 0))
    outside = set()
    stack = [(x, y) for x in range(w) for y in (0, h - 1)] + [(x, y) for y in range(h) for x in (0, w - 1)]
    while stack:
        x, y = stack.pop()
        if (x, y) in outside or not (0 <= x < w and 0 <= y < h) or fishy(p[x, y]):
            continue
        outside.add((x, y))
        stack += [(x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)]
    inside = {(x, y) for x in range(w) for y in range(h) if (x, y) not in outside}
    # keep the biggest piece (drop sparkles and stars)
    seen, best = set(), set()
    for s in inside:
        if s in seen:
            continue
        comp, st = set(), [s]
        while st:
            q = st.pop()
            if q in comp or q not in inside:
                continue
            comp.add(q)
            st += [(q[0] + 1, q[1]), (q[0] - 1, q[1]), (q[0], q[1] + 1), (q[0], q[1] - 1)]
        seen |= comp
        if len(comp) > len(best):
            best = comp
    out = Image.new('RGBA', (w, h), (0, 0, 0, 0))
    o = out.load()
    for x, y in best:
        o[x, y] = p[x, y] + (255,)
    return out.crop(out.getbbox())

# ── Sprites per species ─────────────────────────────────────────────────────
SWIM_LEN = (18, 30, 46, 64)      # far ... near
sprites = []                     # (name, image)
species_rows = []
jump_img = load('design_2_jump.png')
hang_img = load('design_4_landed.png')
for i, f in enumerate(SPECIES):
    row = {}
    for s, L in enumerate(SWIM_LEN):
        for fr in range(4):
            wag = math.sin(fr / 4 * 2 * math.pi) * 0.55
            im = render_fish(f, L, wag=wag, detail=L > 30)
            nm = 'f%d_swim%d_%d' % (i, s, fr)
            sprites.append((nm, im)); row.setdefault('swim', []).append(nm)
    if f.key == 'carp':
        card = extract(card_img, (8, 10, 130, 70))
        cp = card.load()
        for yy in range(card.height - 6, card.height):     # a star touches the tail
            for xx in range(0, 7):
                cp[xx, yy] = (0, 0, 0, 0)
        card = card.crop(card.getbbox())
        jump = extract(jump_img, (38, 4, 100, 48))
        hang = extract(hang_img, (128, 10, 160, 68))
    else:
        L = 104 if f.aspect < 0.5 else 92
        if f.aspect < 0.25:
            L = 112
        card = render_fish(f, L)
        jump = render_fish(f, 50, angle=0.55, bend=-0.25)
        hang = render_fish(f, 46, angle=math.pi / 2, wag=0.3)
    for nm, im in (('card', card), ('jump', jump), ('hang', hang)):
        sprites.append(('f%d_%s' % (i, nm), im)); row[nm] = 'f%d_%s' % (i, nm)
    sprites.append(('f%d_sil' % i, silhouette(card, (14, 30, 52))))
    row['sil'] = 'f%d_sil' % i
    species_rows.append(row)

# ── Font: 5 x 7, drawn at any scale by the game ─────────────────────────────
FONT = {
    'A': ' ### #   ##   #######   ##   ##   #',
    'B': '#### #   ##   ##### #   ##   ##### ',
    'C': ' ### #   ##    #    #    #   # ### ',
    'D': '#### #   ##   ##   ##   ##   ##### ',
    'E': '######    #    #### #    #    #####',
    'F': '######    #    #### #    #    #    ',
    'G': ' ### #   ##    # ####   ##   # ####',
    'H': '#   ##   ##   #######   ##   ##   #',
    'I': '#####  #    #    #    #    #  #####',
    'J': '  ###   #    #    # #  # #  #  ##  ',
    'K': '#   ##  # # #  ##   # #  #  # #   #',
    'L': '#    #    #    #    #    #    #####',
    'M': '#   ### ### # ## # ##   ##   ##   #',
    'N': '#   ###  ## # ##  ###   ##   ##   #',
    'O': ' ### #   ##   ##   ##   ##   # ### ',
    'P': '#### #   ##   ##### #    #    #    ',
    'Q': ' ### #   ##   ##   ## # ##  #  ## #',
    'R': '#### #   ##   ##### # #  #  # #   #',
    'S': ' #####    #     ###     #    ##### ',
    'T': '#####  #    #    #    #    #    #  ',
    'U': '#   ##   ##   ##   ##   ##   # ### ',
    'V': '#   ##   ##   ##   ##   # # #   #  ',
    'W': '#   ##   ##   ## # ## # ### ###   #',
    'X': '#   ##   # # #   #   # # #   ##   #',
    'Y': '#   ##   # # #   #    #    #    #  ',
    'Z': '#####    #   #   #   #   #    #####',
    '0': ' ### #   ##  ### # ###  ##   # ### ',
    '1': '  #   ##    #    #    #    #   ### ',
    '2': ' ### #   #    #   #   #   #   #####',
    '3': '#####   #   #     #     ##   # ### ',
    '4': '   #   ##  # # #  # #####   #    # ',
    '5': '######    ####     #    ##   # ### ',
    '6': '  ##  #   #    #### #   ##   # ### ',
    '7': '#####    #   #   #   #    #    #   ',
    '8': ' ### #   ##   # ### #   ##   # ### ',
    '9': ' ### #   ##   # ####    #   #  ##  ',
    '.': '                          ##   ##  ',
    '!': '  #    #    #    #    #         #  ',
    '?': ' ### #   #    #   #   #         #  ',
    '-': '                ###                ',
    ':': '      ##   ##        ##   ##       ',
    '/': '    #    #   #   #   #   #    #    ',
    "'": '  #    #   #                       ',
    '+': '       #    #  #####  #    #       ',
    ' ': '                                   ',
}
# narrow glyphs: columns actually used
glyphs = []
order = sorted(FONT)
for ch in order:
    bits = FONT[ch]
    assert len(bits) == 35, ch
    rows = [sum(1 << (4 - c) for c in range(5) if bits[r * 5 + c] == '#') for r in range(7)]
    glyphs.append((ch, rows))

# ── Sounds: short noises the tone generator cannot make ─────────────────────
RATE = 16000
def wav(samples):
    data = struct.pack('<%dh' % len(samples), *samples)
    hdr = b'RIFF' + struct.pack('<I', 36 + len(data)) + b'WAVEfmt ' + struct.pack(
        '<IHHIIHH', 16, 1, 1, RATE, RATE * 2, 2, 16) + b'data' + struct.pack('<I', len(data))
    return hdr + data

def noise(ms, lowpass, env, vol=0.9, seed=1):
    rnd = random.Random(seed)
    n = int(RATE * ms / 1000)
    out, y = [], 0.0
    for i in range(n):
        t = i / n
        a = lowpass(t)
        y = y + a * (rnd.uniform(-1, 1) - y)
        out.append(int(max(-1, min(1, y * env(t) * vol * 2.2)) * 32000))
    return out

def sweep(ms, f0, f1, env, vol=0.8, noise_mix=0.0, seed=2):
    rnd = random.Random(seed)
    n = int(RATE * ms / 1000)
    ph, out = 0.0, []
    for i in range(n):
        t = i / n
        f = f0 * (f1 / f0) ** t
        ph += f / RATE
        s = math.sin(ph * 2 * math.pi) * (1 - noise_mix) + rnd.uniform(-1, 1) * noise_mix
        out.append(int(s * env(t) * vol * 32000))
    return out

SOUNDS = {
    'splash': noise(320, lambda t: 0.55 - 0.45 * t, lambda t: min(1, t * 30) * (1 - t) ** 1.6),
    'plop': [a + b for a, b in zip(
        sweep(140, 520, 180, lambda t: (1 - t) ** 2, 0.7),
        noise(140, lambda t: 0.3, lambda t: (1 - t) ** 3, 0.3, 3))],
    'whoosh': noise(260, lambda t: 0.08 + 0.35 * math.sin(t * math.pi), lambda t: math.sin(t * math.pi) ** 1.5, 0.8, 4),
    'snap': [a + b for a, b in zip(
        noise(220, lambda t: 0.9, lambda t: (1 - t) ** 4, 0.9, 5),
        sweep(220, 1400, 300, lambda t: (1 - t) ** 3, 0.4))],
    'click': noise(18, lambda t: 0.9, lambda t: (1 - t) ** 2, 0.6, 6),
    'drag': noise(90, lambda t: 0.6, lambda t: 0.6 + 0.4 * math.sin(t * 40), 0.35, 7),
}
for k in SOUNDS:
    SOUNDS[k] = [max(-32767, min(32767, s)) for s in SOUNDS[k]]

# ── Write assets.h ──────────────────────────────────────────────────────────
def img_to_565(im):
    im = im.convert('RGBA')
    out = []
    for y in range(im.height):
        for x in range(im.width):
            r, g, b, a = im.getpixel((x, y))
            v = KEY if a < 128 else rgb565((r, g, b))
            if v == KEY and a >= 128:
                v = KEY ^ 0x0020
            out.append(v)
    return out

def arr(name, ctype, vals, per=16, fmt='0x%04X'):
    lines = []
    for i in range(0, len(vals), per):
        lines.append('  ' + ', '.join(fmt % v for v in vals[i:i + per]) + ',')
    return 'static const %s %s[%d] = {\n%s\n};\n' % (ctype, name, len(vals), '\n'.join(lines))

o = []
o.append('// Generated by art/make_assets.py - do not edit by hand.\n#pragma once\n#include <stdint.h>\n')
o.append('#define SPRITE_KEY 0x%04X   // transparent\n' % KEY)
o.append('#define HORIZON %d\n' % HORIZON)
o.append('enum Slot {%s, SLOT_COUNT};\n' % ', '.join('S_' + n.upper() for n, _ in SLOTS))
o.append('struct Sprite { uint8_t w, h; const uint16_t *px; };\n')
o.append(arr('SKY_IDX', 'uint8_t', sky_idx, 32, '%d'))
o.append(arr('WATER_PAT', 'uint8_t', sum(water_pat, []), 4, '%d'))
pal_vals = []
for normal, bite, card in palettes:
    for p in (normal, bite, card):
        pal_vals += [rgb565(c) for c in p]
o.append('// [time 0..3: dawn noon dusk night][mode 0..2: normal bite card][slot]\n')
o.append(arr('PALETTES', 'uint16_t', pal_vals, len(SLOTS)))
o.append('static const char *const TIME_NAMES[4] = {%s};\n' % ', '.join('"%s"' % t for t, _ in TIMES))
for nm, im in sprites:
    o.append(arr('PX_' + nm, 'uint16_t', img_to_565(im), 24))
for i, row in enumerate(species_rows):
    pass
o.append('static const Sprite FISH_SWIM[%d][%d][4] = {\n' % (len(SPECIES), len(SWIM_LEN)))
for i, row in enumerate(species_rows):
    o.append('  {')
    for s in range(len(SWIM_LEN)):
        o.append('{' + ', '.join('{%d, %d, PX_%s}' % (dict(sprites)[n].width, dict(sprites)[n].height, n)
                                 for n in row['swim'][s * 4:s * 4 + 4]) + '},')
    o.append('},\n')
o.append('};\n')
for kind in ('card', 'jump', 'hang', 'sil'):
    o.append('static const Sprite FISH_%s[%d] = {%s};\n' % (kind.upper(), len(SPECIES), ', '.join(
        '{%d, %d, PX_%s}' % (dict(sprites)[r[kind]].width, dict(sprites)[r[kind]].height, r[kind]) for r in species_rows)))
o.append('static const char *const FISH_NAMES[%d] = {%s};\n' % (len(SPECIES), ', '.join('"%s"' % f.name for f in SPECIES)))
o.append('static const char FONT_CHARS[] = "%s";\n' % ''.join(c if c != '"' else '\\"' for c, _ in glyphs).replace("'", "\\'"))
o.append(arr('FONT_ROWS', 'uint8_t', sum((r for _, r in glyphs), []), 7, '0x%02X'))
for k, s in SOUNDS.items():
    b = wav(s)
    o.append(arr('WAV_' + k.upper(), 'uint8_t', list(b), 24, '0x%02X'))
open(OUT, 'w').write(''.join(o))
print('wrote', OUT, os.path.getsize(OUT) // 1024, 'KB')

# ── Previews ────────────────────────────────────────────────────────────────
sheet = Image.new('RGB', (900, 120 * len(SPECIES)), (40, 40, 48))
for i, row in enumerate(species_rows):
    x = 4
    d = dict(sprites)
    for nm in [row['card'], row['jump'], row['hang']] + row['swim'][12:16] + row['swim'][8:9] + row['swim'][4:5] + row['swim'][0:1]:
        im = d[nm]
        sheet.paste(im, (x, i * 120 + 4), im)
        x += im.width + 6
sheet.resize((sheet.width * 1, sheet.height * 1), Image.NEAREST).save(os.path.join(HERE, 'preview_fish.png'))
for ti, (tn, _) in enumerate(TIMES):
    for mi, mn in enumerate(('normal', 'bite', 'card')):
        if mi and ti != 1:
            continue
        pal = palettes[ti][mi]
        im = Image.new('RGB', (W, H))
        for y in range(H):
            for x in range(W):
                s = sky_idx[y * W + x] if y < HORIZON else water_pat[y - HORIZON][x % 4]
                im.putpixel((x, y), pal[s])
        im.resize((W * 3, H * 3), Image.NEAREST).save(os.path.join(HERE, 'preview_bg_%s_%s.png' % (tn.lower(), mn)))
