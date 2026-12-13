// Canvas.h - the menu is drawn upright: JogDeck held with the wheel on top,
// so the screen is 76 wide and 284 tall. present() turns it into the
// landscape framebuffer of JogDeck.display and sends it.
#pragma once
#include <Arduino.h>
#include "fonts.h"

static const int PW = 76, PH = 284;          // the upright screen
static const int SW = 284, SH = 76;          // the framebuffer (landscape)

// RGB565 from 8-bit channels
constexpr uint16_t C565(uint8_t r, uint8_t g, uint8_t b) {
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}

// The design's colours
static const uint16_t COL_BG     = C565(0, 4, 0);
static const uint16_t COL_AMBER  = C565(248, 180, 64);
static const uint16_t COL_AMBER2 = C565(232, 164, 64);    // PRESS AGAIN
static const uint16_t COL_DIM    = C565(152, 108, 40);    // secondary text
static const uint16_t COL_DIMMER = C565(56, 40, 16);      // tracks, idle dots
static const uint16_t COL_FAINT  = C565(48, 36, 8);       // HOLD=EXIT
static const uint16_t COL_CREAM  = C565(248, 244, 224);   // main text
static const uint16_t COL_RED    = C565(248, 56, 48);
static const uint16_t COL_REDDIM = C565(56, 20, 16);
static const uint16_t COL_DOT    = C565(168, 116, 40);

namespace canvas {

extern uint16_t px[PH][PW];

void clear(uint16_t c = COL_BG);
void rect(int x, int y, int w, int h, uint16_t c);
// Four L-shaped corners of a box, arms `arm` long and 2 pixels thick
void corners(int x0, int y0, int x1, int y1, int arm, uint16_t c);
// A raw RGB565 picture (or one frame of a strip `stride` pixels wide)
void image(int x, int y, int w, int h, const uint16_t *src, int stride);
// A picture coded as runs of [count, lo, hi], row after row
void imageRle(int x, int y, int w, int h, const uint8_t *rle);
// Text. y is the top of the capital letters.
int  textWidth(const Font &f, const char *s);
void text(const Font &f, int x, int y, const char *s, uint16_t c);
void textCentered(const Font &f, int y, const char *s, uint16_t c);
// Rotate into the landscape framebuffer of JogDeck.display (no flush)
void render();
// render() and flush()
void present();

}  // namespace canvas

// One glyph of a font, for the painted text
const Glyph *glyphOf(const Font &f, char ch);
