#!/usr/bin/env python3
"""Make Content.h and ContentData.h from content/lines.txt and content/quotes.txt, and Life.h from
content/life_expectancy.csv and content/lunar_new_year.csv.

    python3 tools/make_content.py "Oswald[wght].ttf"

Every line is measured with the same font JogDeck uses and broken into screen
lines here, so the board only draws. A line that does not fit is an error:
the script names it and stops (shorten it, or split it in two).
Needs Pillow with libraqm (pip install pillow) and the Oswald font
(https://fonts.google.com/specimen/Oswald)."""
import os, re, sys
from PIL import ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)

# The groups, in the order the firmware knows them (Content.h: enum).
# label: what the TODAY'S WORDS screen shows under the line ('' = the author)
WORDS = [('home', 'ABOUT HOME'), ('you', 'LOOK AFTER YOU'), ('hard', 'FOR A HARD DAY'),
         ('journey', 'THE JOURNEY'), ('kind', 'KINDNESS'), ('courage', 'COURAGE'),
         ('evening', 'TONIGHT'), ('quote', '')]
# other groups: font (size, weight), letter-spacing, the widest it may be (px)
SHORT = [('morning_q', 20, 600, .3, 250), ('morning_a', 20, 600, .3, 238),
         ('evening_q', 22, 600, .3, 276), ('evening_good', 22, 600, .3, 228),
         ('evening_okay', 22, 600, .3, 228), ('evening_low', 22, 600, .3, 228),
         ('card_summers', 12, 500, 1, 200), ('card_weekends', 12, 500, 1, 160),
         ('card_newyears', 12, 500, 1, 200), ('card_visits', 12, 500, 1, 185),
         ('seen_summers', 12, 500, 1, 200), ('seen_weekends', 12, 500, 1, 160),
         ('seen_newyears', 12, 500, 1, 200),
         ('wish_day', 12, 500, 1, 270), ('wish_week', 12, 500, 1, 270),
         ('wish_birthday', 12, 500, 1, 270), ('wish_newyear', 12, 500, 1, 270)]
TAGS = ['night', 'late', 'morning', 'weekend', 'monday', 'friday', 'desk', 'afterlow', 'visits',
        'left', 'christmas', 'newyear', 'lunar', 'mothers', 'fathers', 'birthday',
        'summer', 'winter', 'spring', 'autumn', 'help']
WRAP = 262                     # the words screen's text width
OWN_MAX_LINES = 3              # our own lines: one page of the long layout at most
QUOTE_MAX_LINES = 6            # quotes: two pages

_fc = {}
def font(size, wght):
    if (size, wght) not in _fc:
        f = ImageFont.truetype(FONT, size)
        f.set_variation_by_axes([wght])
        _fc[(size, wght)] = f
    return _fc[(size, wght)]

def width(s, size, wght, ls):
    f = font(size, wght)
    if not ls: return f.getlength(s)
    return sum(f.getlength(c) for c in s) + ls * (len(s) - 1)

def wrap(text, size):
    lines, cur = [], ''
    for w in text.split():
        t = (cur + ' ' + w).strip()
        if width(t, size, 500, .3) <= WRAP: cur = t
        else:
            if not cur: raise ValueError('a word wider than the screen')
            lines.append(cur); cur = w
    lines.append(cur)
    return lines

def layout(text, max_lines):
    """0: one line at 26 px; 1: one or two lines at 18 px; 2: lines at 14 px, 3 to a page."""
    if width(text, 26, 500, .3) <= WRAP: return 0, [text]
    l = wrap(text, 18)
    if len(l) <= 2: return 1, l
    l = wrap(text, 14)
    if len(l) > max_lines: return None, l
    return 2, l

def clean(s):
    s = s.strip().upper()
    s = s.replace('’', "'").replace('‘', "'").replace('“', '"').replace('”', '"')
    return s

def cstr(s):
    out = ''
    for ch in s:
        if ch == '"': out += '\\"'
        elif ch == '\\': out += '\\\\'
        elif ch == '\n': out += '\\n'
        elif ord(ch) < 128: out += ch
        else: out += ''.join('\\x%02X' % b for b in ch.encode()) + '""'
    return '"' + out + '"'

def read_groups(path):
    groups, cur = {}, None
    for n, raw in enumerate(open(path, encoding='utf-8'), 1):
        line = raw.strip()
        if not line or line.startswith('# ') or line == '#': continue
        if line.startswith('## '):
            cur = line[3:].strip(); groups.setdefault(cur, []); continue
        if cur is None: sys.exit('%s:%d: a line before the first "## group"' % (path, n))
        tags = []
        while line.startswith('@'):
            t, _, line = line[1:].partition(' ')
            if t not in TAGS: sys.exit('%s:%d: unknown tag @%s (known: %s)' % (path, n, t, ', '.join(TAGS)))
            tags.append(t); line = line.strip()
        groups[cur].append((n, tags, line, None))
    return groups

def read_quotes(path):
    out = []
    for n, raw in enumerate(open(path, encoding='utf-8'), 1):
        line = raw.strip()
        if not line or line.startswith('#'): continue
        tags = []
        while line.startswith('@'):
            t, _, line = line[1:].partition(' ')
            if t not in TAGS: sys.exit('%s:%d: unknown tag @%s' % (path, n, t))
            tags.append(t); line = line.strip()
        parts = [p.strip() for p in line.split('|')]
        if len(parts) < 3: sys.exit('%s:%d: a quote needs "text | Author | where it is from"' % (path, n))
        out.append((n, tags, parts[0], parts[1]))
    return out

def main():
    global FONT
    FONT = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, 'tools', 'Oswald[wght].ttf')
    groups = read_groups(os.path.join(ROOT, 'content', 'lines.txt'))
    groups['quote'] = read_quotes(os.path.join(ROOT, 'content', 'quotes.txt'))
    order = [g for g, _ in WORDS] + [g[0] for g in SHORT]
    for g in groups:
        if g not in order: sys.exit('content/lines.txt: unknown group "## %s"' % g)
    errors, rows, starts, who = [], [], [], []
    seen = {}
    for gi, g in enumerate(order):
        starts.append(len(rows))
        spec = next((s for s in SHORT if s[0] == g), None)
        for n, tags, text, author in groups.get(g, []):
            t = clean(text)
            key = re.sub(r'[^A-Z0-9]', '', t)
            spec = next((s for s in SHORT if s[0] == g), None)
            if key in seen and not spec: errors.append('line %d (%s) repeats line %d' % (n, g, seen[key]))
            seen[key] = n
            if spec:
                _, size, wght, ls, maxw = spec
                w = width(t, size, wght, ls)
                if w > maxw + .5: errors.append('%s line %d is %d px, at most %d: %s' % (g, n, w, maxw, t))
                rows.append((t, tags, gi, 0, 0)); continue
            lay, lines = layout(t, QUOTE_MAX_LINES if g == 'quote' else OWN_MAX_LINES)
            if lay is None:
                errors.append('%s line %d needs %d lines (at most %d): %s' %
                              (g, n, len(lines), QUOTE_MAX_LINES if g == 'quote' else OWN_MAX_LINES, t))
                continue
            wi = 0
            if author:
                a = '— ' + clean(author)
                if a not in who: who.append(a)
                wi = who.index(a) + 1
            rows.append(('\n'.join(lines), tags, gi, lay, wi))
    starts.append(len(rows))
    if errors:
        sys.exit('\n'.join(errors))
    o = ['// Made by tools/make_content.py from content/lines.txt and content/quotes.txt.',
         '// Do not edit here: change the text files and run the script again (see CONTENT.md).',
         '#pragma once', '#include <stdint.h>', '']
    o.append('enum LineGroup {')
    for g in order: o.append('  G_%s,' % g.upper())
    o.append('  G_COUNT\n};')
    o.append('#define G_WORDS_LAST G_QUOTE   // the groups up to here are shown on TODAY\'S WORDS')
    o.append('enum LineTag {')
    for i, t in enumerate(TAGS): o.append('  T_%s = 1UL << %d,' % (t.upper(), i))
    o.append('};')
    o.append('struct MLine { const char *text; uint32_t tags; uint8_t group, layout, who; };')
    o.append('// layout: 0 one line at 26 px, 1 one or two lines at 18 px, 2 lines at 14 px, three to a page')
    open(os.path.join(ROOT, 'Content.h'), 'w').write('\n'.join(o) + '\n')
    o = ['// Made by tools/make_content.py: the lines themselves (only Lines.cpp includes this).',
         '// Do not edit here: change content/lines.txt and content/quotes.txt (see CONTENT.md).',
         '#pragma once', '#include "Content.h"', '']
    o.append('static const char *const GROUP_LABEL[] = {' + ', '.join(cstr(l) for _, l in WORDS) + '};')
    o.append('static const char *const WHO[] = {"", ' + ', '.join(cstr(a) for a in who) + '};')
    o.append('static const uint16_t GROUP_START[G_COUNT + 1] = {' + ', '.join(map(str, starts)) + '};')
    o.append('#define LINE_COUNT %d' % len(rows))
    o.append('static const MLine LINES[LINE_COUNT] = {')
    for t, tags, gi, lay, wi in rows:
        tg = ' | '.join('T_' + x.upper() for x in tags) or '0'
        o.append('  {%s, %s, %d, %d, %d},' % (cstr(t), tg, gi, lay, wi))
    o.append('};')
    open(os.path.join(ROOT, 'ContentData.h'), 'w').write('\n'.join(o) + '\n')
    life()
    counts = ', '.join('%s %d' % (g, starts[i + 1] - starts[i]) for i, g in enumerate(order))
    print('%d lines: %s' % (len(rows), counts), file=sys.stderr)

WEEKDAYS = ['mon', 'tue', 'wed', 'thu', 'fri', 'sat', 'sun']

def rule(text, where):
    """'nth 5 2 sun' -> DayRule {kind, month, n, weekday (Monday 0)}"""
    w = text.split()
    try:
        if w == ['-']: return '{DR_NONE, 0, 0, 0}'
        if w == ['france']: return '{DR_FRANCE, 5, 0, 6}'
        if w[0] == 'nth': return '{DR_NTH, %d, %d, %d}' % (int(w[1]), int(w[2]), WEEKDAYS.index(w[3]))
        if w[0] == 'last': return '{DR_NTH, %d, -1, %d}' % (int(w[1]), WEEKDAYS.index(w[2]))
        if w[0] == 'fixed': return '{DR_FIXED, %d, %d, 0}' % (int(w[1]), int(w[2]))
        if w[0] == 'easter': return '{DR_EASTER, 0, %d, 0}' % int(w[1])
    except (ValueError, IndexError): pass
    sys.exit('%s: cannot read the day "%s"' % (where, text))

def life():
    path = os.path.join(ROOT, 'content', 'life_expectancy.csv')
    rows, world = [], -1
    for n, raw in enumerate(open(path, encoding='utf-8'), 1):
        line = raw.strip()
        if not line or line.startswith('#') or line.startswith('name,'): continue
        f = [x.strip() for x in line.split(',')]
        if len(f) != 8: sys.exit('%s:%d: needs 8 columns' % (path, n))
        name, iso, fe, ma, xmas, lunar, mo, fa = f
        if iso == 'WLD': world = len(rows)
        rows.append('  {%s, %.1ff, %.1ff, %d, %d, %s, %s},' % (cstr(name), float(fe), float(ma), int(xmas), int(lunar),
                                                         rule(mo, '%s:%d' % (path, n)), rule(fa, '%s:%d' % (path, n))))
    if world < 0: sys.exit(path + ': needs the WLD row (the default)')
    lunar = []
    for raw in open(os.path.join(ROOT, 'content', 'lunar_new_year.csv'), encoding='utf-8'):
        m = re.match(r'(\d{4})-(\d\d)-(\d\d)$', raw.strip())
        if m: lunar.append('{%d, %d, %d}' % tuple(int(x) for x in m.groups()))
    o = ['// Made by tools/make_content.py from content/life_expectancy.csv and content/lunar_new_year.csv.',
         '// Do not edit here: change the files and run the script again (see CONTENT.md).',
         '#pragma once', '#include <stdint.h>', '',
         'enum { DR_NONE, DR_NTH, DR_FIXED, DR_EASTER, DR_FRANCE };',
         '// NTH: the n-th weekday (Monday 0) of the month, n -1 the last; FIXED: month and day (n);',
         '// EASTER: n days after Easter Sunday; FRANCE: the last Sunday of May, a week later if that is Pentecost',
         'struct DayRule { uint8_t kind, month; int8_t n; uint8_t wd; };',
         'struct LifeRow { const char *name; float female, male; uint8_t christmas, lunar; DayRule mothers, fathers; };',
         '#define LIFE_SOURCE "World Bank WDI 2024 (UN World Population Prospects), CC BY 4.0"',
         '#define LIFE_COUNT %d' % len(rows), '#define LIFE_WORLD %d' % world,
         'static const LifeRow LIFE[LIFE_COUNT] = {'] + rows + ['};',
         'struct YMD { uint16_t y; uint8_t m, d; };',
         '#define LUNAR_COUNT %d' % len(lunar),
         'static const YMD LUNAR[LUNAR_COUNT] = {' + ', '.join(lunar) + '};']
    open(os.path.join(ROOT, 'Life.h'), 'w').write('\n'.join(o) + '\n')
    print('%d countries, %d lunar new years' % (len(rows), len(lunar)), file=sys.stderr)

if __name__ == '__main__':
    main()
