// preview.cpp - draws every Focus screen on a computer, no board needed.
//
//   c++ -std=c++17 -O2 -o /tmp/focus-preview preview.cpp && /tmp/focus-preview out/
//
// Writes one 284 x 76 PPM per screen into the folder given (default ".").
// The same drawView() as on the board, so what you see is what it shows
// (the settings QR code is a grey square here).
#include <stdio.h>
#include <string>
#include "../ui.cpp"

static uint16_t buf[SW * SH];

static void save(const std::string &dir, const char *name) {
  std::string path = dir + "/" + name + ".ppm";
  FILE *f = fopen(path.c_str(), "wb");
  if (!f) { perror(path.c_str()); return; }
  fprintf(f, "P6\n%d %d\n255\n", SW, SH);
  for (int i = 0; i < SW * SH; i++) {
    uint16_t c = buf[i];
    int r = c >> 11, g = (c >> 5) & 63, b = c & 31;
    unsigned char px[3] = {(unsigned char)((r << 3) | (r >> 2)), (unsigned char)((g << 2) | (g >> 4)),
                           (unsigned char)((b << 3) | (b >> 2))};
    fwrite(px, 1, 3, f);
  }
  fclose(f);
}

static View base() {
  View v;
  v.mins = 25; v.today = 3; v.round = 2; v.rounds = 4;
  v.remainMs = (18 * 60 + 42) * 1000; v.totalMs = 25 * 60 * 1000;
  v.battery = 76; v.since = 9999;
  return v;
}

int main(int argc, char **argv) {
  std::string dir = argc > 1 ? argv[1] : ".";
  View v;

  v = base(); v.screen = SCR_READY; drawView(buf, v); save(dir, "01-ready");
  v = base(); v.screen = SCR_RUN; drawView(buf, v); save(dir, "02-focus");
  v = base(); v.screen = SCR_RUN; v.remainMs = 42000; v.t = 1000; drawView(buf, v); save(dir, "03-last-minute");
  v = base(); v.screen = SCR_RUN; v.paused = true; v.remainMs = (12 * 60 + 5) * 1000; drawView(buf, v); save(dir, "04-paused");
  v = base(); v.screen = SCR_DONE; drawView(buf, v); save(dir, "05-focus-done");
  v = base(); v.screen = SCR_RUN; v.phase = PH_BREAK; v.remainMs = (4 * 60 + 12) * 1000; v.totalMs = 300000; drawView(buf, v); save(dir, "06-break");
  v = base(); v.screen = SCR_RUN; v.phase = PH_LONG; v.remainMs = (11 * 60 + 30) * 1000; v.totalMs = 900000; v.round = 4; v.today = 4; drawView(buf, v); save(dir, "07-long-break");
  v = base(); v.screen = SCR_BRKDONE; v.phase = PH_BREAK; drawView(buf, v); save(dir, "08-break-over");
  v = base(); v.screen = SCR_TODAY; v.today = 7; drawView(buf, v); save(dir, "09-today");
  v = base(); v.screen = SCR_SLEEP; v.sleepLeft = 8; drawView(buf, v); save(dir, "10-sleep");
  v = base(); v.screen = SCR_BATTERY; v.battery = 8; drawView(buf, v); save(dir, "11-low-battery");
  v = base(); v.screen = SCR_BATTERY; v.battery = 34; v.charging = true; drawView(buf, v); save(dir, "12-charging");

  // screens the design does not have, in the same style
  v = base(); v.screen = SCR_TODAY; v.today = 7; v.t = 3000; drawView(buf, v); save(dir, "13-today-hint");
  v = base(); v.screen = SCR_TODAY; v.today = 5; v.line1 = "SUN"; v.line2 = "DEC 13"; drawView(buf, v); save(dir, "14-today-dated");
  v = base(); v.screen = SCR_SETUP; v.msg1 = "Join JogDeck-4F2A"; v.msg2 = "then scan again"; drawView(buf, v);
  for (int y = QR_Y; y < QR_Y + QR_SIZE; y++) for (int x = QR_X; x < QR_X + QR_SIZE; x++) buf[y * SW + x] = 0xC618;
  save(dir, "15-settings");
  v = base(); v.screen = SCR_SETUP; v.msg1 = "http://jogdeck.local"; v.msg2 = "192.168.1.23"; v.saved = true; drawView(buf, v);
  for (int y = QR_Y; y < QR_Y + QR_SIZE; y++) for (int x = QR_X; x < QR_X + QR_SIZE; x++) buf[y * SW + x] = 0xC618;
  save(dir, "16-settings-saved");
  v = base(); v.screen = SCR_WIFI; v.msg1 = "SETTING"; v.msg2 = "THE CLOCK"; v.t = 1300; drawView(buf, v); save(dir, "17-wifi");
  v = base(); v.screen = SCR_DONE; v.today = 8; v.nextLong = true; drawView(buf, v); save(dir, "18-done-long-next");
  v = base(); v.screen = SCR_RUN; v.rounds = 6; v.round = 3; drawView(buf, v); save(dir, "19-focus-6-rounds");
  v = base(); v.screen = SCR_RUN; v.hold = 500; drawView(buf, v); save(dir, "20-long-press");
  v = base(); v.screen = SCR_BRKDONE; v.phase = PH_LONG; v.mins = 30; drawView(buf, v); save(dir, "21-long-break-over");
  v = base(); v.screen = SCR_APPS; drawView(buf, v); save(dir, "22-apps");
  v = base(); v.screen = SCR_APPS; v.t = 3000; drawView(buf, v); save(dir, "23-apps-hint");
  v = base(); v.screen = SCR_SETUP; v.msg1 = "http://jogdeck.local"; v.msg2 = "192.168.1.23"; v.t = 3000; drawView(buf, v);
  for (int y = QR_Y; y < QR_Y + QR_SIZE; y++) for (int x = QR_X; x < QR_X + QR_SIZE; x++) buf[y * SW + x] = 0xC618;
  save(dir, "24-settings-apps-hint");
  printf("wrote 24 screens to %s\n", dir.c_str());
  return 0;
}
