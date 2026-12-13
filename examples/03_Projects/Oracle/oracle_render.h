// oracle_render.h - draws one Oracle screen into a 284 x 76 RGB565 buffer.
//
// A screen is described by a Scene (what is in the left panel, the window and
// the lamps); render() paints it in layers exactly as the design does:
// shell_bg, left panel, window skin + content (clipped), shell_fg, lamps.
// Plain C++ with no Arduino calls, so tools/preview.cpp can run it on a Mac.
#pragma once
#include <stdint.h>
#include <string.h>
#include <math.h>
#include "assets.h"

#define SCR_W 284
#define SCR_H 76
// The reel window, the left panel and the lamp column
#define WIN_X 72
#define WIN_Y 12
#define WIN_W 172
#define WIN_H 52
#define WIN_CX 158
#define LEFT_X 8
#define LEFT_CX 37
#define LAMP_X 262
static const int LAMP_Y[3] = {17, 36, 55};

// ── Drawing primitives ───────────────────────────────────────────────────────
struct Clip { int x0, y0, x1, y1; };          // x1, y1 exclusive
static uint16_t *g_fb = nullptr;
static Clip g_clip = {0, 0, SCR_W, SCR_H};

static inline void clipAll() { g_clip = {0, 0, SCR_W, SCR_H}; }
static inline void clipTo(int x, int y, int w, int h) {
  g_clip = {x < 0 ? 0 : x, y < 0 ? 0 : y, x + w > SCR_W ? SCR_W : x + w, y + h > SCR_H ? SCR_H : y + h};
}
static inline void pset(int x, int y, uint16_t c) {
  if (x >= g_clip.x0 && x < g_clip.x1 && y >= g_clip.y0 && y < g_clip.y1) g_fb[y * SCR_W + x] = c;
}
static void fillRect(int x, int y, int w, int h, uint16_t c) {
  int xa = x < g_clip.x0 ? g_clip.x0 : x, xb = x + w > g_clip.x1 ? g_clip.x1 : x + w;
  int ya = y < g_clip.y0 ? g_clip.y0 : y, yb = y + h > g_clip.y1 ? g_clip.y1 : y + h;
  for (int yy = ya; yy < yb; yy++)
    for (int xx = xa; xx < xb; xx++) g_fb[yy * SCR_W + xx] = c;
}
// Part of an image (sx, sy, w, h) at (x, y)
static void blitPart(const OImg &im, int sx, int sy, int w, int h, int x, int y) {
  for (int j = 0; j < h; j++) {
    int yy = y + j;
    if (yy < g_clip.y0 || yy >= g_clip.y1) continue;
    const uint16_t *src = im.px + (sy + j) * im.w + sx;
    uint16_t *dst = g_fb + yy * SCR_W;
    for (int i = 0; i < w; i++) {
      int xx = x + i;
      if (xx < g_clip.x0 || xx >= g_clip.x1) continue;
      uint16_t c = src[i];
      if (c != OKEY) dst[xx] = c;
    }
  }
}
static inline void blit(const OImg &im, int x, int y) { blitPart(im, 0, 0, im.w, im.h, x, y); }

// An image squeezed to width dw (nearest pixel), optionally turned 180 degrees
static void blitScaled(const OImg &im, int x, int y, int dw, bool rot180) {
  if (dw <= 0) return;
  for (int j = 0; j < im.h; j++)
    for (int i = 0; i < dw; i++) {
      int sx = (int)((i + 0.5f) * im.w / dw), sy = j;
      if (rot180) { sx = im.w - 1 - sx; sy = im.h - 1 - j; }
      uint16_t c = im.px[sy * im.w + sx];
      if (c != OKEY) pset(x + i, y + j, c);
    }
}
// An image turned by `ang` radians about (cx, cy); the image's own pivot is (px, py)
static void blitRotated(const OImg &im, int cx, int cy, int px, int py, float ang) {
  float c = cosf(ang), s = sinf(ang);
  int r = (int)ceilf(sqrtf((float)(im.w * im.w + im.h * im.h))) + 1;
  for (int dy = -r; dy <= r; dy++)
    for (int dx = -r; dx <= r; dx++) {
      float fx = dx + 0.5f, fy = dy + 0.5f;            // screen pixel centre, relative to the pivot
      int sx = (int)floorf(fx * c + fy * s) + px;      // back into the image
      int sy = (int)floorf(-fx * s + fy * c) + py;
      if (sx < 0 || sy < 0 || sx >= im.w || sy >= im.h) continue;
      uint16_t v = im.px[sy * im.w + sx];
      if (v != OKEY) pset(cx + dx, cy + dy, v);
    }
}

// ── Text (the design's Jersey 10 bitmap fonts) ───────────────────────────────
static inline const OGlyph &glyph(const OFont &f, char ch) {
  unsigned u = (unsigned char)ch;
  return f.g[(u >= 32 && u < 127) ? u - 32 : 0];
}
static int textW(const OFont &f, const char *s) {
  int w = 0;
  for (; *s; s++) w += glyph(f, *s).adv;
  return w;
}
static int textWn(const OFont &f, const char *s, int n) {
  int w = 0;
  for (int i = 0; i < n && s[i]; i++) w += glyph(f, s[i]).adv;
  return w;
}
// y is the top of the capitals. align: 'l', 'c' or 'r'
static int drawTextN(const OFont &f, const char *s, int n, int x, int y, uint16_t col, char align = 'l') {
  int w = textWn(f, s, n);
  float fx = align == 'c' ? x - w / 2.0f : align == 'r' ? x - w : x;
  x = (int)lroundf(fx);
  y -= f.capTop;
  for (int k = 0; k < n && s[k]; k++) {
    const OGlyph &g = glyph(f, s[k]);
    if (g.w > 1)
      for (int j = 0; j < f.h; j++) {
        const uint8_t *row = f.bits + j * f.stride;
        for (int i = 0; i < g.w; i++) {
          int ax = g.x + i;
          if (row[ax >> 3] & (0x80 >> (ax & 7))) pset(x + g.ox + i, y + j, col);
        }
      }
    x += g.adv;
  }
  return w;
}
static inline int drawText(const OFont &f, const char *s, int x, int y, uint16_t col, char align = 'l') {
  return drawTextN(f, s, 1 << 20, x, y, col, align);
}
// Word wrap: fills starts/lengths of up to maxLines lines, returns the count
static int wrapText(const OFont &f, const char *s, int maxw, int *st, int *len, int maxLines) {
  int n = 0, ls = -1, le = -1, i = 0;
  for (;;) {
    while (s[i] == ' ') i++;
    if (!s[i]) break;
    int ws = i;
    while (s[i] && s[i] != ' ') i++;
    if (ls < 0) { ls = ws; le = i; continue; }
    if (textWn(f, s + ls, i - ls) <= maxw) le = i;
    else {
      if (n < maxLines) { st[n] = ls; len[n] = le - ls; n++; }
      ls = ws; le = i;
    }
  }
  if (ls >= 0 && n < maxLines) { st[n] = ls; len[n] = le - ls; n++; }
  return n;
}

// ── The scene ────────────────────────────────────────────────────────────────
enum WinType : uint8_t { W_TITLE, W_WORDS, W_CARDS, W_FAN, W_TAROT, W_STICKS, W_STICKOUT, W_PAPER, W_ANSWER, W_MENU };
enum LeftType : uint8_t { L_NONE, L_ICON, L_CARD, L_STICK };

struct Scene {
  // left panel
  LeftType left = L_ICON;
  int icon = 0;                 // 0 DECIDE, 1 TAROT, 2 FORTUNE
  const char *label = nullptr;
  uint16_t labelColor = P_GOLD;
  int card = 0; bool cardRev = false;
  // window
  WinType win = W_TITLE;
  const OImg *skin = &IMG_skin_decide;
  const char *text = nullptr, *sub = nullptr;   // title / answer / tarot name / paper label
  const char *line = nullptr;                   // tarot reading or fortune line
  uint16_t color = P_ANSWER;
  const char *const *items = nullptr; int nItems = 0;   // words
  int pitch = 0, offset = 0, ghost = 0;
  int lift = 0; bool flip = false; int flipFace = -1; float flipSx = 1; bool flipRev = false;
  bool rev = false; float wipe = 1;
  int jit[9] = {0}; int dx = 0; int riseI = -1, riseDy = 0;
  float stickX = 0, stickRot = 0;
  float unroll = 1; bool flash = false;
  const char *const *menu = nullptr; int nMenu = 0;
  // frame
  bool tick = false, arrows = false;
  uint8_t lamps[3] = {0, 0, 0};  // 0 off, 1 gold, 2 red
  int sparkle = -1;
};

static void drawCard(int id, int x, int y, bool rev, float sx) {
  const OImg &im = id < 0 ? IMG_card_back : *TAROT_IMG[id];
  int w = (int)lroundf(32 * sx);
  if (w <= 0) return;
  int cx = (int)lroundf(x + 16 - w / 2.0f);
  blitScaled(im, cx, y, w, rev);
}
static void glowRect(int x, int y, int w, int h) {
  fillRect(x - 2, y - 2, w + 4, h + 4, P_GLOW);
  fillRect(x - 1, y - 1, w + 2, h + 2, P_GOLD_HI);
}
static inline int imod(int a, int n) { return ((a % n) + n) % n; }
static inline int ifloordiv(int a, int b) { return (int)floorf((float)a / b); }

static void winWords(const Scene &S) {
  int n = S.nItems, p = S.pitch, base = ifloordiv(S.offset, p);
  for (int k = base - 2; k <= base + 2; k++) {
    const char *it = S.items[imod(k, n)];
    int x = WIN_CX + (k * p - S.offset);
    bool near = abs(k * p - S.offset) < p * 0.35f;
    if (S.ghost) drawText(FONT_J30, it, x - 3, WIN_Y + 18, P_SH2, 'c');
    drawText(FONT_J30, it, x, WIN_Y + 18, near && !S.ghost ? P_INK : P_INK_DIM, 'c');
  }
}
static void winCards(const Scene &S) {
  const int p = 38;
  int base = ifloordiv(S.offset, p);
  for (int k = base - 3; k <= base + 3; k++) {
    int x = WIN_CX + (k * p - S.offset) - 16;
    bool center = abs(k * p - S.offset) < 1;
    if (center && S.lift) {
      float sx = S.flip ? S.flipSx : 1;
      int gw = (int)lroundf(32 * sx); if (gw < 2) gw = 2;
      glowRect(x + 16 - (int)lroundf(gw / 2.0f), WIN_Y + 2 - S.lift, gw, 48);
    }
    if (center && S.flip) drawCard(S.flipFace, x, WIN_Y + 2 - S.lift, S.flipRev, S.flipSx);
    else drawCard(-1, x, WIN_Y + 2 - (center ? S.lift : 0), false, 1);
  }
}
static void winTextBlock(const Scene &S, uint16_t nameCol, uint16_t lineCol) {
  int x = WIN_X + 6;
  drawText(FONT_J30, S.text, x, WIN_Y + 4, nameCol);
  int st[3], ln[3];
  int n = wrapText(FONT_J20, S.line, 160, st, ln, 3);
  for (int i = 0; i < n; i++) drawTextN(FONT_J20, S.line + st[i], ln[i], x, WIN_Y + 24 + i * 13, lineCol);
}
static const int STICK_UP[9] = {6, 2, 8, 0, 4, 1, 7, 3, 5};
static void winSticks(const Scene &S) {
  for (int i = 0; i < 9; i++) {
    int up = (S.riseI == i) ? S.riseDy : 0;
    int x = WIN_CX - 4 * 12 + i * 12 - 3 + S.dx;
    int top = WIN_Y + 6 + STICK_UP[i] + S.jit[i] - up;
    if (up) fillRect(x - 1, top - 1, 8, 46, P_GOLD_HI);
    blit(IMG_stick, x, top);
  }
  blit(IMG_cylinder, WIN_X + S.dx, WIN_Y + 31);
}
static void winMenu(const Scene &S) {
  const int p = 26;
  int base = (int)lroundf((float)S.offset / p);
  for (int k = base - 2; k <= base + 2; k++) {
    const char *name = S.menu[imod(k, S.nMenu)];
    int y = WIN_Y + 18 + (k * p - S.offset);
    bool on = abs(k * p - S.offset) < p / 2.0f;
    drawText(FONT_J30, name, WIN_CX, y, on ? P_GOLD_HI : P_GOLD_DIM, 'c');
  }
}

static void render(uint16_t *fb, const Scene &S) {
  g_fb = fb;
  clipAll();
  memcpy(fb, IMG_shell_bg.px, SCR_W * SCR_H * 2);
  // left panel
  if (S.left == L_CARD) drawCard(S.card, LEFT_CX - 16, 14, S.cardRev, 1);
  else if (S.left == L_STICK) {
    blit(IMG_stick, LEFT_X + 4, 16);
    if (S.label) drawText(FONT_J20, S.label, LEFT_X + 36, 33, P_GOLD, 'c');
  } else if (S.left == L_ICON) {
    blitPart(IMG_icons_mode, S.icon * 20, 0, 20, 20, LEFT_CX - 10, 15);
    if (S.label) drawText(FONT_J20, S.label, LEFT_CX, 44, S.labelColor, 'c');
  }
  // window
  clipTo(WIN_X, WIN_Y, WIN_W, WIN_H);
  blit(*S.skin, WIN_X, WIN_Y);
  switch (S.win) {
    case W_TITLE:
      if (S.sub) {
        drawText(FONT_J40, S.text, WIN_CX, WIN_Y + 9, S.color, 'c');
        drawText(FONT_J20, S.sub, WIN_CX, WIN_Y + 36, P_INK_DIM, 'c');
      } else if (S.text) drawText(FONT_J40, S.text, WIN_CX, WIN_Y + 15, S.color, 'c');
      break;
    case W_WORDS: winWords(S); break;
    case W_CARDS: winCards(S); break;
    case W_FAN:
      drawCard(-1, WIN_CX - 16 - 26, WIN_Y + 5, false, 1);
      drawCard(-1, WIN_CX - 16 + 26, WIN_Y + 5, false, 1);
      drawCard(-1, WIN_CX - 16, WIN_Y + 2, false, 1);
      break;
    case W_TAROT:
      clipTo(WIN_X, WIN_Y, (int)lroundf(WIN_W * S.wipe), WIN_H);
      winTextBlock(S, S.rev ? P_LAMP_R : P_GOLD_HI, P_CREAM);
      break;
    case W_STICKS: winSticks(S); break;
    case W_STICKOUT:
      blit(IMG_cylinder, WIN_X, WIN_Y + 31);
      blitRotated(IMG_stick, (int)lroundf(S.stickX), WIN_Y + 26, 3, 22, (float)M_PI / 2 * S.stickRot);
      break;
    case W_PAPER: {
      int ww = (int)lroundf(WIN_W * S.unroll);
      clipTo(WIN_X, WIN_Y, ww, WIN_H);
      blit(IMG_skin_paper, WIN_X, WIN_Y);
      winTextBlock(S, S.color, P_INK);
      clipTo(WIN_X, WIN_Y, WIN_W, WIN_H);
      if (S.unroll < 1) {
        fillRect(WIN_X + ww - 2, WIN_Y, 4, WIN_H, P_BAMBOO_DK);
        fillRect(WIN_X + ww - 1, WIN_Y, 2, WIN_H, P_BAMBOO);
      }
      break;
    }
    case W_ANSWER:
      if (!S.flash) {
        bool big = textW(FONT_J40, S.text) <= 160;
        drawText(big ? FONT_J40 : FONT_J30, S.text, WIN_CX, WIN_Y + (big ? 15 : 18), P_ANSWER, 'c');
      }
      break;
    case W_MENU: winMenu(S); break;
  }
  clipAll();
  blit(S.tick ? IMG_shell_fg_tick : IMG_shell_fg, 0, 0);
  // right column
  if (S.arrows) {
    blit(IMG_arrow_up, LAMP_X - 4, 14);
    blit(IMG_dot, LAMP_X - 2, 34);
    blit(IMG_arrow_down, LAMP_X - 4, 55);
  } else {
    for (int i = 0; i < 3; i++)
      if (S.lamps[i]) blit(S.lamps[i] == 2 ? IMG_lamp_red : IMG_lamp_on, LAMP_X - 7, LAMP_Y[i] - 7);
  }
  if (S.sparkle >= 0) {
    const int P[4][2] = {{WIN_X + 4, WIN_Y + 4}, {WIN_X + WIN_W - 13, WIN_Y + WIN_H - 13},
                         {WIN_X + WIN_W - 13, WIN_Y + 4}, {WIN_X + 4, WIN_Y + WIN_H - 13}};
    int f = S.sparkle % 4;
    for (int i = 0; i < 4; i++) blitPart(IMG_sparkle_strip, ((f + i) % 4) * 9, 0, 9, 9, P[i][0], P[i][1]);
  }
}
