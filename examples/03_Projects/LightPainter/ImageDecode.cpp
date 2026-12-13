// ImageDecode.cpp - an uploaded picture (PNG, JPEG or BMP, any size) becomes
// a pattern 284 pixels tall, keeping its shape. Pictures are read row by row
// and scaled on the way, so a big phone photo never has to fit in memory.
// Transparent parts become black: black is "no light".
#include "Patterns.h"
#include <jpegdec/lb_jpegdec.h>       // the JPEG decoder in Lonely Binary GFX
#include "miniz.h"                     // the inflate in the ESP32-S3's ROM

// ── the scaler: rows of RGB in, a column-major RGB565 pattern out ───────────
class Scaler {
 public:
  bool begin(int srcW, int srcH, String &err) {
    sw = srcW; sh = srcH;
    if (sw <= 0 || sh <= 0) { err = "empty picture"; return false; }
    ow = max(1L, lroundf((float)sw * PAT_H / sh));
    if (ow > PAT_MAX_W) ow = PAT_MAX_W;        // a very long panorama is squeezed
    out = (uint16_t *)heap_caps_malloc((size_t)ow * PAT_H * 2, MALLOC_CAP_SPIRAM);
    acc = (uint32_t *)heap_caps_calloc((size_t)ow * 4, 4, MALLOC_CAP_SPIRAM);
    hrow = (uint32_t *)heap_caps_malloc((size_t)ow * 4 * 4, MALLOC_CAP_SPIRAM);
    if (!out || !acc || !hrow) { err = "not enough memory"; end(); return false; }
    nextRow = 0;
    curOut = -1;
    return true;
  }
  // One source row, 8-bit R G B per pixel
  void row(const uint8_t *rgb) {
    // across: average for a smaller picture, nearest for a bigger one
    for (int x = 0; x < ow; x++) {
      int x0 = (int64_t)x * sw / ow, x1 = max(x0 + 1, (int)((int64_t)(x + 1) * sw / ow));
      uint32_t r = 0, g = 0, b = 0;
      for (int i = x0; i < x1; i++) { r += rgb[i * 3]; g += rgb[i * 3 + 1]; b += rgb[i * 3 + 2]; }
      int n = x1 - x0;
      hrow[x * 4] = r / n; hrow[x * 4 + 1] = g / n; hrow[x * 4 + 2] = b / n;
    }
    int y = nextRow++;
    if (sh >= PAT_H) {                        // down: add the row to its output row
      int oy = (int64_t)y * PAT_H / sh;
      if (oy != curOut) { flush(); curOut = oy; }
      for (int x = 0; x < ow; x++) {
        acc[x * 4] += hrow[x * 4]; acc[x * 4 + 1] += hrow[x * 4 + 1];
        acc[x * 4 + 2] += hrow[x * 4 + 2]; acc[x * 4 + 3]++;
      }
    } else {                                  // up: the row fills every output row it covers
      int oy0 = ((int64_t)y * PAT_H + sh - 1) / sh, oy1 = ((int64_t)(y + 1) * PAT_H + sh - 1) / sh;
      for (int oy = oy0; oy < min(oy1, PAT_H); oy++)
        for (int x = 0; x < ow; x++)
          out[(size_t)x * PAT_H + oy] = rgb565(hrow[x * 4], hrow[x * 4 + 1], hrow[x * 4 + 2]);
    }
  }
  uint16_t *finish(uint16_t *width) {
    flush();
    free(acc); free(hrow); acc = nullptr; hrow = nullptr;
    *width = ow;
    uint16_t *r = out;
    out = nullptr;
    return r;
  }
  void end() { free(out); free(acc); free(hrow); out = nullptr; acc = hrow = nullptr; }
  int srcW() const { return sw; }

 private:
  static uint16_t rgb565(uint32_t r, uint32_t g, uint32_t b) {
    return (r & 0xF8) << 8 | (g & 0xFC) << 3 | b >> 3;
  }
  void flush() {
    if (curOut < 0 || curOut >= PAT_H) return;
    for (int x = 0; x < ow; x++) {
      uint32_t n = acc[x * 4 + 3];
      if (!n) continue;
      out[(size_t)x * PAT_H + curOut] = rgb565(acc[x * 4] / n, acc[x * 4 + 1] / n, acc[x * 4 + 2] / n);
      acc[x * 4] = acc[x * 4 + 1] = acc[x * 4 + 2] = acc[x * 4 + 3] = 0;
    }
  }
  int sw = 0, sh = 0, ow = 0, nextRow = 0, curOut = -1;
  uint16_t *out = nullptr;
  uint32_t *acc = nullptr, *hrow = nullptr;
};

static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
static uint16_t be16(const uint8_t *p) { return p[0] << 8 | p[1]; }
static uint32_t le32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static uint16_t le16(const uint8_t *p) { return p[0] | p[1] << 8; }

// ── PNG ─────────────────────────────────────────────────────────────────────
static uint16_t *decodePng(const uint8_t *d, size_t len, uint16_t *width, String &err) {
  if (len < 33 || be32(d + 12) != 0x49484452) { err = "not a PNG"; return nullptr; }
  int w = be32(d + 16), h = be32(d + 20), depth = d[24], type = d[25], interlace = d[28];
  if (interlace) { err = "interlaced PNG: save it without interlacing"; return nullptr; }
  int chans = type == 0 ? 1 : type == 2 ? 3 : type == 3 ? 1 : type == 4 ? 2 : type == 6 ? 4 : 0;
  if (!chans || (depth != 8 && depth != 16 && !((type == 0 || type == 3) && depth < 8))) {
    err = "this kind of PNG is not supported";
    return nullptr;
  }
  // palette and transparency
  uint8_t pal[256 * 3] = {0}, palA[256];
  memset(palA, 255, sizeof palA);
  // collect the compressed data of all IDAT chunks
  size_t zlen = 0;
  for (size_t p = 8; p + 12 <= len;) {
    uint32_t n = be32(d + p), t = be32(d + p + 4);
    if (p + 12 + n > len) break;
    if (t == 0x49444154) zlen += n;
    p += 12 + n;
  }
  uint8_t *z = (uint8_t *)heap_caps_malloc(zlen + 1, MALLOC_CAP_SPIRAM);
  if (!z) { err = "not enough memory"; return nullptr; }
  zlen = 0;
  for (size_t p = 8; p + 12 <= len;) {
    uint32_t n = be32(d + p), t = be32(d + p + 4);
    if (p + 12 + n > len) break;
    const uint8_t *c = d + p + 8;
    if (t == 0x49444154) { memcpy(z + zlen, c, n); zlen += n; }
    else if (t == 0x504C5445) memcpy(pal, c, min<uint32_t>(n, sizeof pal));
    else if (t == 0x74524E53 && type == 3) memcpy(palA, c, min<uint32_t>(n, 256));
    p += 12 + n;
  }
  int bpp = max(1, chans * depth / 8);                 // bytes per pixel, for the filters
  size_t stride = ((size_t)w * chans * depth + 7) / 8;
  uint8_t *line = (uint8_t *)malloc(stride + 1), *prev = (uint8_t *)calloc(stride + 1, 1);
  uint8_t *rgb = (uint8_t *)heap_caps_malloc((size_t)w * 3, MALLOC_CAP_SPIRAM);
  uint8_t *dict = (uint8_t *)malloc(TINFL_LZ_DICT_SIZE);
  tinfl_decompressor *inf = (tinfl_decompressor *)malloc(sizeof(tinfl_decompressor));
  Scaler sc;
  uint16_t *res = nullptr;
  if (!line || !prev || !rgb || !dict || !inf || !sc.begin(w, h, err)) {
    if (!err.length()) err = "not enough memory";
    goto done;
  }
  {
    tinfl_init(inf);
    size_t inPos = 0, dictPos = 0, have = 0;
    int y = 0;
    for (;;) {
      size_t inBytes = zlen - inPos, outBytes = TINFL_LZ_DICT_SIZE - dictPos;
      tinfl_status st = tinfl_decompress(inf, z + inPos, &inBytes, dict, dict + dictPos, &outBytes,
                                         TINFL_FLAG_PARSE_ZLIB_HEADER);
      inPos += inBytes;
      for (size_t k = 0; k < outBytes && y < h; k++) {
        line[have++] = dict[dictPos + k];
        if (have < stride + 1) continue;
        have = 0;
        // undo the row's filter
        uint8_t f = line[0], *cur = line + 1, *up = prev + 1;
        for (size_t i = 0; i < stride; i++) {
          int a = i >= (size_t)bpp ? cur[i - bpp] : 0, b = up[i], c = i >= (size_t)bpp ? up[i - bpp] : 0;
          switch (f) {
            case 1: cur[i] += a; break;
            case 2: cur[i] += b; break;
            case 3: cur[i] += (a + b) / 2; break;
            case 4: {
              int p = a + b - c, pa = abs(p - a), pb = abs(p - b), pc = abs(p - c);
              cur[i] += (pa <= pb && pa <= pc) ? a : (pb <= pc ? b : c);
              break;
            }
          }
        }
        // to RGB on black
        for (int x = 0; x < w; x++) {
          uint32_t r, g, bl, al = 255;
          if (depth < 8) {
            int per = 8 / depth, sh = 8 - depth * (x % per + 1);
            int v = (cur[x / per] >> sh) & ((1 << depth) - 1);
            if (type == 3) { r = pal[v * 3]; g = pal[v * 3 + 1]; bl = pal[v * 3 + 2]; al = palA[v]; }
            else r = g = bl = v * 255 / ((1 << depth) - 1);
          } else {
            const uint8_t *s = cur + (size_t)x * chans * (depth / 8);
            int st8 = depth / 8;               // take the high byte of 16-bit samples
            auto S = [&](int ch) { return (uint32_t)s[ch * st8]; };
            switch (type) {
              case 0: r = g = bl = S(0); break;
              case 2: r = S(0); g = S(1); bl = S(2); break;
              case 3: r = pal[S(0) * 3]; g = pal[S(0) * 3 + 1]; bl = pal[S(0) * 3 + 2]; al = palA[S(0)]; break;
              case 4: r = g = bl = S(0); al = S(1); break;
              default: r = S(0); g = S(1); bl = S(2); al = S(3); break;
            }
          }
          rgb[x * 3] = r * al / 255; rgb[x * 3 + 1] = g * al / 255; rgb[x * 3 + 2] = bl * al / 255;
        }
        sc.row(rgb);
        y++;
        uint8_t *t = prev; prev = line; line = t;
      }
      dictPos = (dictPos + outBytes) & (TINFL_LZ_DICT_SIZE - 1);
      if (st == TINFL_STATUS_DONE || y >= h) break;
      if (st < 0 || (st == TINFL_STATUS_NEEDS_MORE_INPUT && inPos >= zlen)) {
        err = "the PNG is damaged";
        break;
      }
    }
    if (y < h) {
      if (!err.length()) err = "the PNG ended early";
      sc.end();
    } else {
      res = sc.finish(width);
    }
  }
done:
  free(z); free(line); free(prev); free(rgb); free(dict); free(inf);
  return res;
}

// ── JPEG ────────────────────────────────────────────────────────────────────
struct JpegOut { uint16_t *px; int w, h; };

static bool jpegBlock(void *user, int x, int y, int w, int h, const uint16_t *p, int pitch) {
  JpegOut *o = (JpegOut *)user;
  for (int j = 0; j < h; j++) {
    if (y + j >= o->h) break;
    for (int i = 0; i < w; i++)
      if (x + i < o->w) o->px[(size_t)(y + j) * o->w + x + i] = p[j * pitch + i];
  }
  return true;
}

// Size and the EXIF orientation (a phone photo is often stored on its side)
static bool jpegInfo(const uint8_t *d, size_t len, int *w, int *h, int *orient) {
  *orient = 1;
  bool sized = false;
  for (size_t p = 2; p + 4 <= len;) {
    if (d[p] != 0xFF) { p++; continue; }
    uint8_t m = d[p + 1];
    if (m == 0xD8 || m == 0x01 || (m >= 0xD0 && m <= 0xD7) || m == 0xFF) { p += (m == 0xFF) ? 1 : 2; continue; }
    size_t n = be16(d + p + 2);
    const uint8_t *s = d + p + 4;
    if (m == 0xE1 && n > 14 && !memcmp(s, "Exif\0\0", 6)) {
      const uint8_t *t = s + 6;
      bool le = t[0] == 'I';
      auto R16 = [&](const uint8_t *q) { return le ? le16(q) : be16(q); };
      auto R32 = [&](const uint8_t *q) { return le ? le32(q) : be32(q); };
      uint32_t ifd = R32(t + 4);
      if (ifd + 2 < n) {
        int count = R16(t + ifd);
        for (int i = 0; i < count && ifd + 2 + i * 12 + 12 < n; i++) {
          const uint8_t *e = t + ifd + 2 + i * 12;
          if (R16(e) == 0x0112) *orient = R16(e + 8);
        }
      }
    }
    if ((m >= 0xC0 && m <= 0xC3) || (m >= 0xC5 && m <= 0xC7)) {
      *h = be16(s + 1);
      *w = be16(s + 3);
      sized = true;
      break;
    }
    if (m == 0xDA) break;
    p += 2 + n;
  }
  return sized;
}

static uint16_t *decodeJpeg(const uint8_t *d, size_t len, uint16_t *width, String &err) {
  int w, h, orient;
  if (!jpegInfo(d, len, &w, &h, &orient)) { err = "not a JPEG this can read"; return nullptr; }
  bool side = orient >= 5;                     // stored on its side
  int tall = side ? w : h;
  int shift = 0;
  while (shift < 3 && (tall >> (shift + 1)) >= PAT_H) shift++;   // decode smaller when it can
  JpegOut o{nullptr, (w + (1 << shift) - 1) >> shift, (h + (1 << shift) - 1) >> shift};
  o.px = (uint16_t *)heap_caps_calloc((size_t)o.w * o.h, 2, MALLOC_CAP_SPIRAM);
  if (!o.px) { err = "not enough memory"; return nullptr; }
  if (!lb_jpeg_decode(d, len, shift, jpegBlock, &o)) {
    free(o.px);
    err = "the JPEG could not be decoded";
    return nullptr;
  }
  // the upright picture: (x, y) -> the stored pixel
  int uw = side ? o.h : o.w, uh = side ? o.w : o.h;
  Scaler sc;
  uint8_t *rgb = (uint8_t *)heap_caps_malloc((size_t)uw * 3, MALLOC_CAP_SPIRAM);
  if (!rgb || !sc.begin(uw, uh, err)) { free(o.px); free(rgb); if (!err.length()) err = "not enough memory"; return nullptr; }
  for (int y = 0; y < uh; y++) {
    for (int x = 0; x < uw; x++) {
      int sx, sy;
      switch (orient) {
        case 2: sx = o.w - 1 - x; sy = y; break;
        case 3: sx = o.w - 1 - x; sy = o.h - 1 - y; break;
        case 4: sx = x; sy = o.h - 1 - y; break;
        case 5: sx = y; sy = x; break;
        case 6: sx = y; sy = o.h - 1 - x; break;
        case 7: sx = o.w - 1 - y; sy = o.h - 1 - x; break;
        case 8: sx = o.w - 1 - y; sy = x; break;
        default: sx = x; sy = y; break;
      }
      uint16_t c = o.px[(size_t)sy * o.w + sx];
      rgb[x * 3] = (c >> 11) << 3; rgb[x * 3 + 1] = ((c >> 5) & 63) << 2; rgb[x * 3 + 2] = (c & 31) << 3;
    }
    sc.row(rgb);
  }
  free(o.px);
  free(rgb);
  return sc.finish(width);
}

// ── BMP ─────────────────────────────────────────────────────────────────────
static uint16_t *decodeBmp(const uint8_t *d, size_t len, uint16_t *width, String &err) {
  if (len < 54) { err = "not a BMP"; return nullptr; }
  uint32_t off = le32(d + 10);
  int w = (int32_t)le32(d + 18), h = (int32_t)le32(d + 22), bits = le16(d + 28), comp = le32(d + 30);
  bool topDown = h < 0;
  h = abs(h);
  if ((bits != 24 && bits != 32) || (comp != 0 && comp != 3)) { err = "only 24- and 32-bit BMP"; return nullptr; }
  size_t stride = ((size_t)w * bits / 8 + 3) & ~3;
  if (off + stride * h > len) { err = "the BMP is cut short"; return nullptr; }
  Scaler sc;
  uint8_t *rgb = (uint8_t *)heap_caps_malloc((size_t)w * 3, MALLOC_CAP_SPIRAM);
  if (!rgb || !sc.begin(w, h, err)) { free(rgb); if (!err.length()) err = "not enough memory"; return nullptr; }
  for (int y = 0; y < h; y++) {
    const uint8_t *s = d + off + stride * (topDown ? y : h - 1 - y);
    for (int x = 0; x < w; x++) {
      const uint8_t *q = s + x * (bits / 8);
      rgb[x * 3] = q[2]; rgb[x * 3 + 1] = q[1]; rgb[x * 3 + 2] = q[0];
    }
    sc.row(rgb);
  }
  free(rgb);
  return sc.finish(width);
}

uint16_t *decodePicture(const uint8_t *data, size_t len, uint16_t *width, String &err) {
  if (len >= 8 && !memcmp(data, "\x89PNG", 4)) return decodePng(data, len, width, err);
  if (len >= 3 && data[0] == 0xFF && data[1] == 0xD8) return decodeJpeg(data, len, width, err);
  if (len >= 2 && data[0] == 'B' && data[1] == 'M') return decodeBmp(data, len, width, err);
  err = "not a PNG, JPEG or BMP";
  return nullptr;
}
