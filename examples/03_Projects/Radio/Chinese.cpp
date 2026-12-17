#include "Chinese.h"
#include <string.h>
#include "ChineseData.h"      // the font and the GBK table, in flash

static_assert(CJK_CELL_W == CJK_W && CJK_CELL_H == CJK_H && CJK_TOP == CJK_UP, "ChineseData.h");

uint32_t utf8Next(const char *&s) {
    const uint8_t *p = (const uint8_t *)s;
    uint8_t c = p[0];
    if (!c) return 0;
    int n = c < 0x80 ? 0 : (c & 0xE0) == 0xC0 ? 1 : (c & 0xF0) == 0xE0 ? 2 : (c & 0xF8) == 0xF0 ? 3 : -1;
    if (n < 0) { s++; return 0xFFFD; }
    uint32_t cp = n == 0 ? c : n == 1 ? c & 0x1F : n == 2 ? c & 0x0F : c & 0x07;
    for (int i = 1; i <= n; i++) {
        if ((p[i] & 0xC0) != 0x80) { s++; return 0xFFFD; }   // cut short (also at the end)
        cp = cp << 6 | (p[i] & 0x3F);
    }
    s += n + 1;
    return cp;
}

bool utf8Valid(const char *s, size_t n) {
    const uint8_t *p = (const uint8_t *)s, *end = p + n;
    while (p < end) {
        uint8_t c = *p;
        if (c < 0x80) { p++; continue; }
        int k = (c & 0xE0) == 0xC0 ? 1 : (c & 0xF0) == 0xE0 ? 2 : (c & 0xF8) == 0xF0 ? 3 : -1;
        if (k < 0 || end - p <= k) return false;
        uint32_t cp = k == 1 ? c & 0x1F : k == 2 ? c & 0x0F : c & 0x07;
        for (int i = 1; i <= k; i++) {
            if ((p[i] & 0xC0) != 0x80) return false;
            cp = cp << 6 | (p[i] & 0x3F);
        }
        static const uint32_t least[4] = {0, 0x80, 0x800, 0x10000};
        if (cp < least[k] || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) return false;
        p += k + 1;
    }
    return true;
}

size_t utf8Fit(const char *s, size_t most) {
    size_t n = 0;
    while (s[n]) {
        uint8_t c = s[n];
        size_t k = c < 0x80 ? 1 : (c & 0xE0) == 0xC0 ? 2 : (c & 0xF0) == 0xE0 ? 3 : (c & 0xF8) == 0xF0 ? 4 : 0;
        if (!k || n + k > most) break;                     // a stray byte, or no room
        for (size_t i = 1; i < k; i++)
            if (((uint8_t)s[n + i] & 0xC0) != 0x80) return n;   // cut short
        n += k;
    }
    return n;
}

bool utf8Put(uint32_t c, char *out, size_t size, size_t &n) {
    char b[4];
    int k;
    if (c < 0x80) { b[0] = c; k = 1; }
    else if (c < 0x800) { b[0] = 0xC0 | c >> 6; b[1] = 0x80 | (c & 63); k = 2; }
    else if (c < 0x10000) { b[0] = 0xE0 | c >> 12; b[1] = 0x80 | (c >> 6 & 63); b[2] = 0x80 | (c & 63); k = 3; }
    else { b[0] = 0xF0 | c >> 18; b[1] = 0x80 | (c >> 12 & 63); b[2] = 0x80 | (c >> 6 & 63); b[3] = 0x80 | (c & 63); k = 4; }
    if (n + k >= size) return false;
    for (int i = 0; i < k; i++) out[n++] = b[i];
    out[n] = 0;
    return true;
}

// Valid UTF-8 is taken as it is (cut on a whole character). Anything else is
// GBK if most of its high bytes come in pairs (lead 0x81 - 0xFE, trail 0x80 -
// 0xFE), as Chinese does; otherwise Latin-1, where an accented letter stands
// alone between plain ones (CAF\xE9, SE\xD1OR).
void toUtf8(const char *in, size_t n, char *out, size_t size) {
    if (!size) return;
    out[0] = 0;
    if (utf8Valid(in, n)) {
        size_t k = utf8Fit(in, n < size - 1 ? n : size - 1);
        memcpy(out, in, k);
        out[k] = 0;
        return;
    }
    const uint8_t *p = (const uint8_t *)in, *end = p + n;
    int pairs = 0, lone = 0;
    for (const uint8_t *q = p; q < end; q++) {
        if (*q < 0x80) continue;
        if (*q >= 0x81 && *q <= 0xFE && q + 1 < end && q[1] >= 0x80 && q[1] <= 0xFE) { pairs++; q++; }
        else lone++;
    }
    bool gbk = pairs > lone;
    size_t o = 0;
    while (p < end && *p) {
        uint32_t c = '?';
        if (*p < 0x80) c = *p++;
        else if (!gbk) c = *p++;                                 // Latin-1: the byte is the code point
        else if (*p >= 0x81 && *p <= 0xFE && p + 1 < end && p[1] >= 0x40 && p[1] <= 0xFE) {
            uint16_t u = gbk_table[(p[0] - 0x81) * 191 + (p[1] - 0x40)];
            if (u) c = u;
            p += 2;
        } else p++;
        if (!utf8Put(c, out, size, o)) break;
    }
}

const uint8_t *cjkGlyph(uint32_t c, int *adv) {
    if (c < cjk_codes[0] || c > cjk_codes[CJK_COUNT - 1]) return nullptr;
    int lo = 0, hi = CJK_COUNT - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        if (cjk_codes[mid] == c) {
            if (adv) *adv = cjk_adv[mid];
            return cjk_bits + mid * CJK_BYTES;
        }
        if (cjk_codes[mid] < c) lo = mid + 1;
        else hi = mid - 1;
    }
    return nullptr;
}
