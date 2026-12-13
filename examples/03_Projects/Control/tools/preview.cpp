// Save every screen of Control as a picture, on a computer, without the board.
//
//   c++ -std=c++17 -I.. tools/preview.cpp ui.cpp -o /tmp/preview && /tmp/preview out/
//
// Writes one .ppm per screen (284 x 76) into the folder given.
#include <stdio.h>
#include <string>
#include "../ui.h"

static uint16_t fb[UI_W * UI_H];

static void save(const std::string &path) {
  FILE *f = fopen(path.c_str(), "wb");
  fprintf(f, "P6\n%d %d\n255\n", UI_W, UI_H);
  for (int i = 0; i < UI_W * UI_H; i++) {
    uint16_t c = fb[i];
    uint8_t px[3] = {(uint8_t)((c >> 8) & 0xF8), (uint8_t)((c >> 3) & 0xFC), (uint8_t)((c << 3) & 0xF8)};
    fwrite(px, 1, 3, f);
  }
  fclose(f);
}

int main(int argc, char **argv) {
  std::string dir = argc > 1 ? argv[1] : "./";
  UiState s;
  s.link = L_USB; s.battery = 80;
  const char *names[] = {"volume", "media", "scroll", "timeline", "slides"};

  for (int m = 0; m < MODE_COUNT; m++) {                 // 1. each mode, waiting
    s.screen = S_MODE; s.mode = m; s.act = A_NONE;
    uiRender(fb, s, 10000);
    save(dir + "idle_" + names[m] + ".ppm");
  }
  // 2. VOLUME up, frame by frame at 20 fps
  s.mode = M_VOLUME; s.act = A_UP; s.actAt = 10000; s.lastActAt = 10000; s.streak = 3; s.actFrom = 208;
  for (int t = 0; t <= 450; t += 50) {
    uiRender(fb, s, 10000 + t);
    char n[64]; snprintf(n, sizeof n, "volume_up_%03d.ppm", t);
    save(dir + n);
  }
  // key frames of the other actions and modes
  struct { int mode; Act act; int streak; const char *n; } keys[] = {
    {M_VOLUME, A_DOWN, 1, "volume_down"}, {M_VOLUME, A_PRESS, 0, "volume_press"},
    {M_VOLUME, A_UP, 9, "volume_hold"},
    {M_MEDIA, A_UP, 1, "media_up"}, {M_MEDIA, A_PRESS, 0, "media_press"},
    {M_SCROLL, A_DOWN, 2, "scroll_down"}, {M_TIMELINE, A_UP, 1, "timeline_up"},
    {M_SLIDES, A_UP, 1, "slides_up"}, {M_SLIDES, A_PRESS, 0, "slides_press"},
  };
  for (auto &k : keys) {
    s.mode = k.mode; s.act = k.act; s.streak = k.streak; s.actAt = 10000; s.lastActAt = 10000;
    uiRender(fb, s, 10000 + 150);
    save(dir + k.n + ".ppm");
  }
  s.act = A_PRESS; s.mode = M_VOLUME;
  uiRender(fb, s, 10000 + 30); save(dir + "volume_press_flash.ppm");

  // 3. the picker, still and moving
  s.act = A_NONE; s.screen = S_PICKER; s.mode = M_VOLUME; s.pick = 1; s.pickFrom = 1; s.pickTo = 1;
  s.pickAt = 0; s.screenAt = 0;
  uiRender(fb, s, 10000); save(dir + "picker.ppm");
  s.pickFrom = 0; s.pickAt = 10000;
  uiRender(fb, s, 10060); save(dir + "picker_moving.ppm");
  s.screenAt = 10000; s.pickFrom = 1;
  uiRender(fb, s, 10100); save(dir + "picker_enter.ppm");

  // 4-8. the other screens
  s.mode = M_VOLUME; s.screenAt = 10000;
  s.screen = S_LINKED; uiRender(fb, s, 10200); save(dir + "linked_usb.ppm");
  s.link = L_BLE; uiRender(fb, s, 10200); save(dir + "linked_ble.ppm");
  s.screen = S_PAIRING; s.link = L_NONE; uiRender(fb, s, 10800); save(dir + "pairing.ppm");
  s.screen = S_OFFLINE; uiRender(fb, s, 10800); save(dir + "offline.ppm");
  s.screen = S_STANDBY; uiRender(fb, s, 10800); save(dir + "standby.ppm");
  s.screen = S_SETUP; s.setup1 = "Join JogDeck-4F2A"; s.setup2 = "then open http://192.168.4.1"; uiRender(fb, s, 10800); save(dir + "setup.ppm");
  s.screen = S_LOWBATT; s.battery = 6; s.link = L_BLE; uiRender(fb, s, 11000); save(dir + "lowbatt.ppm");
  return 0;
}
