#include "Canvas.h"
#include <LonelyBinaryJogDeck.h>

namespace canvas {

uint16_t px[PH][PW];

void clear(uint16_t c) {
  for (int y = 0; y < PH; y++)
    for (int x = 0; x < PW; x++) px[y][x] = c;
}

void rect(int x, int y, int w, int h, uint16_t c) {
  for (int j = max(0, y); j < min(PH, y + h); j++)
    for (int i = max(0, x); i < min(PW, x + w); i++) px[j][i] = c;
}

void corners(int x0, int y0, int x1, int y1, int arm, uint16_t c) {
  // (x1, y1) is the last pixel inside the box
  rect(x0, y0, arm, 2, c);          rect(x0, y0, 2, arm, c);
  rect(x1 - arm + 1, y0, arm, 2, c); rect(x1 - 1, y0, 2, arm, c);
  rect(x0, y1 - 1, arm, 2, c);      rect(x0, y1 - arm + 1, 2, arm, c);
  rect(x1 - arm + 1, y1 - 1, arm, 2, c); rect(x1 - 1, y1 - arm + 1, 2, arm, c);
}

void image(int x, int y, int w, int h, const uint16_t *src, int stride) {
  for (int j = 0; j < h; j++) {
    if (y + j < 0 || y + j >= PH) continue;
    for (int i = 0; i < w; i++) {
      if (x + i < 0 || x + i >= PW) continue;
      px[y + j][x + i] = pgm_read_word(src + j * stride + i);
    }
  }
}

void imageRle(int x, int y, int w, int h, const uint8_t *rle) {
  int n = 0, total = w * h;
  while (n < total) {
    int count = pgm_read_byte(rle);
    uint16_t c = pgm_read_byte(rle + 1) | pgm_read_byte(rle + 2) << 8;
    rle += 3;
    for (int k = 0; k < count && n < total; k++, n++) {
      int xx = x + n % w, yy = y + n / w;
      if (xx >= 0 && xx < PW && yy >= 0 && yy < PH) px[yy][xx] = c;
    }
  }
}

static inline uint16_t blend(uint16_t bg, uint16_t fg, uint8_t a /* 0-15 */) {
  if (a == 0) return bg;
  if (a >= 15) return fg;
  uint32_t r = ((fg >> 11) * a + (bg >> 11) * (15 - a)) / 15;
  uint32_t g = (((fg >> 5) & 63) * a + ((bg >> 5) & 63) * (15 - a)) / 15;
  uint32_t b = ((fg & 31) * a + (bg & 31) * (15 - a)) / 15;
  return r << 11 | g << 5 | b;
}

int textWidth(const Font &f, const char *s) {
  int w = 0;
  for (; *s; s++) {
    const Glyph *g = glyphOf(f, *s);
    if (g) w += pgm_read_byte(&g->adv);
  }
  return w;
}

void text(const Font &f, int x, int y, const char *s, uint16_t c) {
  int base = y + f.cap;
  for (; *s; s++) {
    const Glyph *g = glyphOf(f, *s);
    if (!g) continue;
    Glyph gl;
    memcpy_P(&gl, g, sizeof gl);
    const uint8_t *bits = f.bits + gl.at;
    int rowBytes = (gl.w + 1) / 2;
    for (int j = 0; j < gl.h; j++) {
      int yy = base + gl.y + j;
      if (yy < 0 || yy >= PH) continue;
      for (int i = 0; i < gl.w; i++) {
        int xx = x + gl.x + i;
        if (xx < 0 || xx >= PW) continue;
        uint8_t b = pgm_read_byte(bits + j * rowBytes + i / 2);
        uint8_t a = (i & 1) ? (b & 15) : (b >> 4);
        px[yy][xx] = blend(px[yy][xx], c, a);
      }
    }
    x += gl.adv;
  }
}

void textCentered(const Font &f, int y, const char *s, uint16_t c) {
  // centre the ink, not the advance: the last letter has no space after it
  int w = textWidth(f, s);
  const Glyph *last = nullptr;
  for (const char *p = s; *p; p++) last = glyphOf(f, *p);
  if (last) w -= pgm_read_byte(&last->adv) - pgm_read_byte(&last->w) - (int8_t)pgm_read_byte(&last->x);
  text(f, (PW - w) / 2, y, s, c);
}

void render() {
  uint16_t *fb = (uint16_t *)JogDeck.display.framebuffer();
  // upright (x, y) -> landscape (283 - y, x): the wheel end is on top
  for (int y = 0; y < PH; y++) {
    const uint16_t *row = px[y];
    uint16_t *dst = fb + (SW - 1 - y);
    for (int x = 0; x < PW; x++) dst[x * SW] = row[x];
  }
}

void present() {
  render();
  JogDeck.display.flush();
}

}  // namespace canvas

const Glyph *glyphOf(const Font &f, char ch) {
  int i = (uint8_t)ch - f.first;
  if (i < 0 || i >= f.count) return nullptr;
  return &f.glyphs[i];
}
