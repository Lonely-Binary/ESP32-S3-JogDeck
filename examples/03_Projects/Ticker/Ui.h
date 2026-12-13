// Ui.h - draws every Ticker screen into a 284 x 76 RGB565 framebuffer.
#pragma once
#include "Model.h"

#define SW 284
#define SH 76

// Draw the whole screen for this moment.
void uiDraw(uint16_t *fb, const Item *items, int count, const View &v);
// The width of one ticker cell, and of the whole loop of cells
int  uiCellWidth(const Item &it, const View &v);
int  uiStripWidth(const Item *items, int count, const View &v);
// The item whose cell is under x (for "show me this one" from the ticker)
int  uiItemAt(const Item *items, int count, const View &v, int x);
