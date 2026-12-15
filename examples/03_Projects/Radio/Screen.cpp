// Screen - the "Phosphor" look: the station name glows like a VFD tube, and
// the whole palette takes the colour of the station's genre.
//
// Everything is drawn into a 24-bit picture first, so glows and anti-aliased
// letters blend smoothly, and then turned into RGB565 with a little dither.
#include "Screen.h"
#include "Fonts.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define W SCREEN_W
#define H SCREEN_H

static const uint32_t BG    = 0x040908;
static const uint32_t WARN  = 0xFF7A5C;
static const uint32_t AMBER = 0xF5C77C;
static const uint32_t SETUP = 0x7CF5D0;
static const uint32_t BLACK = 0x000000;
static const uint32_t WHITE = 0xFFFFFF;

// Made once, on the heap (on JogDeck that is the PSRAM)
static uint32_t *canvas;            // 0xRRGGBB
static uint8_t  *mask;              // what is to glow
static uint16_t *blurRow;           // the mask blurred sideways, x 128

// ── Colour ───────────────────────────────────────────────────────────────────

// `amount` of c over base: the design's dim levels are mixed, not transparent
static uint32_t mix(uint32_t c, float amount, uint32_t base = BG) {
    uint32_t out = 0;
    for (int shift = 0; shift <= 16; shift += 8) {
        int a = (c >> shift) & 255, b = (base >> shift) & 255;
        int v = (int)lroundf(b + (a - b) * amount);
        out |= (uint32_t)(v < 0 ? 0 : v > 255 ? 255 : v) << shift;
    }
    return out;
}

static inline void blend(int x, int y, uint32_t c, int alpha) {
    if (x < 0 || y < 0 || x >= W || y >= H || alpha <= 0) return;
    uint32_t &p = canvas[y * W + x];
    if (alpha >= 255) { p = c; return; }
    uint32_t out = 0;
    for (int shift = 0; shift <= 16; shift += 8) {
        int a = (c >> shift) & 255, b = (p >> shift) & 255;
        out |= (uint32_t)(b + (a - b) * alpha / 255) << shift;
    }
    p = out;
}

static void rect(int x, int y, int w, int h, uint32_t c) {
    for (int j = y; j < y + h; j++)
        for (int i = x; i < x + w; i++)
            if (i >= 0 && j >= 0 && i < W && j < H) canvas[j * W + i] = c;
}

// ── Glow ─────────────────────────────────────────────────────────────────────
// Like CSS text-shadow / box-shadow "0 0 Npx": what is in the mask is blurred
// (Gaussian, sigma = N / 2) and laid down in the glow colour.

static int gx0, gy0, gx1, gy1;      // the part of the mask in use

static void glowStart() {
    gx0 = W; gy0 = H; gx1 = -1; gy1 = -1;
}

static void maskPixel(int x, int y, int a) {
    if (x < 0 || y < 0 || x >= W || y >= H) return;
    uint8_t &m = mask[y * W + x];
    if (a > m) m = a;
    if (x < gx0) gx0 = x;
    if (y < gy0) gy0 = y;
    if (x > gx1) gx1 = x;
    if (y > gy1) gy1 = y;
}

static void glowFinish(uint32_t color, float sigma, int cx0 = 0, int cx1 = W) {
    if (gx1 < 0) return;
    int r = (int)ceilf(sigma * 3);
    float k[16];
    float sum = 0;
    for (int i = -r; i <= r; i++) sum += k[i + r] = expf(-(float)(i * i) / (2 * sigma * sigma));
    for (int i = 0; i <= 2 * r; i++) k[i] /= sum;

    int ki[16];                     // in 1/256
    for (int i = 0; i <= 2 * r; i++) ki[i] = (int)lroundf(k[i] * 256);

    int x0 = gx0 - r < 0 ? 0 : gx0 - r, x1 = gx1 + r >= W ? W - 1 : gx1 + r;
    int y0 = gy0 - r < 0 ? 0 : gy0 - r, y1 = gy1 + r >= H ? H - 1 : gy1 + r;
    for (int y = gy0; y <= gy1; y++)
        for (int x = x0; x <= x1; x++) {
            int s = 0;
            for (int i = -r; i <= r; i++) {
                int xx = x + i;
                if (xx >= gx0 && xx <= gx1) s += mask[y * W + xx] * ki[i + r];
            }
            blurRow[y * W + x] = s >> 1;            // x 128
        }
    int cxa = x0 < cx0 ? cx0 : x0, cxb = x1 >= cx1 ? cx1 - 1 : x1;
    for (int y = y0; y <= y1; y++)
        for (int x = cxa; x <= cxb; x++) {
            int s = 0;
            for (int i = -r; i <= r; i++) {
                int yy = y + i;
                if (yy >= gy0 && yy <= gy1) s += blurRow[yy * W + x] * ki[i + r];
            }
            blend(x, y, color, s >> 15);
        }
    // Clear what we used
    for (int y = gy0; y <= gy1; y++) memset(mask + y * W + gx0, 0, gx1 - gx0 + 1);
}

static void rectGlow(int x, int y, int w, int h, uint32_t c, uint32_t glow) {
    glowStart();
    for (int j = y; j < y + h; j++)
        for (int i = x; i < x + w; i++) maskPixel(i, j, 255);
    glowFinish(glow, 1.5f);         // box-shadow: 0 0 3px
    rect(x, y, w, h, c);
}

// ── Text ─────────────────────────────────────────────────────────────────────

// From the top of the CSS line box to the baseline, as Chrome places them
static int baselineOf(const RFont &f) {
    if (&f == &FONT_BIG)   return 26;    // VT323 32px, line 32px
    if (&f == &FONT_HUGE)  return 41;    // VT323 56px, line 48px
    if (&f == &FONT_CLOCK) return 58;    // VT323 72px, line 72px
    return 11;                           // Silkscreen 12px, line 12px
}

static const RGlyph *glyphOf(const RFont &f, char ch) {
    const char *at = strchr(f.chars, ch);
    if (!at || !ch) at = strchr(f.chars, '?');
    if (!at) return nullptr;
    return &f.glyphs[at - f.chars];
}

static float textWidth(const RFont &f, const char *s) {
    float w = 0;
    for (; *s; s++) {
        const RGlyph *g = glyphOf(f, *s);
        if (g) w += g->adv16 / 16.0f;
    }
    return w;
}

// Draw (or, with toMask, put in the glow mask) a line of text. x/top as in the
// design's CSS; only columns cx0 .. cx1-1 are touched.
static void textPass(const RFont &f, float x, int top, const char *s, uint32_t c,
                     int cx0, int cx1, bool toMask) {
    int base = top + baselineOf(f);
    float pen = x;
    for (; *s; s++) {
        const RGlyph *g = glyphOf(f, *s);
        if (!g) continue;
        int gx = (int)lroundf(pen) + g->x, gy = base + g->y;
        const uint8_t *bits = f.bits + g->at;
        for (int j = 0; j < g->h; j++)
            for (int i = 0; i < g->w; i++) {
                int a = bits[j * g->w + i], px = gx + i;
                if (!a || px < cx0 || px >= cx1) continue;
                if (toMask) maskPixel(px, gy + j, a);
                else        blend(px, gy + j, c, a);
            }
        pen += g->adv16 / 16.0f;
    }
}

static void text(const RFont &f, float x, int top, const char *s, uint32_t c,
                 uint32_t glow = 0, float sigma = 1.0f, int cx0 = 0, int cx1 = W) {
    if (glow) {
        glowStart();
        textPass(f, x, top, s, c, cx0, cx1, true);
        glowFinish(glow, sigma, cx0, cx1);
    }
    textPass(f, x, top, s, c, cx0, cx1, false);
}

// Right-aligned in the box x .. x+w
static void textRight(const RFont &f, int x, int w, int top, const char *s, uint32_t c, uint32_t glow) {
    text(f, x + w - textWidth(f, s), top, s, c, glow);
}

// Text in a box w wide. If it does not fit, it waits 1.5 s, slides along at
// 30 px/s until its end shows, waits again and starts over.
static void scrollText(const RFont &f, int x, int top, int w, const char *s, uint32_t c,
                       uint32_t glow, uint32_t ms) {
    float tw = textWidth(f, s), off = 0;
    if (tw > w) {
        float travel = tw - w + 2;
        uint32_t slide = (uint32_t)(travel * 1000 / 30);
        uint32_t t = ms % (1500 + slide + 2000);
        off = t < 1500 ? 0 : t < 1500 + slide ? (t - 1500) * 30 / 1000.0f : travel;
    }
    text(f, x - off, top, s, c, glow, 1.0f, x, x + w);
}

// ── Bits of the design ───────────────────────────────────────────────────────

static float hsh(int i, int j) {
    uint32_t x = (uint32_t)(i + 1) * 73856093u ^ (uint32_t)(j + 7) * 19349663u;
    x = (x ^ (x >> 13)) * 1274126177u;
    return (x % 1000) / 1000.0f;
}

int slotX(int channel, int channels) {
    if (channels < 2) return 6 + 100;
    return 6 + (int)lroundf((channel - 1) * 200.0f / (channels - 1) / 4) * 4;
}

static float backOut(float p) {
    const float c1 = 2.2f, c3 = c1 + 1;
    return 1 + c3 * powf(p - 1, 3) + c1 * powf(p - 1, 2);
}

int cursorX(float from, int channel, int channels, float progress) {
    float p = progress < 0 ? 0 : progress > 1 ? 1 : progress, to = slotX(channel, channels);
    return (int)lroundf(from + (to - from) * backOut(p));
}

static void statusBar(const View &v, uint32_t C, uint32_t tk) {
    uint32_t D = mix(C, 0.6f);
    for (int i = 0; i < 4; i++)
        rect(214 + i * 3, 13 - (i * 2 + 3), 2, i * 2 + 3, i < v.wifiBars ? D : mix(C, 0.16f));

    uint32_t bc = v.lowBattery ? (tk % 10 < 6 ? WARN : mix(WARN, 0.3f)) : D;
    rect(228, 5, 11, 1, bc);
    rect(228, 11, 11, 1, bc);
    rect(228, 5, 1, 7, bc);
    rect(238, 5, 1, 7, bc);
    rect(239, 7, 1, 3, bc);
    int segs = v.lowBattery ? 1 : (v.battery + 33) / 34;
    if (segs < 1) segs = 1;
    if (segs > 3) segs = 3;
    if (v.charging && !v.lowBattery) segs = 1 + (tk / 10) % 3;      // filling up
    for (int k = 0; k < segs; k++) rect(230 + k * 3, 7, 2, 3, bc);

    text(FONT_SMALL, 244, 4, v.clock, D);
}

static void dial(uint32_t c, int channels, int cursor, const int *trail, const float *trailAmount, int trails) {
    uint32_t ghost = mix(c, 0.16f), slot = mix(c, 0.34f);
    for (int x = 6; x <= 206; x += 4) rect(x, 65, 3, 3, ghost);
    for (int p = 1; p <= channels; p++) rect(slotX(p, channels), 61, 3, 7, slot);
    rect(6, 71, 203, 1, ghost);
    for (int j = 0; j < trails; j++) rect(trail[j], 59, 3, 11, mix(c, trailAmount[j]));
    if (cursor >= 0) rectGlow(cursor, 59, 3, 11, c, mix(c, 0.7f));
}

// 12 columns of 8 segments. Unlit segments stay faintly lit, like VFD glass.
static void spectrum(uint32_t C, const int *levels, uint32_t onColor = 0) {
    uint32_t off = mix(C, 0.14f), top = mix(C, 0.65f, WHITE);
    for (int i = 0; i < 12; i++)
        for (int s = 0; s < 8; s++) {
            uint32_t c = off;
            if (s < levels[i]) c = onColor ? onColor : s >= 6 ? top : C;
            rect(218 + i * 5, 70 - s * 3, 4, 2, c);
        }
}

// ── The screens ──────────────────────────────────────────────────────────────

static void drawSetup(const View &v) {
    rect(1, 1, 74, 74, WHITE);             // the quiet box; the code goes on it
    text(FONT_SMALL, 84, 5, v.setupTop ? v.setupTop : "NO WI-FI", AMBER);
    text(FONT_BIG, 83, 20, v.setupBig ? v.setupBig : "SCAN TO SET UP", SETUP, mix(SETUP, 0.6f));
    text(FONT_SMALL, 84, 56, v.setupLine ? v.setupLine : "", mix(SETUP, 0.7f), 0, 1.0f, 84, 280);
}

// APPS: the settings screen's colours, without the code
static void drawApps() {
    text(FONT_SMALL, 6, 5, "UPDATE, OR INSTALL ANOTHER", AMBER);
    text(FONT_BIG, 5, 20, "APPS", SETUP, mix(SETUP, 0.6f));
    text(FONT_SMALL, 6, 56, "PRESS TO OPEN   HOLD TO GO BACK", mix(SETUP, 0.7f));
}

static void drawNight(const View &v, uint32_t C, uint32_t tk) {
    rect(0, 0, W, H, BLACK);
    text(FONT_CLOCK, 6, 2, v.clock, mix(C, 0.32f, BLACK));
    for (int i = 0; i < 3; i++) {
        int h = 1 + (int)lroundf(2.5f + 2.5f * sinf(tk * 0.15f + i * 1.1f));
        for (int k = 0; k < 5; k++)
            rect(262 + i * 5, 68 - k * 3, 4, 2, k < h ? mix(C, 0.28f, BLACK) : mix(C, 0.08f, BLACK));
    }
    char ch[4];
    snprintf(ch, sizeof(ch), "%02d", v.channel);
    text(FONT_SMALL, 222, 6, ch, mix(C, 0.2f, BLACK));
}

void drawScreen(const View &v, uint16_t *px) {
    if (!canvas) {
        canvas = (uint32_t *)malloc(W * H * sizeof(uint32_t));
        mask = (uint8_t *)calloc(W * H, 1);
        blurRow = (uint16_t *)malloc(W * H * sizeof(uint16_t));
        if (!canvas || !mask || !blurRow) return;
    }
    const uint32_t C = v.color, tk = v.ms / 50;      // the design ticks at 20 per second
    const Mode m = v.mode;
    char line[64];

    rect(0, 0, W, H, BG);
    if (m == MODE_SETUP) drawSetup(v);
    else if (m == MODE_APPS) drawApps();
    else if (m == MODE_NIGHT) drawNight(v, C, tk);
    else {
        statusBar(v, C, tk);

        // Top line
        uint32_t topColor = mix(C, 0.7f);
        snprintf(line, sizeof(line), "CH %02d/%02d  %s", v.channel, v.channels, v.genre);
        if (m == MODE_PAUSE) snprintf(line, sizeof(line), "PAUSED");
        if (m == MODE_TUNE) {
            snprintf(line, sizeof(line), "%s CH %02d", v.direction < 0 ? "PREV <<" : "NEXT >>", v.channel);
            topColor = C;
        }
        if (m == MODE_VOLUME) { snprintf(line, sizeof(line), "VOLUME"); topColor = C; }
        if (m == MODE_FAIL) {
            snprintf(line, sizeof(line), "CH %02d/%02d  NO SIGNAL", v.channel, v.channels);
            topColor = WARN;
        }
        if (m == MODE_LOW) { snprintf(line, sizeof(line), "LOW BATTERY"); topColor = WARN; }
        text(FONT_SMALL, 6, 4, line, topColor);

        // Bottom: the dial, or the volume steps
        if (m == MODE_VOLUME) {
            int lit = (int)lroundf(v.volume / 4.0f);
            for (int i = 0; i < 25; i++) {
                int h = 4 + (int)lroundf(i * 0.32f);
                rect(6 + i * 8, 70 - h, 6, h, i < lit ? C : mix(C, 0.16f));
            }
        } else {
            int cursor = slotX(v.channel, v.channels), trail[2];
            float amount[2] = {0.25f, 0.5f};
            int trails = 0;
            if (m == MODE_TUNE) {
                float p = v.progress < 0 ? 0 : v.progress > 1 ? 1 : v.progress;
                float from = v.cursorFrom, to = slotX(v.channel, v.channels);
                cursor = (int)lroundf(from + (to - from) * backOut(p));
                float p1 = p - 0.12f < 0 ? 0 : p - 0.12f, p0 = p - 0.24f < 0 ? 0 : p - 0.24f;
                trail[0] = (int)lroundf(from + (to - from) * backOut(p0));
                trail[1] = (int)lroundf(from + (to - from) * backOut(p1));
                trails = 2;
            }
            bool blink = (m == MODE_CONNECT || m == MODE_FAIL) && tk % 10 >= 5;
            dial(m == MODE_FAIL ? WARN : C, v.channels, blink ? -1 : cursor, trail, amount, trails);
        }

        // Right: spectrum, pause sign, scanner, countdown, battery or volume
        int levels[12] = {0};
        if (m == MODE_PLAY) {
            for (int i = 0; i < 12; i++) levels[i] = (int)lroundf(v.bands[i]);
            spectrum(C, levels);
        } else if (m == MODE_TUNE) {
            for (int i = 0; i < 12; i++) levels[i] = (int)(hsh(i, tk) * 9);
            spectrum(C, levels, mix(C, 0.55f));
        } else if (m == MODE_PAUSE) {
            spectrum(C, levels);
            rectGlow(237, 48, 8, 23, C, mix(C, 0.6f));
            rectGlow(252, 48, 8, 23, C, mix(C, 0.6f));
        } else if (m == MODE_CONNECT) {
            spectrum(C, levels);
            int k = tk % 22, col = k < 12 ? k : 22 - k;
            for (int d = -1; d <= 1; d++) {
                int c = col + d;
                if (c < 0 || c > 11) continue;
                for (int s = 2; s < 6; s++) rect(218 + c * 5, 70 - s * 3, 4, 2, d == 0 ? C : mix(C, 0.45f));
            }
        } else if (m == MODE_FAIL) {
            snprintf(line, sizeof(line), "%d", v.countdown);
            textRight(FONT_HUGE, 226, 54, 22, line, WARN, mix(WARN, 0.6f));
        } else if (m == MODE_LOW) {
            rect(228, 48, 44, 2, WARN);
            rect(228, 70, 44, 2, WARN);
            rect(228, 48, 2, 24, WARN);
            rect(270, 48, 2, 24, WARN);
            rect(272, 55, 4, 10, WARN);
            if (tk % 10 < 6) rectGlow(233, 53, 7, 14, WARN, mix(WARN, 0.6f));
        } else if (m == MODE_VOLUME) {
            snprintf(line, sizeof(line), "%d", v.volume);
            textRight(FONT_HUGE, 226, 54, 24, line, C, mix(C, 0.6f));
        }

        // Third line
        const int y3 = 46;
        if (m == MODE_TUNE) {
            snprintf(line, sizeof(line), "TUNING %.*s", (int)(1 + tk % 4), "....");
            text(FONT_SMALL, 6, y3, line, mix(C, 0.5f));
        } else if (m == MODE_CONNECT) {
            const char *word = v.connectWord ? v.connectWord : "BUFFERING";
            text(FONT_SMALL, 6, y3, word, mix(C, 0.7f));
            int x = 86, end = 206, w = 6 + (int)textWidth(FONT_SMALL, word) + 8;
            if (w > x) x = w;
            int segs = (end - x) / 5;
            if (segs > 24) segs = 24;
            int lit = (v.buffered * segs + 50) / 100;
            for (int i = 0; i < segs; i++) rect(x + i * 5, y3 + 2, 3, 6, i < lit ? C : mix(C, 0.16f));
        } else if (m == MODE_FAIL) {
            snprintf(line, sizeof(line), "SKIPPING TO CH %02d", v.nextChannel);
            text(FONT_SMALL, 6, y3, line, WARN);
        } else if (m == MODE_LOW) {
            snprintf(line, sizeof(line), "%d%%  PLUG IN TO CHARGE", v.battery);
            text(FONT_SMALL, 6, y3, line, WARN);
        } else if (m == MODE_VOLUME) {
            // the volume steps are here
        } else if (v.track && v.track[0]) {
            scrollText(FONT_SMALL, 6, y3, 200, v.track, mix(C, m == MODE_PAUSE ? 0.4f : 0.72f), 0, v.ms);
        } else {
            bool paused = m == MODE_PAUSE, on = v.ms % 800 < 500;
            rect(6, y3 + 3, 4, 4, paused ? mix(C, 0.3f) : on ? C : mix(C, 0.3f));
            text(FONT_SMALL, 13, y3, "ON AIR", mix(C, paused ? 0.4f : 0.72f));
            float sum = 0;
            for (int i = 0; i < 12; i++) sum += v.bands[i];
            int lit = paused ? 0 : (int)lroundf(sum / 96 * 26 + 3);
            uint32_t top = mix(C, 0.65f, WHITE);
            for (int i = 0; i < 26; i++)
                rect(74 + i * 5, y3 + 2, 3, 6, i < lit ? (i >= 22 ? top : C) : mix(C, 0.16f));
        }

        // The station name, last, so its glow lies over everything
        uint32_t glow = mix(C, 0.6f);
        if (m == MODE_TUNE) {
            float p = v.progress < 0 ? 0 : v.progress > 1 ? 1 : v.progress;
            const char *noise = "#?/%=+*<>";
            char out[40];
            int n = 0;
            for (; v.name[n] && n < 39; n++) {
                float r = hsh(n, tk);
                if (v.name[n] == ' ' || r < p * 1.25f - 0.1f) out[n] = v.name[n];
                else out[n] = r > 0.85f ? ' ' : noise[(int)(hsh(tk, n) * 9)];
            }
            out[n] = 0;
            text(FONT_BIG, 5, 14, v.name, mix(C, 0.22f));
            text(FONT_BIG, 5, 14, out, C, glow);
            // Scanlines, and a tear that jumps every frame
            for (int y = 14; y < 46; y += 2)
                for (int x = 4; x < 280; x++) blend(x, y, BLACK, 115);
            int tear = (int)(hsh(tk, 99) * 20) + 18;
            for (int y = tear; y < tear + 2; y++)
                for (int x = 0; x < W; x++) blend(x, y, mix(C, 0.35f), 153);
        } else {
            float amount = m == MODE_PAUSE ? 0.5f : m == MODE_VOLUME ? 0.3f : m == MODE_FAIL ? 0.35f : 1;
            int width = (m == MODE_VOLUME || m == MODE_FAIL || m == MODE_LOW) ? 210 : 276;
            scrollText(FONT_BIG, 5, 14, width, v.name, amount < 1 ? mix(C, amount) : C,
                       amount < 1 ? 0 : glow, v.ms);
        }
    }

    // To RGB565, with a 4 x 4 ordered dither so glows do not band
    static const int8_t bayer[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            uint32_t c = canvas[y * W + x];
            int d = bayer[(y & 3) * 4 + (x & 3)];
            int r = ((c >> 16) & 255) + (d - 8) / 2;     // +-4: half a 5-bit step
            int g = ((c >> 8) & 255) + (d - 8) / 4;      // +-2: half a 6-bit step
            int b = (c & 255) + (d - 8) / 2;
            r = r < 0 ? 0 : r > 255 ? 255 : r;
            g = g < 0 ? 0 : g > 255 ? 255 : g;
            b = b < 0 ? 0 : b > 255 ? 255 : b;
            px[y * W + x] = (uint16_t)((r >> 3) << 11 | (g >> 2) << 5 | (b >> 3));
        }
}
