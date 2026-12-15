// ui.cpp - the "Color Block" look: big black type, and one block of the mode's
// colour that always sits against the wheel. Each push of the wheel makes the
// block bite out to the left, prints +1 in it, and springs back.
#include "ui.h"
#include <string.h>
#include <stdio.h>
#include "assets.h"

// ── Colours (from the design) ────────────────────────────────────────────────
static const uint32_t BG = 0x0E0E0F;    // screen background
static const uint32_t INK = 0x0E0E0F;   // dark marks on a colour block
static const uint32_t WHITE = 0xFFFFFF;
static const uint32_t GREY = 0x8C8C90;  // second line of text
static const uint32_t FAINT = 0x2C2C2F;
static const uint32_t RED = 0xFF3B30;

struct ModeInfo {
  const char *name, *hint;
  uint32_t color, dim, tint;     // block, its bar when not chosen, bright text
  const UiIcon *icon, *iconSmall;
  const char *up, *down, *press; // what each action says; nullptr = +1 / -1
  const char *pressHint;         // after PRESS in the second line
};

static const ModeInfo MODES[MODE_COUNT] = {
  {"VOLUME",   "UP LOUDER \xC2\xB7 PRESS MUTE",  0xFF5B2E, 0x4A2A22, 0xFF7A55,
   &IconVolume, &IconVolumeS, nullptr, nullptr, "MUTE", "MUTE"},
  {"MEDIA",    "UP NEXT \xC2\xB7 PRESS PLAY",    0x8B6CFF, 0x3A3346, 0xA891FF,
   &IconMedia, &IconMediaS, "NEXT", "PREV", "PLAY\nPAUSE", "PLAY"},
  {"SCROLL",   "UP SCROLLS \xC2\xB7 PRESS TOP",  0x2EC4FF, 0x22404C, 0x66D4FF,
   &IconScroll, &IconScrollS, nullptr, nullptr, "TOP", "TOP"},
  {"TIMELINE", "UP STEPS \xC2\xB7 PRESS PLAY",   0xFFC22E, 0x4A3E1E, 0xFFD066,
   &IconTimeline, &IconTimelineS, nullptr, nullptr, "PLAY\nPAUSE", "PLAY"},
  {"SLIDES",   "UP NEXT \xC2\xB7 PRESS BLANK",   0x3EDB8A, 0x1F4430, 0x6FE5A8,
   &IconSlides, &IconSlidesS, "NEXT", "BACK", "BLANK", "BLANK"},
};

// ── Pixels ───────────────────────────────────────────────────────────────────
static uint16_t *FB;

static inline uint16_t to565(uint32_t c) {
  return ((c >> 8) & 0xF800) | ((c >> 5) & 0x07E0) | ((c >> 3) & 0x001F);
}

static uint32_t mix(uint32_t a, uint32_t b, int t256) {   // t256 = 0 -> a, 256 -> b
  uint32_t out = 0;
  for (int sh = 0; sh <= 16; sh += 8) {
    int ca = (a >> sh) & 0xFF, cb = (b >> sh) & 0xFF;
    out |= (uint32_t)(ca + ((cb - ca) * t256 >> 8)) << sh;
  }
  return out;
}

static void fill(int x, int y, int w, int h, uint32_t color) {
  if (x < 0) { w += x; x = 0; }
  if (y < 0) { h += y; y = 0; }
  if (x + w > UI_W) w = UI_W - x;
  if (y + h > UI_H) h = UI_H - y;
  if (w <= 0 || h <= 0) return;
  uint16_t c = to565(color);
  for (int j = 0; j < h; j++) {
    uint16_t *p = FB + (y + j) * UI_W + x;
    for (int i = 0; i < w; i++) p[i] = c;
  }
}

// Lay a 4-bit alpha bitmap over what is there, in one colour.
// opacity 0 - 256.
static void blit4(const uint8_t *bits, int w, int h, int x0, int y0, uint32_t color, int opacity) {
  if (opacity <= 0) return;
  const int fr = (color >> 16) & 0xFF, fg = (color >> 8) & 0xFF, fbl = color & 0xFF;
  const int stride = (w + 1) / 2;
  for (int j = 0; j < h; j++) {
    int y = y0 + j;
    if (y < 0 || y >= UI_H) continue;
    const uint8_t *row = bits + j * stride;
    for (int i = 0; i < w; i++) {
      int x = x0 + i;
      if (x < 0 || x >= UI_W) continue;
      int a = (i & 1) ? row[i >> 1] & 0x0F : row[i >> 1] >> 4;
      if (!a) continue;
      a = a * 17 * opacity >> 8;              // 0 - 255
      uint16_t &d = FB[y * UI_W + x];
      if (a >= 250) { d = to565(color); continue; }
      int dr = (d >> 8) & 0xF8, dg = (d >> 3) & 0xFC, db = (d << 3) & 0xF8;
      dr += (fr - dr) * a / 255;
      dg += (fg - dg) * a / 255;
      db += (fbl - db) * a / 255;
      d = ((dr & 0xF8) << 8) | ((dg & 0xFC) << 3) | (db >> 3);
    }
  }
}

static void icon(const UiIcon &ic, int x, int y, uint32_t color, int opacity = 256) {
  blit4(ic.bits, ic.w, ic.h, x, y, color, opacity);
}

// ── Text ─────────────────────────────────────────────────────────────────────
static uint32_t nextCp(const char *&s) {
  uint8_t c = *s++;
  if (c < 0x80) return c;
  if ((c & 0xE0) == 0xC0) { uint32_t v = (c & 0x1F) << 6; return v | (*s++ & 0x3F); }
  uint32_t v = (c & 0x0F) << 12;
  v |= (*s++ & 0x3F) << 6;
  return v | (*s++ & 0x3F);
}

static const UiGlyph *glyph(const UiFont &f, uint32_t cp) {
  for (int i = 0; i < f.count; i++) if (f.g[i].cp == cp) return &f.g[i];
  return nullptr;
}

static int kern4(const UiFont &f, uint32_t a, uint32_t b) {
  for (int i = 0; i < f.nKern; i++) if (f.kern[i].a == a && f.kern[i].b == b) return f.kern[i].k4;
  return 0;
}

static int textWidth(const UiFont &f, const char *s) {
  int pen = 0; uint32_t prev = 0;
  while (*s) {
    uint32_t cp = nextCp(s);
    const UiGlyph *g = glyph(f, cp);
    if (!g) continue;
    if (prev) pen += kern4(f, prev, cp);
    pen += g->adv4;
    prev = cp;
  }
  return (pen + 2) / 4;
}

// Text whose line box starts at top, like CSS top + line-height
static int text(const UiFont &f, const char *s, int x, int top, uint32_t color, int opacity = 256) {
  int pen = x * 4; uint32_t prev = 0;
  const int base = top + f.baseline;
  while (*s) {
    uint32_t cp = nextCp(s);
    const UiGlyph *g = glyph(f, cp);
    if (!g) continue;
    if (prev) pen += kern4(f, prev, cp);
    if (g->w) blit4(f.bits + g->off, g->w, g->h, (pen + 2) / 4 + g->x, base + g->y, color, opacity);
    pen += g->adv4;
    prev = cp;
  }
  return (pen + 2) / 4 - x;
}

// ── Motion ───────────────────────────────────────────────────────────────────
static float clamp01(float t) { return t < 0 ? 0 : t > 1 ? 1 : t; }
static float easeOut(float t) { t = clamp01(t); float u = 1 - t; return 1 - u * u * u; }
static float easeInOut(float t) { t = clamp01(t); return t < .5f ? 4 * t * t * t : 1 - (-2 * t + 2) * (-2 * t + 2) * (-2 * t + 2) / 2; }

static const int SLAB_X = 208;          // the block, at rest: 208..283, full height
static const uint32_t T_OUT = 40, T_SETTLE = 310, T_BACK = 430, T_FADE = 380;

struct Motion { float left; float alpha; float dx; bool moving; };

// The design: out in under 50 ms, settle, back in by about 430 ms.
static Motion motion(const UiState &s, uint32_t now) {
  Motion m = {(float)SLAB_X, 0, 0, false};
  if (s.act == A_NONE) return m;
  uint32_t t = now - s.actAt;
  // a long run of pushes bites deeper, up to 20 pixels more
  int extra = (s.act == A_UP || s.act == A_DOWN) ? (s.streak > 5 ? 4 : s.streak - 1) * 5 : 0;
  float peak = 132 - extra, settle = peak + 8;
  if (t < T_OUT) {
    float k = clamp01((t + 20) / (float)T_OUT);     // first frame already moves
    m.left = s.actFrom + (peak - s.actFrom) * easeOut(k);
    m.alpha = k; m.dx = 16 * (1 - easeOut(k));
  } else if (t < T_SETTLE) {
    m.left = peak + (settle - peak) * easeOut((t - T_OUT) / (float)(T_SETTLE - T_OUT));
    m.alpha = 1;
  } else if (t < T_BACK) {
    m.left = settle + (SLAB_X - settle) * easeInOut((t - T_SETTLE) / (float)(T_BACK - T_SETTLE));
    m.alpha = 1 - clamp01((t - T_SETTLE) / (float)(T_FADE - T_SETTLE));
  } else {
    return m;
  }
  m.moving = true;
  return m;
}

float uiSlabLeft(const UiState &s, uint32_t now) { return motion(s, now).left; }

// ── Pieces shared by the screens ─────────────────────────────────────────────
static void modeBars(int active, bool allDim = false) {
  int x = 6;
  for (int i = 0; i < MODE_COUNT; i++) {
    bool on = i == active && !allDim;
    int w = on ? 14 : 8;
    fill(x, 68, w, 2, on ? MODES[i].color : MODES[i].dim);
    x += w + 3;
  }
}

// Bottom right of the dark side: the link and the battery
static void status(const UiState &s) {
  int right = 200;
  if (s.battery >= 0) {
    uint32_t c = s.charging ? WHITE : s.battery < 15 ? RED : GREY;
    fill(184, 65, 14, 1, c); fill(184, 72, 14, 1, c);
    fill(184, 65, 1, 8, c);  fill(197, 65, 1, 8, c);
    fill(198, 67, 2, 4, c);
    int w = (s.battery * 10 + 50) / 100;
    if (w < 1) w = 1;
    fill(186, 67, w, 4, c);
    right = 179;
  }
  const char *l = s.link == L_USB ? "USB" : s.link == L_BLE ? "BT" : nullptr;
  if (l) text(FontSmall, l, right - textWidth(FontSmall, l), 61, GREY);
}

static void blockWithIcon(uint32_t color, const UiIcon &ic, uint32_t iconColor, int opacity = 256) {
  fill(SLAB_X, 0, UI_W - SLAB_X, UI_H, color);
  icon(ic, 226, 22, iconColor, opacity);
}

// ── Screens ──────────────────────────────────────────────────────────────────
static bool drawMode(UiState &s, uint32_t now) {
  const ModeInfo &m = MODES[s.mode];
  fill(0, 0, UI_W, UI_H, BG);
  text(FontTitle, m.name, 6, 8, WHITE);

  // second line: the hint, or what just happened and how many times
  char line[40];
  bool recent = s.act != A_NONE && s.act != A_ENTER && now - s.lastActAt < 1500;
  if (recent && s.act == A_PRESS) {
    snprintf(line, sizeof line, "PRESS \xC2\xB7 %s", m.pressHint);
    text(FontSmall, line, 6, 46, m.tint);
  } else if (recent) {
    snprintf(line, sizeof line, "%s \xC3\x97%u", s.act == A_UP ? "UP" : "DOWN", s.streak);
    text(FontSmall, line, 6, 46, m.tint);
  } else {
    text(FontSmall, m.hint, 6, 46, GREY);
  }
  modeBars(s.mode);
  status(s);

  Motion mo = motion(s, now);
  int left = (int)(mo.left + 0.5f);
  uint32_t color = m.color;
  if (s.act == A_PRESS && now - s.actAt < 90)          // a press flashes
    color = mix(m.color, WHITE, (int)(140 * (1 - (now - s.actAt) / 90.0f)));
  fill(left, 0, UI_W - left, UI_H, color);

  // what the action says
  const char *word = nullptr;
  if (s.act == A_UP) word = m.up;
  else if (s.act == A_DOWN) word = m.down;
  else if (s.act == A_PRESS) word = m.press;
  int a = (int)(mo.alpha * 256);
  bool arrows = s.act == A_UP || s.act == A_DOWN;

  if (mo.moving && s.act != A_ENTER && !word) {
    // +1 / -1 beside the icon, as drawn in the design
    icon(*m.icon, 226, 22, INK);
    text(FontBig, s.act == A_UP ? "+1" : "\xE2\x88\x92" "1", 146 + (int)mo.dx, 12, INK, a);
  } else if (mo.moving && word) {
    // a word takes the icon's place
    icon(*m.icon, 226, 22, INK, 256 - a);
    int peak = (int)(132 - ((s.act == A_PRESS) ? 0 : (s.streak > 5 ? 4 : s.streak - 1) * 5));
    int l = peak + 6, r = arrows ? 260 : UI_W - 6;
    const char *nl = strchr(word, '\n');
    if (nl) {                                   // two short lines, in the smaller type
      char first[16];
      int n = nl - word < 15 ? nl - word : 15;
      memcpy(first, word, n); first[n] = 0;
      int w1 = textWidth(FontWord, first), w2 = textWidth(FontWord, nl + 1);
      text(FontWord, first, l + (r - l - w1) / 2 + (int)mo.dx, 14, INK, a);
      text(FontWord, nl + 1, l + (r - l - w2) / 2 + (int)mo.dx, 38, INK, a);
    } else {
      const UiFont &f = textWidth(FontTitle, word) <= r - l ? FontTitle : FontWord;
      int w = textWidth(f, word);
      text(f, word, l + (r - l - w) / 2 + (int)mo.dx, (UI_H - f.lineH) / 2, INK, a);
    }
  } else {
    icon(*m.icon, 226, 22, INK);
  }
  if (mo.moving && arrows) {
    if (s.act == A_UP) icon(IconChevUp, 264, 8, INK, a);
    else icon(IconChevDown, 264, 52, INK, a);
  }
  return mo.moving;
}

// The mode picker: colour cards in a row, the chosen one largest.
// Card position by distance d from the cursor, from the design at d = -1..2.
struct Card { float x, y, w, h, a; };
static const Card KEYS[] = {
  {100, 16, 0, 44, 0},     // d = -2  (gone)
  {116, 16, 14, 44, .6f},  // d = -1  a sliver of the one before
  {138, 4, 68, 68, 1},     // d =  0  the one you will get
  {214, 16, 44, 44, 1},    // d =  1
  {266, 16, 44, 44, 1},    // d =  2
  {318, 16, 44, 44, 1},    // d =  3  (off the edge)
};

static Card cardAt(float d) {
  if (d <= -2) return KEYS[0];
  if (d >= 3) return KEYS[5];
  int i = (int)(d + 2); if (i > 4) i = 4;
  float t = d + 2 - i;
  const Card &p = KEYS[i], &q = KEYS[i + 1];
  return {p.x + (q.x - p.x) * t, p.y + (q.y - p.y) * t, p.w + (q.w - p.w) * t,
          p.h + (q.h - p.h) * t, p.a + (q.a - p.a) * t};
}

float uiPickPos(const UiState &s, uint32_t now) {
  return s.pickFrom + (s.pickTo - s.pickFrom) * easeOut((now - s.pickAt) / 180.0f);
}

// The APPS card: light grey, with four small squares for an icon
static const uint32_t APPS_CARD = 0xD8D8DC;
static void appsIcon(int x, int y, int w, int h) {
  int sq = w >= 56 ? 12 : 8, gap = w >= 56 ? 6 : 4, size = 2 * sq + gap;
  int x0 = x + (w - size) / 2, y0 = y + (h - size) / 2;
  for (int j = 0; j < 2; j++)
    for (int i = 0; i < 2; i++) fill(x0 + i * (sq + gap), y0 + j * (sq + gap), sq, sq, INK);
}

static bool drawPicker(UiState &s, uint32_t now) {
  bool apps = s.pick == PICK_APPS;
  const char *name = apps ? "APPS" : MODES[s.pick].name;
  fill(0, 0, UI_W, UI_H, BG);
  // the cards start at x = 116: a long name drops to the smaller type, on the same baseline
  if (textWidth(FontTitle, name) <= 104) text(FontTitle, name, 6, 8, WHITE);
  else text(FontWord, name, 6, 8 + FontTitle.baseline - FontWord.baseline, WHITE);
  char line[24];
  if (apps) snprintf(line, sizeof line, "OVER WI-FI");
  else snprintf(line, sizeof line, "MODE %d / %d", s.pick + 1, MODE_COUNT);
  text(FontSmall, line, 6, 46, GREY);

  float k = easeOut((now - s.pickAt) / 180.0f);
  float p = uiPickPos(s, now);
  float enter = 3 * (1 - easeOut((now - s.screenAt) / 320.0f));   // the row slides in from the wheel
  bool moving = k < 1 || enter > 0;

  // farthest first, so the chosen card is on top
  float ds[PICK_COUNT];
  int order[PICK_COUNT];
  for (int i = 0; i < PICK_COUNT; i++) {
    float d = i - p;
    while (d < -2.5f) d += PICK_COUNT;
    while (d >= 2.5f) d -= PICK_COUNT;
    ds[i] = d + enter;
    order[i] = i;
  }
  for (int i = 0; i < PICK_COUNT; i++)
    for (int j = i + 1; j < PICK_COUNT; j++) {
      float ai = ds[order[i]] < 0 ? -ds[order[i]] : ds[order[i]];
      float aj = ds[order[j]] < 0 ? -ds[order[j]] : ds[order[j]];
      if (aj > ai) { int t = order[i]; order[i] = order[j]; order[j] = t; }
    }
  for (int n = 0; n < PICK_COUNT; n++) {
    int i = order[n];
    Card c = cardAt(ds[i]);
    if (c.w < 1 || c.a <= 0) continue;
    uint32_t col = mix(BG, i == PICK_APPS ? APPS_CARD : MODES[i].color, (int)(c.a * 256));
    int x = (int)(c.x + .5f), y = (int)(c.y + .5f), w = (int)(c.w + .5f), h = (int)(c.h + .5f);
    fill(x, y, w, h, col);
    if (w >= 30 && i == PICK_APPS) appsIcon(x, y, w, h);
    else if (w >= 30) {
      const UiIcon &ic = w >= 56 ? *MODES[i].icon : *MODES[i].iconSmall;
      icon(ic, x + (w - ic.w) / 2, y + (h - ic.h) / 2, INK);
    }
  }
  return moving;
}

// A message in the same layout: title, second line, and a block with an icon
static void message(const char *title, const char *sub, uint32_t subColor,
                    uint32_t block, const UiIcon &ic, uint32_t iconColor, int iconOpacity,
                    const UiState &s, bool bars) {
  fill(0, 0, UI_W, UI_H, BG);
  text(FontTitle, title, 6, 8, WHITE);
  text(FontSmall, sub, 6, 46, subColor);
  if (bars) modeBars(s.mode, false);
  status(s);
  blockWithIcon(block, ic, iconColor, iconOpacity);
}

bool uiRender(uint16_t *fb, UiState &s, uint32_t now) {
  FB = fb;
  const ModeInfo &m = MODES[s.mode];
  uint32_t t = now - s.screenAt;
  switch (s.screen) {
    case S_MODE:
      return drawMode(s, now);
    case S_PICKER:
      return drawPicker(s, now);
    case S_LINKED: {
      // the link's icon, then the mode's icon fades in over it
      float k = clamp01((t - 900) / 300.0f);
      message(s.link == L_BLE ? "BLUETOOTH" : "USB", "CONNECTED \xC2\xB7 READY", m.tint,
              m.color, s.link == L_BLE ? IconRadio : IconPlug, INK, (int)(256 * (1 - k)), s, true);
      icon(*m.icon, 226, 22, INK, (int)(256 * k));
      return t < 1300;
    }
    case S_PAIRING: {
      // the waves breathe while it waits
      int phase = (int)(t % 1600);
      int a = phase < 800 ? 96 + phase * 160 / 800 : 256 - (phase - 800) * 160 / 800;
      if (s.bonded) message("SEARCHING", "FOR YOUR COMPUTER", GREY, m.color, IconRadio, INK, a, s, true);
      else message("PAIRING", "LOOK FOR \"JogDeck\"", GREY, m.color, IconRadio, INK, a, s, true);
      return true;
    }
    case S_OFFLINE:
      message("OFFLINE", s.bleMode ? "NO COMPUTER IN RANGE" : "PLUG IN THE USB PORT", GREY,
              0x2A2A2E, IconUnplug, GREY, 256, s, true);
      return false;
    case S_LOWBATT: {
      // the block blinks twice, then stays
      bool off = t < 800 && (t / 200) % 2 == 1;
      message("BATTERY", "LOW \xC2\xB7 PLEASE CHARGE", RED, off ? (uint32_t)BG : RED,
              IconBattery, off ? RED : INK, 256, s, false);
      return t < 800;
    }
    case S_SETUP:
      fill(0, 0, UI_W, UI_H, BG);
      text(FontTitle, "SETUP", 6, 8, WHITE);
      text(FontSmall, s.setup1, 6, 44, m.tint);
      text(FontSmall, s.setup2, 6, 58, GREY);
      fill(SLAB_X, 0, UI_W - SLAB_X, UI_H, WHITE);   // the QR code goes here
      return false;
    case S_STANDBY: {
      fill(0, 0, UI_W, UI_H, BG);
      text(FontTitle, m.name, 6, 8, FAINT);
      fill(UI_W - 4, 0, 4, UI_H, m.color);
      return false;
    }
  }
  return false;
}
