#!/usr/bin/env python3
"""
Make the generated headers of the LightPainter sketch:

  builtin.h    the 12 built-in light-painting patterns (art/patterns/*.png),
               run-length coded column by column, RGB565
  assets.h     the design's animation strips (art/ui/), RGB565
  fonts.h      (+ Fonts.cpp) the menu fonts and the big font that custom text is painted
               with, as 4-bit anti-aliased glyphs

Usage (from the sketch folder):
    python3 tools/make_assets.py <menu.ttf> <paint.ttf>

  menu.ttf   JetBrains Mono Regular (SIL Open Font License 1.1)
  paint.ttf  Archivo ExtraBold      (SIL Open Font License 1.1)

Needs Pillow and numpy. You only run it to change the art or a font.
"""
import json, os, sys
import numpy as np
from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
SKETCH = os.path.dirname(HERE)
ART = os.path.join(SKETCH, "art")
BG = (0, 4, 0)


def rgb565(a):
    a = a.astype(np.uint32)
    return ((a[..., 0] >> 3) << 11) | ((a[..., 1] >> 2) << 5) | (a[..., 2] >> 3)


def carray(name, data, ctype="uint8_t", per=24, fmt="{}"):
    lines = [f"static const {ctype} {name}[{len(data)}] PROGMEM = {{"]
    for i in range(0, len(data), per):
        lines.append("  " + ",".join(fmt.format(v) for v in data[i:i + per]) + ",")
    lines.append("};")
    return "\n".join(lines)


# ── patterns ────────────────────────────────────────────────────────────────
def make_patterns():
    meta = json.load(open(os.path.join(ART, "meta.json")))
    files = sorted(os.listdir(os.path.join(ART, "patterns")))
    out = ["// Made by tools/make_assets.py from art/patterns - do not edit.",
           "// Each column (284 pixels, top first) is runs of [count, colour lo, colour hi].",
           "#pragma once", "#include <stdint.h>", "#include <pgmspace.h>", ""]
    table = []
    total = 0
    for i, pid in enumerate(meta["order"]):
        f = [x for x in files if x.startswith("pattern_%02d_" % (i + 1))][0]
        a = np.array(Image.open(os.path.join(ART, "patterns", f)).convert("RGB"))
        assert a.shape[0] == 284, f
        c = rgb565(a)
        w = c.shape[1]
        data, offs = [], []
        for x in range(w):
            offs.append(len(data))
            col = c[:, x]
            y = 0
            while y < 284:
                n = 1
                while y + n < 284 and col[y + n] == col[y] and n < 255:
                    n += 1
                v = int(col[y])
                data += [n, v & 255, v >> 8]
                y += n
        offs.append(len(data))
        total += len(data) + 4 * len(offs)
        nm = "pat_%s" % pid.lower()
        out.append(carray(nm + "_rle", data))
        out.append(carray(nm + "_col", offs, "uint32_t", 12))
        table.append((pid, meta["kind"][pid], w, nm))
        out.append("")
    out.append("struct BuiltinPattern { const char *name; const char *kind; uint16_t width;"
               " const uint8_t *rle; const uint32_t *col; };")
    out.append("static const BuiltinPattern BUILTIN[] = {")
    for pid, kind, w, nm in table:
        out.append(f'  {{"{pid}", "{kind}", {w}, {nm}_rle, {nm}_col}},')
    out.append("};")
    out.append("static const int BUILTIN_COUNT = %d;" % len(table))
    open(os.path.join(SKETCH, "builtin.h"), "w").write("\n".join(out) + "\n")
    print("builtin.h: %d patterns, %d bytes" % (len(table), total))


# ── strips ──────────────────────────────────────────────────────────────────
def flat(path):
    im = Image.open(path).convert("RGBA")
    bg = Image.new("RGBA", im.size, BG + (255,))
    bg.alpha_composite(im)
    return np.array(bg.convert("RGB"))


def rle16(px):
    """Row-major RGB565 runs: [count, lo, hi]."""
    flatpx = px.reshape(-1)
    data, i = [], 0
    while i < len(flatpx):
        n = 1
        while i + n < len(flatpx) and flatpx[i + n] == flatpx[i] and n < 255:
            n += 1
        v = int(flatpx[i])
        data += [n, v & 255, v >> 8]
        i += n
    return data


def make_assets():
    out = ["// Made by tools/make_assets.py from art/ui - do not edit.",
           "// Frames sit side by side in each strip, RGB565 on the background 0x0020.",
           "#pragma once", "#include <stdint.h>", "#include <pgmspace.h>", ""]
    size = 0
    for nm, f in [("CHEV_UP", "strip_chevron_up_18x24_x4_40ms.png"),
                  ("CHEV_DOWN", "strip_chevron_down_18x24_x4_40ms.png"),
                  ("REC_BLINK", "strip_rec_blink_6x6_x2_500ms.png")]:
        c = rgb565(flat(os.path.join(ART, "ui", f)))
        out.append(f"// {f}: {c.shape[1]} x {c.shape[0]}")
        out.append(carray(nm, [int(v) for v in c.reshape(-1)], "uint16_t", 16, "0x{:04X}"))
        size += c.size * 2
    for d in (1, 2, 3):
        c = rgb565(flat(os.path.join(ART, "ui", f"strip_digit{d}_pop_76x110_x4_50ms.png")))
        for k in range(4):
            data = rle16(c[:, k * 76:(k + 1) * 76])
            out.append(carray(f"DIGIT{d}_{k}", data))
            size += len(data)
    out.append("static const uint8_t *const DIGIT_POP[3][4] = {")
    for d in (1, 2, 3):
        out.append("  {" + ", ".join(f"DIGIT{d}_{k}" for k in range(4)) + "},")
    out.append("};")
    open(os.path.join(SKETCH, "assets.h"), "w").write("\n".join(out) + "\n")
    print("assets.h: %d bytes" % size)


# ── fonts ───────────────────────────────────────────────────────────────────
ASCII = "".join(chr(c) for c in range(32, 127))


def glyphs(path, size, squeeze, chars, oversample=4):
    """4-bit coverage per glyph. squeeze < 1 narrows the face (the design's
    letters are narrower than JetBrains Mono's)."""
    big = ImageFont.truetype(path, size * oversample)
    asc, desc = big.getmetrics()
    res = []
    for ch in chars:
        adv = big.getlength(ch) * squeeze / oversample
        box = big.getbbox(ch, anchor="ls")
        if box[2] <= box[0] or box[3] <= box[1]:
            res.append((ch, 0, 0, 0, 0, round(adv), b""))
            continue
        # draw with the baseline on a multiple of the oversampling
        pad = oversample * 2
        x0 = box[0] - pad
        y0 = (box[1] // oversample) * oversample - oversample
        W = box[2] - x0 + pad
        H = box[3] - y0 + oversample
        H += (-H) % oversample
        im = Image.new("L", (W, H), 0)
        ImageDraw.Draw(im).text((-x0, -y0), ch, font=big, fill=255, anchor="ls")
        w = max(1, int(np.ceil(W * squeeze / oversample)))
        h = H // oversample
        small = np.array(im.resize((w, h), Image.BOX)).astype(int)
        ys = np.where(small.max(1) > 8)[0]
        xs = np.where(small.max(0) > 8)[0]
        if len(ys) == 0:
            res.append((ch, 0, 0, 0, 0, round(adv), b""))
            continue
        small = small[ys[0]:ys[-1] + 1, xs[0]:xs[-1] + 1]
        xoff = round(x0 * squeeze / oversample) + int(xs[0])
        yoff = y0 // oversample + int(ys[0])        # from the baseline, negative = up
        q = np.clip((small + 8) // 17, 0, 15).astype(np.uint8)
        gh, gw = q.shape
        packed = []
        for row in q:
            r = list(row) + ([0] if gw % 2 else [])
            packed += [r[i] << 4 | r[i + 1] for i in range(0, len(r), 2)]
        res.append((ch, gw, gh, xoff, yoff, round(adv), bytes(packed)))
    return res


def make_fonts(menu, paint):
    fonts = [
        ("F_SMALL", menu, 11, 1.0, ASCII),     # cap 8: counters, hints
        ("F_LABEL", menu, 13, 1.0, ASCII),     # cap 9: setting names
        ("F_MED", menu, 17, 0.90, ASCII),      # cap 12: long pattern names
        ("F_NAME", menu, 25, 0.87, ASCII),     # cap 18: pattern name, DONE
        ("F_VALUE", menu, 33, 0.88, ASCII),    # cap 24: setting values
        ("F_PAINT", paint, 64, 1.0, ASCII),    # painted text, scaled up on the device
    ]
    head = ["// Made by tools/make_assets.py - do not edit.",
            "// Menu: JetBrains Mono Regular; painted text: Archivo ExtraBold.",
            "// Both SIL Open Font License 1.1. 4-bit coverage, two pixels a byte,",
            "// high nibble first, each row padded to a whole byte.",
            "#pragma once", "#include <stdint.h>", "",
            "struct Glyph { uint32_t at; uint8_t w, h; int8_t x, y; uint8_t adv; };",
            "struct Font { const Glyph *glyphs; const uint8_t *bits; uint8_t first, count, cap; };",
            ""]
    out = ["// Made by tools/make_assets.py - do not edit. The glyphs of fonts.h.",
           '#include "fonts.h"', "#include <pgmspace.h>", ""]
    total = 0
    for name, path, size, sq, chars in fonts:
        gl = glyphs(path, size, sq, chars)
        bits, tab = b"", []
        for ch, w, h, x, y, adv, data in gl:
            tab.append((len(bits), w, h, x, y, adv))
            bits += data
        cap = [g for g in gl if g[0] == "H"][0][2]
        out.append(carray(name + "_bits", list(bits)))
        out.append(f"static const Glyph {name}_glyphs[{len(tab)}] PROGMEM = {{")
        for t in tab:
            out.append("  {%d,%d,%d,%d,%d,%d}," % t)
        out.append("};")
        out.append(f"extern const Font {name} = {{{name}_glyphs, {name}_bits, 32, {len(tab)}, {cap}}};")
        out.append("")
        head.append(f"extern const Font {name};")
        total += len(bits) + 9 * len(tab)
    open(os.path.join(SKETCH, "fonts.h"), "w").write("\n".join(head) + "\n")
    open(os.path.join(SKETCH, "Fonts.cpp"), "w").write("\n".join(out) + "\n")
    print("fonts.h: %d bytes" % total)


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    make_patterns()
    make_assets()
    make_fonts(sys.argv[1], sys.argv[2])
