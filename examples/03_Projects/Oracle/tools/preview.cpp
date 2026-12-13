// preview.cpp - draws the design's 18 overview screens with oracle_render.h on a Mac,
// so they can be compared with the design pixel by pixel.
//   c++ -std=c++17 -O2 -I.. preview.cpp -o /tmp/preview && /tmp/preview <out-dir>
#include <stdio.h>
#include <stdlib.h>
#include <string>
#include "../oracle_render.h"
#include "../content.h"

static uint16_t fb[SCR_W * SCR_H];

static void save(const std::string &path) {
  FILE *f = fopen(path.c_str(), "wb");
  fprintf(f, "P6 %d %d 255\n", SCR_W, SCR_H);
  for (int i = 0; i < SCR_W * SCR_H; i++) {
    uint16_t c = fb[i];
    uint8_t r = (c >> 11) << 3, g = ((c >> 5) & 63) << 2, b = (c & 31) << 3;
    fputc(r | r >> 5, f); fputc(g | g >> 6, f); fputc(b | b >> 5, f);
  }
  fclose(f);
}

int main(int argc, char **argv) {
  std::string out = argc > 1 ? argv[1] : ".";
  const OSetDef &L = BUILTIN[0];
  int pL = 0;
  for (int i = 0; i < L.n; i++) { int w = textW(FONT_J30, L.items[i]); if (w > pL) pL = w; }
  pL += 34;
  const char *menu[] = {"LUNCH", "YES OR NO", "DICE", "WHO'S UP", "TAROT", "FORTUNE"};
  auto icon = [](int i, const char *l) { Scene s; s.left = L_ICON; s.icon = i; s.label = l; return s; };
  auto shot = [&](const char *name, const Scene &s) { render(fb, s); save(out + "/" + name + ".ppm"); };
  { Scene s = icon(0, "LUNCH"); s.win = W_TITLE; s.text = "LUNCH"; s.sub = "6 CHOICES"; s.lamps[0] = 1; shot("01_idle_decide", s); }
  { Scene s = icon(1, "TAROT"); s.win = W_FAN; s.skin = &IMG_skin_tarot; s.lamps[1] = 1; shot("02_idle_tarot", s); }
  { Scene s = icon(2, "FORTUNE"); s.win = W_STICKS; s.skin = &IMG_skin_fortune; s.lamps[2] = 1; shot("03_idle_fortune", s); }
  { Scene s = icon(0, "LUNCH"); s.win = W_WORDS; s.items = L.items; s.nItems = L.n; s.pitch = pL; s.offset = (int)lroundf(pL * 2.4f); s.ghost = 1;
    s.lamps[0] = s.lamps[1] = s.lamps[2] = 1; s.tick = true; shot("04_decide_fast", s); }
  { Scene s = icon(0, "LUNCH"); s.win = W_WORDS; s.items = L.items; s.nItems = L.n; s.pitch = pL; s.offset = (int)lroundf(pL * 3.62f);
    s.lamps[1] = s.lamps[2] = 1; shot("05_decide_slowing", s); }
  { Scene s = icon(0, "LUNCH"); s.win = W_WORDS; s.items = L.items; s.nItems = L.n; s.pitch = pL; s.offset = pL * 4 - 9;
    s.lamps[2] = 1; shot("06_decide_prestop", s); }
  { Scene s = icon(0, "PICKED"); s.win = W_ANSWER; s.text = "TACOS"; s.lamps[0] = s.lamps[1] = s.lamps[2] = 1; s.sparkle = 1; shot("07_decide_reveal", s); }
  { Scene s = icon(1, "TAROT"); s.win = W_CARDS; s.skin = &IMG_skin_tarot; s.offset = 57; s.lamps[0] = s.lamps[1] = s.lamps[2] = 1; s.tick = true; shot("08_tarot_shuffle", s); }
  { Scene s = icon(1, "TAROT"); s.win = W_CARDS; s.skin = &IMG_skin_tarot; s.offset = 76; s.lift = 3; s.lamps[0] = s.lamps[1] = s.lamps[2] = 1; shot("09_tarot_draw", s); }
  { Scene s = icon(1, "TAROT"); s.win = W_CARDS; s.skin = &IMG_skin_tarot; s.offset = 76; s.lift = 3; s.flip = true; s.flipFace = 17; s.flipSx = .45f;
    s.lamps[0] = s.lamps[1] = s.lamps[2] = 1; shot("10_tarot_flip", s); }
  { Scene s; s.left = L_CARD; s.card = 17; s.win = W_TAROT; s.skin = &IMG_skin_tarot; s.text = TAROT[17].name; s.line = TAROT[17].up;
    s.lamps[0] = s.lamps[1] = s.lamps[2] = 1; shot("11_tarot_upright", s); }
  { Scene s; s.left = L_CARD; s.card = 18; s.cardRev = true; s.win = W_TAROT; s.skin = &IMG_skin_tarot; s.text = TAROT[18].name; s.line = TAROT[18].rev; s.rev = true;
    s.lamps[0] = s.lamps[1] = s.lamps[2] = 2; shot("12_tarot_reversed", s); }
  { Scene s = icon(2, "FORTUNE"); s.win = W_STICKS; s.skin = &IMG_skin_fortune; int j[9] = {1, -2, 0, 2, -1, 1, -2, 2, 0};
    memcpy(s.jit, j, sizeof j); s.dx = 2; s.lamps[0] = s.lamps[2] = 1; shot("13_fortune_shake", s); }
  { Scene s = icon(2, "FORTUNE"); s.win = W_STICKS; s.skin = &IMG_skin_fortune; s.riseI = 4; s.riseDy = 14; s.lamps[0] = s.lamps[1] = s.lamps[2] = 1; shot("14_fortune_drop", s); }
  { Scene s; s.left = L_STICK; s.label = "No.27"; s.win = W_PAPER; s.skin = &IMG_skin_fortune; s.text = FORTUNE[0].label; s.line = FORTUNE[0].lines[0];
    s.color = FORTUNE[0].color; s.unroll = .55f; s.lamps[0] = s.lamps[1] = s.lamps[2] = 1; shot("15_fortune_unroll", s); }
  { Scene s; s.left = L_STICK; s.label = "No.27"; s.win = W_PAPER; s.skin = &IMG_skin_fortune; s.text = FORTUNE[0].label; s.line = FORTUNE[0].lines[0];
    s.color = FORTUNE[0].color; s.lamps[0] = s.lamps[1] = s.lamps[2] = 1; s.sparkle = 2; shot("16_fortune_result", s); }
  { Scene s = icon(1, "MODE"); s.win = W_MENU; s.skin = &IMG_skin_menu; s.menu = menu; s.nMenu = 6; s.offset = 4 * 26 - 8; s.arrows = true; shot("17_mode_switch", s); }
  { Scene s; s.left = L_STICK; s.label = "No.4"; s.win = W_PAPER; s.skin = &IMG_skin_fortune; s.text = FORTUNE[4].label; s.line = FORTUNE[4].lines[0];
    s.color = FORTUNE[4].color; s.lamps[2] = 2; shot("18_fortune_bad", s); }
  // stick flying out, half way (no design screen; for a look)
  { Scene s = icon(2, "FORTUNE"); s.win = W_STICKOUT; s.skin = &IMG_skin_fortune; s.stickX = WIN_CX - 48 + 4 * 12 + 0.5f * 130; s.stickRot = 0.5f; shot("x_stick_out", s); }
  return 0;
}
