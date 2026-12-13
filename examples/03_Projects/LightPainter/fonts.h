// Made by tools/make_assets.py - do not edit.
// Menu: JetBrains Mono Regular; painted text: Archivo ExtraBold.
// Both SIL Open Font License 1.1. 4-bit coverage, two pixels a byte,
// high nibble first, each row padded to a whole byte.
#pragma once
#include <stdint.h>

struct Glyph { uint32_t at; uint8_t w, h; int8_t x, y; uint8_t adv; };
struct Font { const Glyph *glyphs; const uint8_t *bits; uint8_t first, count, cap; };

extern const Font F_SMALL;
extern const Font F_LABEL;
extern const Font F_MED;
extern const Font F_NAME;
extern const Font F_VALUE;
extern const Font F_PAINT;
