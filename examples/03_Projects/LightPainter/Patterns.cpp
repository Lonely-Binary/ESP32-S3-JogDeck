#include "Patterns.h"
#include <JogDeckSettings.h>
#include "builtin.h"
#include "fonts.h"
#include "Canvas.h"

extern JogDeckSettings settings;            // LightPainter.ino

static const char *CACHE = "/lpcache";      // pictures made ready to paint
static const char *PICTURES = "/paint";     // where the page puts uploads

namespace patterns {

static std::vector<PatEntry> list;
static uint16_t *cur = nullptr;             // the loaded pattern
static int curIndex = -1;

int count() { return list.size(); }
PatEntry &at(int i) { return list[i]; }

static uint16_t *alloc(size_t pixels) {
  return (uint16_t *)heap_caps_malloc(pixels * 2, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
}

// ── words ───────────────────────────────────────────────────────────────────
// Colours across the width, as a few stops
struct Palette { uint8_t n; uint32_t stop[4]; };
static const Palette PALETTES[] = {
  {2, {0xFF2E88, 0xFF8A1F}},                       // Sunset (like HELLO)
  {3, {0x1FE5FF, 0x7A5CFF, 0xFF2EC4}},             // Neon
  {2, {0x38D9FF, 0x7A9CFF}},                       // Ice
  {3, {0xFFD21F, 0xFF7A1F, 0xFF2E2E}},             // Fire
  {0, {0}},                                        // Rainbow
  {1, {0xFFF4E0}},                                 // White
};

static uint32_t hsv(float h) {                    // full colour, h 0-1
  float r = fabsf(h * 6 - 3) - 1, g = 2 - fabsf(h * 6 - 2), b = 2 - fabsf(h * 6 - 4);
  auto c = [](float v) { return (uint32_t)(constrain(v, 0.f, 1.f) * 255); };
  return c(r) << 16 | c(g) << 8 | c(b);
}

static uint32_t paletteAt(int p, float t) {
  const Palette &pal = PALETTES[constrain(p, 0, 5)];
  if (pal.n == 0) return hsv(t * 0.83f);
  if (pal.n == 1) return pal.stop[0];
  float f = t * (pal.n - 1);
  int i = min((int)f, pal.n - 2);
  f -= i;
  uint32_t a = pal.stop[i], b = pal.stop[i + 1], out = 0;
  for (int s = 0; s < 24; s += 8) {
    float v = ((a >> s) & 255) * (1 - f) + ((b >> s) & 255) * f;
    out |= (uint32_t)v << s;
  }
  return out;
}

static uint8_t coverage(const Glyph &g, const uint8_t *bits, int x, int y) {
  if (x < 0 || y < 0 || x >= g.w || y >= g.h) return 0;
  uint8_t b = pgm_read_byte(bits + y * ((g.w + 1) / 2) + x / 2);
  return (x & 1) ? (b & 15) : (b >> 4);
}

// Words in big letters: one line, or two split at "/" (HAPPY/BIRTHDAY)
static uint16_t *renderWords(const String &text, int palette, uint16_t *width) {
  String lines[2];
  int slash = text.indexOf('/');
  int n = slash < 0 ? 1 : 2;
  lines[0] = slash < 0 ? text : text.substring(0, slash);
  if (n == 2) lines[1] = text.substring(slash + 1);
  const Font &f = F_PAINT;
  // letters as tall as the design's: 150 px for one line, 96 px each for two
  float scale = (n == 1 ? 150.f : 96.f) / f.cap;
  const int spacing = 10, margin = 40;
  int lineW[2] = {0, 0};
  for (int l = 0; l < n; l++) {
    lines[l].trim();
    for (char ch : lines[l]) {
      const Glyph *g = glyphOf(f, ch);
      if (g) lineW[l] += pgm_read_byte(&g->adv) * scale + spacing;
    }
  }
  int w = max(lineW[0], lineW[1]) + 2 * margin;
  w = constrain(w, 2 * margin + 1, PAT_MAX_W);
  uint16_t *buf = alloc((size_t)w * PAT_H);
  if (!buf) return nullptr;
  memset(buf, 0, (size_t)w * PAT_H * 2);
  int gap = 24;
  int blockH = n == 1 ? 150 : 96 * 2 + gap;
  for (int l = 0; l < n; l++) {
    int baseline = (PAT_H - blockH) / 2 + (n == 1 ? 150 : 96 + l * (96 + gap));
    float x = (w - lineW[l]) / 2.f + spacing / 2.f;
    for (char ch : lines[l]) {
      const Glyph *gp = glyphOf(f, ch);
      if (!gp) continue;
      Glyph g;
      memcpy_P(&g, gp, sizeof g);
      const uint8_t *bits = f.bits + g.at;
      int x0 = x + g.x * scale, y0 = baseline + g.y * scale;
      int gw = ceilf(g.w * scale) + 1, gh = ceilf(g.h * scale) + 1;
      for (int i = 0; i < gw; i++) {
        int ox = x0 + i;
        if (ox < 0 || ox >= w) continue;
        uint32_t rgb = paletteAt(palette, (float)ox / w);
        float sx = (i + 0.5f) / scale - 0.5f;
        int ix = floorf(sx);
        float fx = sx - ix;
        for (int j = 0; j < gh; j++) {
          int oy = y0 + j;
          if (oy < 0 || oy >= PAT_H) continue;
          float sy = (j + 0.5f) / scale - 0.5f;
          int iy = floorf(sy);
          float fy = sy - iy;
          float a = (coverage(g, bits, ix, iy) * (1 - fx) + coverage(g, bits, ix + 1, iy) * fx) * (1 - fy) +
                    (coverage(g, bits, ix, iy + 1) * (1 - fx) + coverage(g, bits, ix + 1, iy + 1) * fx) * fy;
          // sharpen the edge a little: the scaled-up letters would look soft
          a = constrain((a / 15.f - 0.5f) * 1.6f + 0.5f, 0.f, 1.f);
          if (a <= 0) continue;
          uint16_t &p = buf[(size_t)ox * PAT_H + oy];
          uint8_t r = ((rgb >> 16) & 255) * a, gg = ((rgb >> 8) & 255) * a, b = (rgb & 255) * a;
          uint16_t c = C565(r, gg, b);
          if (c > p) p = c;            // letters never overlap, but keep the brighter
        }
      }
      x += pgm_read_byte(&g.adv) * scale + spacing;
    }
  }
  *width = w;
  return buf;
}

// ── pictures ────────────────────────────────────────────────────────────────
struct CacheHead { char magic[4]; uint16_t width, pad; uint32_t srcSize, srcHash; };

static uint32_t hashOf(const String &s) {
  uint32_t h = 2166136261u;
  for (char c : s) h = (h ^ (uint8_t)c) * 16777619u;
  return h;
}

static String cachePath(const String &src) {
  char b[40];
  snprintf(b, sizeof b, "%s/%08lx.lpc", CACHE, (unsigned long)hashOf(src));
  return b;
}

static String nameOf(const String &path) {
  String n = path.substring(path.lastIndexOf('/') + 1);
  int dot = n.lastIndexOf('.');
  if (dot > 0) n = n.substring(0, dot);
  n.toUpperCase();
  n.replace('_', ' ');
  if (n.length() > 12) n = n.substring(0, 12);
  return n;
}

// Make the cache file for one upload. Returns its width, 0 if it failed.
static uint16_t prepare(fs::FS &fs, const String &src, const String &dst) {
  File in = fs.open(src, "r");
  if (!in) return 0;
  size_t len = in.size();
  uint32_t h = hashOf(src);
  File old = fs.open(dst, "r");
  if (old) {
    CacheHead hd;
    bool ok = old.read((uint8_t *)&hd, sizeof hd) == sizeof hd && !memcmp(hd.magic, "LPC1", 4) &&
              hd.srcSize == len && hd.srcHash == h;
    old.close();
    if (ok) return hd.width;
  }
  if (len > 6 * 1024 * 1024) {
    Serial.printf("picture %s: too big (%u bytes)\n", src.c_str(), (unsigned)len);
    return 0;
  }
  uint8_t *data = (uint8_t *)heap_caps_malloc(len, MALLOC_CAP_SPIRAM);
  if (!data) return 0;
  in.read(data, len);
  in.close();
  uint32_t t0 = millis();
  uint16_t w = 0;
  String err;
  uint16_t *pat = decodePicture(data, len, &w, err);
  free(data);
  if (!pat) {
    Serial.printf("picture %s: %s\n", src.c_str(), err.c_str());
    return 0;
  }
  File out = fs.open(dst, "w", true);
  CacheHead hd = {{'L', 'P', 'C', '1'}, w, 0, (uint32_t)len, h};
  bool ok = out && out.write((uint8_t *)&hd, sizeof hd) == sizeof hd &&
            out.write((uint8_t *)pat, (size_t)w * PAT_H * 2) == (size_t)w * PAT_H * 2;
  out.close();
  free(pat);
  if (!ok) {
    fs.remove(dst);
    Serial.printf("picture %s: no room to keep it\n", src.c_str());
    return 0;
  }
  Serial.printf("picture %s: %u columns, ready in %lu ms\n", src.c_str(), w, (unsigned long)(millis() - t0));
  return w;
}

// ── the list ────────────────────────────────────────────────────────────────
static void dropThumbs() {
  for (auto &e : list) free(e.thumb);
  list.clear();
  free(cur);
  cur = nullptr;
  curIndex = -1;
}

void rebuild(void (*progress)(int, int)) {
  dropThumbs();
  for (int i = 0; i < BUILTIN_COUNT; i++)
    list.push_back({BUILTIN[i].name, BUILTIN[i].kind, SRC_BUILTIN, i, "", BUILTIN[i].width, nullptr, 0});

  fs::FS &fs = settings.files();
  if (!fs.exists(CACHE)) fs.mkdir(CACHE);
  int pics = settings.fileCount("pictures");
  std::vector<String> keep;
  for (int i = 0; i < pics; i++) {
    if (progress) progress(i, pics);
    String src = settings.file("pictures", i), dst = cachePath(src);
    keep.push_back(dst.substring(dst.lastIndexOf('/') + 1));
    uint16_t w = prepare(fs, src, dst);
    if (w) list.push_back({nameOf(src), "PHOTO", SRC_PICTURE, i, dst, w, nullptr, 0});
  }
  if (progress) progress(pics, pics);
  // forget the cache of pictures that were deleted on the page
  File dir = fs.open(CACHE);
  std::vector<String> gone;
  for (File e = dir.openNextFile(); e; e = dir.openNextFile()) {
    String n = e.name();
    n = n.substring(n.lastIndexOf('/') + 1);
    if (std::find(keep.begin(), keep.end(), n) == keep.end()) gone.push_back(String(CACHE) + "/" + n);
  }
  dir.close();
  for (auto &g : gone) fs.remove(g);

  int words = settings.lines("words");
  for (int i = 0; i < words; i++) {
    String t = settings.line("words", i);
    String shown = t;
    shown.replace("/", " ");
    shown.toUpperCase();
    if (shown.length() > 12) shown = shown.substring(0, 12);
    list.push_back({shown, "WORDS", SRC_WORDS, i, "", 0, nullptr, 0});
    load(list.size() - 1);              // to know its width
  }
}

const uint16_t *load(int i) {
  if (i == curIndex && cur) return cur;
  free(cur);
  cur = nullptr;
  curIndex = -1;
  if (i < 0 || i >= count()) return nullptr;
  PatEntry &e = list[i];
  if (e.src == SRC_BUILTIN) {
    const BuiltinPattern &b = BUILTIN[e.index];
    cur = alloc((size_t)b.width * PAT_H);
    if (!cur) return nullptr;
    uint16_t *p = cur;
    const uint8_t *r = b.rle, *end = b.rle + pgm_read_dword(&b.col[b.width]);
    while (r < end) {
      int n = pgm_read_byte(r);
      uint16_t c = pgm_read_byte(r + 1) | pgm_read_byte(r + 2) << 8;
      for (int k = 0; k < n; k++) *p++ = c;
      r += 3;
    }
  } else if (e.src == SRC_PICTURE) {
    File f = settings.files().open(e.path, "r");
    CacheHead hd;
    if (!f || f.read((uint8_t *)&hd, sizeof hd) != sizeof hd) return nullptr;
    cur = alloc((size_t)hd.width * PAT_H);
    if (!cur) return nullptr;
    size_t want = (size_t)hd.width * PAT_H * 2;
    if (f.read((uint8_t *)cur, want) != want) { free(cur); cur = nullptr; return nullptr; }
    e.width = hd.width;
  } else {
    uint16_t w = 0;
    cur = renderWords(settings.line("words", e.index), settings.getInt("colors"), &w);
    if (!cur) return nullptr;
    e.width = w;
  }
  curIndex = i;
  return cur;
}

const uint16_t *thumb(int i, uint16_t *width) {
  if (i < 0 || i >= count()) return nullptr;
  PatEntry &e = list[i];
  if (!e.thumb) {
    const uint16_t *p = load(i);
    if (!p) return nullptr;
    int tw = max(1, (int)e.width * THUMB_H / PAT_H);
    e.thumb = alloc((size_t)tw * THUMB_H);
    if (!e.thumb) return nullptr;
    // average the pixels each preview pixel covers
    for (int tx = 0; tx < tw; tx++) {
      int x0 = tx * e.width / tw, x1 = max(x0 + 1, (tx + 1) * e.width / tw);
      for (int ty = 0; ty < THUMB_H; ty++) {
        int y0 = ty * PAT_H / THUMB_H, y1 = max(y0 + 1, (ty + 1) * PAT_H / THUMB_H);
        uint32_t r = 0, g = 0, b = 0, n = 0;
        for (int x = x0; x < x1; x++)
          for (int y = y0; y < y1; y++) {
            uint16_t c = p[(size_t)x * PAT_H + y];
            r += c >> 11; g += (c >> 5) & 63; b += c & 31; n++;
          }
        e.thumb[(size_t)tx * THUMB_H + ty] = (r / n) << 11 | (g / n) << 5 | (b / n);
      }
    }
    e.thumbW = tw;
  }
  *width = e.thumbW;
  return e.thumb;
}

}  // namespace patterns
