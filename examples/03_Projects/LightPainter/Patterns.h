// Patterns.h - everything that can be painted: the 12 built in, the pictures
// uploaded from a phone, and the words typed on the settings page.
//
// A pattern is 284 pixels tall (the long side of the screen) and any width.
// In memory it is column after column, top pixel first: one column is what
// the screen shows at one moment of painting.
#pragma once
#include <Arduino.h>
#include <FS.h>

static const int PAT_H = 284;
static const int PAT_MAX_W = 3000;       // 25 s at 120 columns per second
static const int THUMB_H = 96;           // the preview in the menu

enum PatSource : uint8_t { SRC_BUILTIN, SRC_PICTURE, SRC_WORDS };

struct PatEntry {
  String name;          // shown in the menu, upper case
  String kind;          // TEXT, SHAPE, PIXEL, NAME, PHOTO, WORDS
  PatSource src;
  int index;            // built-in number, or line of the word list
  String path;          // a picture's cache file
  uint16_t width;       // in columns
  uint16_t *thumb;      // THUMB_H tall, column after column (PSRAM), or null
  uint16_t thumbW;
};

namespace patterns {

// Build the list again: built-ins, then pictures (made ready first, which can
// take a few seconds a picture: progress(done, total) is called meanwhile),
// then words.
void rebuild(void (*progress)(int done, int total));
int count();
PatEntry &at(int i);

// Load pattern i into PSRAM (column after column). Returns null when there is
// no memory or the file is gone. The buffer is kept until the next load().
const uint16_t *load(int i);
// The preview, made the first time it is asked for
const uint16_t *thumb(int i, uint16_t *width);

}  // namespace patterns

// ImageDecode.cpp: a PNG, JPEG or BMP file -> a pattern 284 pixels tall,
// column after column, in PSRAM (free() it). err says why not.
uint16_t *decodePicture(const uint8_t *data, size_t len, uint16_t *width, String &err);
