#!/usr/bin/env python3
"""
Make assets.h for the Control sketch: the fonts and icons, as 4-bit alpha
bitmaps that ui.cpp blends onto the screen.

    python3 tools/make_assets.py <folder with ArchivoBlack and Inter> > assets.h

The font folder needs two files from Google Fonts (both SIL Open Font License):
    archivo.ttf|woff2   Archivo Black Regular (Latin)
    inter.ttf|woff2     Inter, the variable font (Latin); drawn at weight 600

Needs Pillow and fontTools. You only run this to change a font, a size or an
icon; assets.h is already made.
"""
import math
import sys
from pathlib import Path

from fontTools.ttLib import TTFont
from PIL import Image, ImageDraw, ImageFont

UPPER = "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
LOWER = "abcdefghijklmnopqrstuvwxyz"
DIGITS = "0123456789"

# name, file, pixel size, CSS line-height, characters
FONTS = [
    ("FontTitle", "archivo", 28, 32, " " + UPPER + DIGITS + "/+-"),
    ("FontBig",   "archivo", 44, 48, "+-−" + DIGITS),
    ("FontWord",  "archivo", 20, 24, " " + UPPER + "/"),
    ("FontSmall", "inter",   12, 14, " " + UPPER + LOWER + DIGITS + "·×/+-−%.:\"?_()!,'&@#="),
]

# name, size, stroke (in 32-unit icon space), SVG path data (viewBox 0 0 32 32)
ICON_PATHS = {
    "volume":   "M5 12h6l7-6v20l-7-6H5z M22 11c2 2 2 8 0 10M25 8c4 4 4 12 0 16",
    "media":    "M6 7v18l12-9z M21 7v18M27 7v18",
    "scroll":   "RECT 9 4 14 24 7 M16 9v6",
    "timeline": "M3 27h26 M4 22v5M10 24v3M22 24v3M28 22v5 M16 11v16 M11 4h10v4l-5 4l-5-4z",
    "slides":   "M4 6h24v16H4z M16 22v5M11 28h10 M14 10v8l6-4z",
    "plug":     "M12 4v7M20 4v7 M8 11h16v5c0 5-3 8-8 8c-5 0-8-3-8-8z M16 24v5",
    "unplug":   "M12 4v7M20 4v7 M8 11h16v5c0 5-3 8-8 8c-5 0-8-3-8-8z M16 24v5 M4 4l24 24",
    "battery":  "M3 10h22v12H3z M28 14v4 M7 14v4",
    "radio":    "M16 17v11 M12 13c2-2 6-2 8 0 M8 9c4-4 12-4 16 0 M4 5c6-6 18-6 24 0",
}
ICONS = [
    # name, path, pixel size, stroke width in the 32-unit space
    ("IconVolume", "volume", 32, 2.5), ("IconMedia", "media", 32, 2.5),
    ("IconScroll", "scroll", 32, 2.5), ("IconTimeline", "timeline", 32, 2.5),
    ("IconSlides", "slides", 32, 2.5),
    ("IconVolumeS", "volume", 20, 3), ("IconMediaS", "media", 20, 3),
    ("IconScrollS", "scroll", 20, 3), ("IconTimelineS", "timeline", 20, 3),
    ("IconSlidesS", "slides", 20, 3),
    ("IconPlug", "plug", 32, 2.5), ("IconUnplug", "unplug", 32, 2.5),
    ("IconBattery", "battery", 32, 2.5), ("IconRadio", "radio", 32, 2.5),
]
# the chevrons beside +1: 12 x 16, stroke 2, from the design
CHEVRONS = [("IconChevUp", "M2 7l4-4 4 4M2 13l4-4 4 4"),
            ("IconChevDown", "M2 3l4 4 4-4M2 9l4 4 4-4")]

SS = 8  # supersampling for icons


# ── fonts ────────────────────────────────────────────────────────────────────

def open_font(folder, stem):
    for ext in (".ttf", ".otf", ".woff2"):
        p = folder / (stem + ext)
        if p.exists():
            return p
    sys.exit(f"missing {stem}.ttf / .woff2 in {folder}")


def kerning(tt, chars):
    """Pair kerning from GPOS PairPos, in font units, for the given chars."""
    cmap = tt.getBestCmap()
    names = {c: cmap.get(ord(c)) for c in chars if ord(c) in cmap}
    out = {}
    if "GPOS" not in tt:
        return out
    gpos = tt["GPOS"].table
    lookups = set()
    for fr in gpos.FeatureList.FeatureRecord:
        if fr.FeatureTag == "kern":
            lookups.update(fr.Feature.LookupListIndex)
    for li in sorted(lookups):
        lk = gpos.LookupList.Lookup[li]
        subs = lk.SubTable
        if lk.LookupType == 9:
            subs = [s.ExtSubTable for s in subs]
        for st in subs:
            if getattr(st, "LookupType", 2) != 2 and st.__class__.__name__ != "PairPos":
                continue
            cov = st.Coverage.glyphs
            if st.Format == 1:
                for i, first in enumerate(cov):
                    for pvr in st.PairSet[i].PairValueRecord:
                        v = pvr.Value1.XAdvance if pvr.Value1 and hasattr(pvr.Value1, "XAdvance") else 0
                        if v:
                            out.setdefault((first, pvr.SecondGlyph), v)
            elif st.Format == 2:
                c1 = st.ClassDef1.classDefs
                c2 = st.ClassDef2.classDefs
                for a, an in names.items():
                    if an not in cov:
                        continue
                    for b, bn in names.items():
                        rec = st.Class1Record[c1.get(an, 0)].Class2Record[c2.get(bn, 0)]
                        v = rec.Value1.XAdvance if rec.Value1 and hasattr(rec.Value1, "XAdvance") else 0
                        if v:
                            out.setdefault((an, bn), v)
    res = {}
    for a, an in names.items():
        for b, bn in names.items():
            if (an, bn) in out:
                res[(a, b)] = out[(an, bn)]
    return res


def make_font(cname, path, size, line_h, chars, inter):
    tt = TTFont(str(path))
    upm = tt["head"].unitsPerEm
    hh = tt["hhea"]
    asc, desc = hh.ascent / upm * size, -hh.descent / upm * size
    # where CSS puts the baseline in a line box of line_h
    baseline = round((line_h - (asc + desc)) / 2 + asc)
    f = ImageFont.truetype(str(path), size)
    if inter:
        f.set_variation_by_axes([600])
    glyphs, data = [], bytearray()
    for ch in chars:
        adv = f.getlength(ch)
        mask, off = f.getmask2(ch, mode="L", anchor="ls")
        w, h = mask.size
        img = Image.frombytes("L", (w, h), bytes(mask)) if w and h else None
        offset = len(data)
        if img:
            px = list(img.getdata())
            for y in range(h):
                row = px[y * w:(y + 1) * w]
                for x in range(0, w, 2):
                    a = (row[x] + 8) // 17
                    b = (row[x + 1] + 8) // 17 if x + 1 < w else 0
                    data.append((a << 4) | b)
        glyphs.append((ord(ch), w, h, off[0], off[1], round(adv * 4), offset))
    kern = kerning(tt, chars)
    if inter:
        kern = {}  # Inter's kerning moves with weight; at 12 px it is not worth it
    kerns = [(ord(a), ord(b), round(v / upm * size * 4)) for (a, b), v in kern.items()]
    kerns = sorted(k for k in kerns if k[2])
    lines = [f"// {path.stem} {size} px, line {line_h} px, {len(chars)} glyphs"]
    lines.append(f"static const uint8_t {cname}_bits[] = {{")
    lines += wrap(data)
    lines.append("};")
    lines.append(f"static const UiGlyph {cname}_glyphs[] = {{")
    for g in glyphs:
        lines.append("  {0x%04X, %d, %d, %d, %d, %d, %d}," % g)
    lines.append("};")
    if kerns:
        lines.append(f"static const UiKern {cname}_kern[] = {{")
        for k in kerns:
            lines.append("  {0x%04X, 0x%04X, %d}," % k)
        lines.append("};")
    kref = f"{cname}_kern, {len(kerns)}" if kerns else "nullptr, 0"
    lines.append(f"static const UiFont {cname} = {{ {line_h}, {baseline}, {len(glyphs)}, "
                 f"{cname}_glyphs, {cname}_bits, {kref} }};")
    return "\n".join(lines)


def wrap(data, n=24):
    return ["  " + ",".join(str(b) for b in data[i:i + n]) + "," for i in range(0, len(data), n)]


# ── icons: a little SVG path reader, then thick lines at 8x ──────────────────

def parse_path(d):
    """Return a list of polylines (lists of points) in 32-unit space."""
    toks = d.replace(",", " ")
    out = []
    i = 0
    import re
    toks = re.findall(r"[A-Za-z]+|-?\d*\.?\d+", toks)
    polys, cur, start = [], [], (0, 0)
    x = y = 0
    cmd = None
    while i < len(toks):
        t = toks[i]
        if t == "RECT":
            rx, ry, rw, rh, r = (float(v) for v in toks[i + 1:i + 6])
            i += 6
            pts = []
            corners = [(rx + rw - r, ry + r, -90), (rx + rw - r, ry + rh - r, 0),
                       (rx + r, ry + rh - r, 90), (rx + r, ry + r, 180)]
            for cx, cy, a0 in corners:
                for k in range(9):
                    a = math.radians(a0 + k * 90 / 8)
                    pts.append((cx + r * math.cos(a), cy + r * math.sin(a)))
            pts.append(pts[0])
            polys.append(pts)
            continue
        if t.isalpha():
            cmd = t
            i += 1
            if cmd in "zZ":
                cur.append(start)
                x, y = start
                polys.append(cur)
                cur = []
                continue
        def nums(k):
            nonlocal i
            v = [float(s) for s in toks[i:i + k]]
            i += k
            return v
        rel = cmd.islower()
        c = cmd.upper()
        if c == "M":
            if cur:
                polys.append(cur)
            nx, ny = nums(2)
            x, y = (x + nx, y + ny) if rel else (nx, ny)
            cur, start = [(x, y)], (x, y)
            cmd = "l" if rel else "L"
        elif c == "L":
            nx, ny = nums(2)
            x, y = (x + nx, y + ny) if rel else (nx, ny)
            cur.append((x, y))
        elif c == "H":
            (nx,) = nums(1)
            x = x + nx if rel else nx
            cur.append((x, y))
        elif c == "V":
            (ny,) = nums(1)
            y = y + ny if rel else ny
            cur.append((x, y))
        elif c == "C":
            a = nums(6)
            if rel:
                a = [a[0] + x, a[1] + y, a[2] + x, a[3] + y, a[4] + x, a[5] + y]
            p0 = (x, y)
            for k in range(1, 17):
                s = k / 16
                m = 1 - s
                px = m**3 * p0[0] + 3 * m * m * s * a[0] + 3 * m * s * s * a[2] + s**3 * a[4]
                py = m**3 * p0[1] + 3 * m * m * s * a[1] + 3 * m * s * s * a[3] + s**3 * a[5]
                cur.append((px, py))
            x, y = a[4], a[5]
        else:
            sys.exit("path command not supported: " + cmd)
    if cur:
        polys.append(cur)
    return [p for p in polys if len(p) > 1]


def draw_icon(path, w, h, view_w, view_h, stroke):
    big = Image.new("L", (w * SS, h * SS), 0)
    dr = ImageDraw.Draw(big)
    sx = w * SS / view_w
    sy = h * SS / view_h
    lw = stroke * sx
    for poly in parse_path(path):
        pts = [(px * sx, py * sy) for px, py in poly]
        dr.line(pts, fill=255, width=max(1, round(lw)), joint="curve")
        r = lw / 2   # round the open ends and the joins so strokes look solid
        for px, py in pts:
            dr.ellipse((px - r, py - r, px + r, py + r), fill=255)
    return big.resize((w, h), Image.LANCZOS if False else Image.BOX)


def icon_c(cname, img):
    w, h = img.size
    px = list(img.getdata())
    data = bytearray()
    for y in range(h):
        row = px[y * w:(y + 1) * w]
        for x in range(0, w, 2):
            a = (row[x] + 8) // 17
            b = (row[x + 1] + 8) // 17 if x + 1 < w else 0
            data.append((a << 4) | b)
    lines = [f"static const uint8_t {cname}_bits[] = {{"] + wrap(data) + ["};"]
    lines.append(f"static const UiIcon {cname} = {{ {w}, {h}, {cname}_bits }};")
    return "\n".join(lines), img


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    folder = Path(sys.argv[1])
    preview = Path(sys.argv[2]) if len(sys.argv) > 2 else None
    out = ["// Made by tools/make_assets.py - do not edit by hand.",
           "// Fonts: Archivo Black (c) The Archivo Black Project Authors, and Inter",
           "// (c) The Inter Project Authors, both under the SIL Open Font License 1.1.",
           "// 4-bit alpha, two pixels a byte, high nibble first.",
           "#pragma once", '#include "ui.h"', ""]
    for cname, stem, size, lh, chars in FONTS:
        out.append(make_font(cname, open_font(folder, stem), size, lh, chars, stem == "inter"))
        out.append("")
    sheet = []
    for cname, key, size, stroke in ICONS:
        text, img = icon_c(cname, draw_icon(ICON_PATHS[key], size, size, 32, 32, stroke))
        out.append(text)
        sheet.append(img)
    for cname, path in CHEVRONS:
        text, img = icon_c(cname, draw_icon(path, 12, 16, 12, 16, 2))
        out.append(text)
        sheet.append(img)
    print("\n".join(out))
    if preview:
        W = sum(i.size[0] + 4 for i in sheet)
        s = Image.new("L", (W, 34), 0)
        x = 0
        for i in sheet:
            s.paste(i, (x, 0))
            x += i.size[0] + 4
        s.resize((W * 4, 34 * 4), Image.NEAREST).save(preview)


if __name__ == "__main__":
    main()
