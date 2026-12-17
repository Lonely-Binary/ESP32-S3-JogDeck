// Chinese - UTF-8 helpers, GBK to UTF-8, and the Chinese bitmap font.
//
// The font (ChineseData.h, made by tools/make_chinese.py) holds about 9600
// characters: every GB2312 hanzi, the common Traditional ones of Hong Kong and
// Taiwan (Big5 level 1), Cantonese characters, kana and CJK punctuation. Each
// is 12 x 14 pixels, one bit a pixel, in flash. Plain C++, no Arduino.
#pragma once
#include <stddef.h>
#include <stdint.h>

// The next character of a UTF-8 string, and s moved past it. A broken
// sequence gives 0xFFFD and moves one byte; the end of the string gives 0.
uint32_t utf8Next(const char *&s);

// Is this a whole, valid UTF-8 text (no broken or overlong sequences)?
bool utf8Valid(const char *s, size_t n);

// The longest start of s, at most `most` bytes, made of whole characters (it
// stops at a broken one, such as the end of a name cut in the middle)
size_t utf8Fit(const char *s, size_t most);

// Append code point c to out (size bytes, kept 0-terminated). False if no room.
bool utf8Put(uint32_t c, char *out, size_t size, size_t &n);

// Text from a station into UTF-8: it may come in UTF-8, GBK (GB2312) or Latin-1
void toUtf8(const char *in, size_t n, char *out, size_t size);

// The glyph of code point c in the Chinese font: CJK_CELL_W x CJK_CELL_H bits,
// row by row, the first row CJK_TOP pixels above the baseline. Null if the
// font does not have it. adv: how far to move on, in pixels.
const uint8_t *cjkGlyph(uint32_t c, int *adv = nullptr);

#define CJK_W   12        // the cell
#define CJK_H   14
#define CJK_UP  11        // the first row, above the baseline
