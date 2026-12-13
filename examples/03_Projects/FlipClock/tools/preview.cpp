// Render FlipClock frames on a computer, without the board.
//
//   c++ -std=c++17 -O2 -I.. tools/preview.cpp clock_ui.cpp -o /tmp/flip_preview && /tmp/flip_preview out/ [stepMs]
//
// Writes still.ppm, still4.ppm and flip_NNN.ppm: 10:08:59 -> 10:09:00, one
// frame every stepMs (default 20, about the board's frame time).
#include <stdio.h>
#include <stdlib.h>
#include <string>

#include "../clock_ui.h"

static uint16_t fb[UI_W * UI_H];

static void save(const std::string &path) {
  FILE *f = fopen(path.c_str(), "wb");
  fprintf(f, "P6\n%d %d\n255\n", UI_W, UI_H);
  for (int i = 0; i < UI_W * UI_H; i++) {
    uint16_t c = fb[i];
    uint8_t r = (c >> 11) & 31, g = (c >> 5) & 63, b = c & 31;
    uint8_t px[3] = {(uint8_t)(r << 3 | r >> 2), (uint8_t)(g << 2 | g >> 4), (uint8_t)(b << 3 | b >> 2)};
    fwrite(px, 1, 3, f);
  }
  fclose(f);
}

int main(int argc, char **argv) {
  std::string dir = argc > 1 ? argv[1] : "./";
  int step = argc > 2 ? atoi(argv[2]) : 20;
  static FlipUi ui;
  if (!ui.begin(malloc)) return 1;
  const uint8_t wrap[6] = {3, 10, 6, 10, 6, 10};
  uint8_t a[6] = {1, 0, 0, 8, 5, 9};
  ui.set(a);
  ui.dots(4, 0);
  ui.info("SUN 13 DEC 2026", "SYDNEY  UTC+11", 0, 3, 8);
  ui.render(fb, 1000);
  save(dir + "still.ppm");

  uint8_t b[6] = {1, 0, 0, 9, 0, 0};
  uint32_t t0 = 2000;
  ui.show(b, t0);
  for (int i = 0; i * step <= 900; i++) {
    ui.render(fb, t0 + i * step);
    char nm[32]; snprintf(nm, sizeof nm, "flip_%03d.ppm", i);
    save(dir + nm);
  }

  // zone change: riffle to 23:09:00 London
  uint8_t c[6] = {2, 3, 0, 9, 0, 0};
  t0 = 5000;
  ui.show(c, t0, true, wrap);
  ui.dots(4, 1);
  ui.info("SAT 12 DEC 2026", "LONDON  UTC+0", t0, 3, 8);
  for (int i = 0; i * 40 <= 2000; i++) {
    ui.render(fb, t0 + i * 40);
    char nm[32]; snprintf(nm, sizeof nm, "zone_%03d.ppm", i);
    save(dir + nm);
  }

  ui.setSeconds(false);
  uint8_t d[4] = {2, 3, 0, 9};
  ui.set(d);
  ui.render(fb, 9000);
  save(dir + "still4.ppm");
  return 0;
}
