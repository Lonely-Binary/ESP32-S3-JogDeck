# Make ChineseData.h: the Chinese bitmap font and the GBK table for Radio.
#
#   Fusion Pixel 12px (SIL OFL 1.1, TakWolf; with glyphs from Ark Pixel and
#   Cubic 11, both OFL 1.1): https://github.com/TakWolf/fusion-pixel-font
#   Download the "12px proportional bdf" zip from its Releases page.
#
# Which characters:
#   - GB2312: all 6763 hanzi (levels 1 and 2) and its symbols, kana, Greek and
#     Cyrillic, in the simplified (zh_hans) shapes;
#   - Big5 level 1: the 5401 common Traditional hanzi, as used in Hong Kong
#     (zh_hk shapes), and Big5's punctuation;
#   - the characters written in Cantonese (嘅 啲 咗 喺 ...), and the full-width
#     forms and CJK punctuation.
# A few rare GB2312 hanzi are missing from Fusion Pixel 12px; with a third
# font (an OFL outline font such as Noto Sans SC) they are drawn from that,
# one bit, at 12 px.
#
# Each glyph is a 12 x 14 cell, one bit a pixel (21 bytes), rows from 11 px
# above the baseline to 2 below. Looked up by code point (binary search).
#
# The GBK table turns the two bytes of a GBK / GB2312 character (lead 0x81 -
# 0xFE, trail 0x40 - 0xFE) into its Unicode code point; 0 = none.
#
# Usage: pip install pillow
#   python3 make_chinese.py fusion-pixel-12px-proportional-zh_hans.bdf \
#       fusion-pixel-12px-proportional-zh_hk.bdf [NotoSansSC.ttf] > ../ChineseData.h
import sys

CELL_W, CELL_H, TOP = 12, 14, 11        # rows: y = 11 .. -2 (y up, 0 = baseline)
CANTONESE = ("嘅啲咗喺冇嚟佢哋嘢睇咁噉乜嘞囉啱攰搵揾畀俾嗰晒咪嘥唔係噏嚿㗎啩啫喎嘛呀咩嗌諗攞咋嘈氹揸"
             "掟郁撳㩒嚡咧噃嗱瞓餸靚冚啖")


def load_bdf(path):
    glyphs, cur = {}, None
    for line in open(path, encoding="latin-1"):
        if line.startswith("ENCODING"):
            cur = {"enc": int(line.split()[1])}
        elif cur is None:
            continue
        elif line.startswith("DWIDTH"):
            cur["adv"] = int(line.split()[1])
        elif line.startswith("BBX"):
            cur["bbx"] = tuple(map(int, line.split()[1:]))
        elif line.startswith("BITMAP"):
            cur["rows"] = []
        elif line.startswith("ENDCHAR"):
            glyphs[cur["enc"]] = cur
            cur = None
        elif "rows" in cur:
            cur["rows"].append((int(line, 16), len(line.strip()) * 4))
    return glyphs


def cell_from_bdf(g):
    """The glyph as CELL_H rows of CELL_W booleans."""
    w, h, x0, y0 = g["bbx"]
    cell = [[False] * CELL_W for _ in range(CELL_H)]
    for r, (bits, nbits) in enumerate(g["rows"]):
        y = y0 + h - 1 - r                  # this row's height above the baseline
        row = TOP - y
        if not 0 <= row < CELL_H:
            continue
        for i in range(w):
            if bits >> (nbits - 1 - i) & 1 and 0 <= x0 + i < CELL_W:
                cell[row][x0 + i] = True
    return cell, g["adv"]


def cell_from_ttf(font, ch):
    from PIL import Image, ImageDraw
    im = Image.new("1", (CELL_W, CELL_H), 0)
    d = ImageDraw.Draw(im)
    d.fontmode = "1"
    d.text((0, TOP + 1), ch, font=font, fill=1, anchor="ls")
    cell = [[bool(im.getpixel((x, y))) for x in range(CELL_W)] for y in range(CELL_H)]
    return cell, 12


def chars_of(codec, ranges, keep=lambda a, b: True):
    out = set()
    for a in range(*ranges[0]):
        for b in range(*ranges[1]):
            if not keep(a, b):
                continue
            try:
                out.add(ord(bytes([a, b]).decode(codec)))
            except (UnicodeDecodeError, TypeError):
                pass
    return out


def main():
    hans, hk = load_bdf(sys.argv[1]), load_bdf(sys.argv[2])
    ttf = None
    if len(sys.argv) > 3:
        from PIL import ImageFont
        ttf = ImageFont.truetype(sys.argv[3], 12)
        try:
            ttf.set_variation_by_axes([500])   # a variable font: Medium reads best in one bit
        except Exception:
            pass

    gb = chars_of("gb2312", ((0xA1, 0xF8), (0xA1, 0xFF)))
    big5 = chars_of("big5", ((0xA1, 0xC7), (0x40, 0xFF)), lambda a, b: (a, b) <= (0xC6, 0x7E))
    extra = {ord(c) for c in CANTONESE if ord(c) > 0x2E80}
    extra |= set(range(0x3000, 0x3040)) | set(range(0xFF01, 0xFF5F))
    wanted = sorted(c for c in gb | big5 | extra if c >= 0x370 and c <= 0xFFFF)

    codes, cells, advs, missing, drawn = [], [], [], [], 0
    for c in wanted:
        g = hans.get(c) if c in gb else hk.get(c)
        g = g or hans.get(c) or hk.get(c)
        if g:
            cell, adv = cell_from_bdf(g)
        elif ttf and 0x4E00 <= c <= 0x9FFF:
            cell, adv = cell_from_ttf(ttf, chr(c))
            drawn += 1
        else:
            missing.append(c)
            continue
        codes.append(c)
        cells.append(cell)
        advs.append(adv)

    bits = []
    for cell in cells:
        flat = [p for row in cell for p in row]
        for i in range(0, len(flat), 8):
            byte = 0
            for k, p in enumerate(flat[i:i + 8]):
                byte |= p << (7 - k)
            bits.append(byte)

    gbk = []
    for a in range(0x81, 0xFF):
        for b in range(0x40, 0xFF):
            try:
                u = ord(bytes([a, b]).decode("gbk")) if b != 0x7F else 0
            except UnicodeDecodeError:
                u = 0
            gbk.append(u if u <= 0xFFFF else 0)

    out = []
    out.append("// Made by tools/make_chinese.py (do not edit by hand). The glyphs come from")
    out.append("// Fusion Pixel 12px (SIL Open Font License 1.1; see ChineseFont-LICENSE.txt).")
    out.append(f"// {len(codes)} characters: GB2312 (all 6763 hanzi), Big5 level 1, Cantonese, kana,")
    out.append(f"// CJK punctuation and full-width forms; {drawn} rare hanzi drawn from an outline font.")
    out.append(f"// Not included: {len(missing)} symbols.")
    out.append("// Include only from Chinese.cpp: the arrays are in flash, once.")
    out.append("#pragma once")
    out.append("#include <stdint.h>")
    out.append("")
    out.append(f"#define CJK_COUNT  {len(codes)}")
    out.append(f"#define CJK_CELL_W {CELL_W}")
    out.append(f"#define CJK_CELL_H {CELL_H}")
    out.append(f"#define CJK_TOP    {TOP}          // the first row is this far above the baseline")
    out.append(f"#define CJK_BYTES  {CELL_W * CELL_H // 8}          // a glyph")
    out.append("")
    out.append("static const uint16_t cjk_codes[CJK_COUNT] = {")
    for i in range(0, len(codes), 16):
        out.append("  " + ",".join("0x%04X" % c for c in codes[i:i + 16]) + ",")
    out.append("};")
    out.append("static const uint8_t cjk_adv[CJK_COUNT] = {")
    for i in range(0, len(advs), 40):
        out.append("  " + ",".join(str(a) for a in advs[i:i + 40]) + ",")
    out.append("};")
    out.append("static const uint8_t cjk_bits[CJK_COUNT * CJK_BYTES] = {")
    for i in range(0, len(bits), 21):
        out.append("  " + ",".join("0x%02X" % b for b in bits[i:i + 21]) + ",")
    out.append("};")
    out.append("")
    out.append("// GBK: (lead - 0x81) * 191 + (trail - 0x40) -> Unicode, 0 = none")
    out.append("static const uint16_t gbk_table[126 * 191] = {")
    for i in range(0, len(gbk), 16):
        out.append("  " + ",".join("0x%04X" % u for u in gbk[i:i + 16]) + ",")
    out.append("};")
    print("\n".join(out))
    sys.stderr.write(f"{len(codes)} glyphs ({len(bits)} bytes), {drawn} from the outline font, "
                     f"{len(missing)} missing: {''.join(chr(c) for c in missing)}\n")


main()
