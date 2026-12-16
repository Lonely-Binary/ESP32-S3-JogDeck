// Render every AgentLight screen on a computer, without the board.
//
//   c++ -std=c++17 -O2 -I.. tools/preview.cpp Ui.cpp -o /tmp/al_preview && /tmp/al_preview out/
//
// Writes one .ppm per screen (284 x 76), with the design's sample sessions and
// the same moment of each motion as the design's overview.
#include <stdio.h>
#include <string.h>
#include <string>

#include "../Ui.h"

static uint16_t fb[UI_W * UI_H];
static std::string dir;

static void save(const char *name) {
  std::string path = dir + name + ".ppm";
  FILE *f = fopen(path.c_str(), "wb");
  if (!f) return;
  fprintf(f, "P6\n%d %d\n255\n", UI_W, UI_H);
  for (int i = 0; i < UI_W * UI_H; i++) {
    uint16_t c = fb[i];
    uint8_t r = (c >> 11) & 31, g = (c >> 5) & 63, b = c & 31;
    uint8_t p[3] = {(uint8_t)(r << 3 | r >> 2), (uint8_t)(g << 2 | g >> 4), (uint8_t)(b << 3 | b >> 2)};
    fwrite(p, 1, 3, f);
  }
  fclose(f);
}
static void fakeQr(int x0, int y0, int size) {     // stands in for settings.drawQr()
  const int n = 25, m = size / n, o = x0 + (size - n * m) / 2, p = y0 + (size - n * m) / 2;
  unsigned a = 7;
  for (int i = 0; i < n; i++)
    for (int j = 0; j < n; j++) {
      bool fin = (i < 8 && j < 8) || (i > n - 9 && j < 8) || (i < 8 && j > n - 9);
      bool on;
      if (fin) {
        int fx = i >= n - 7 ? i - (n - 7) : i, fy = j >= n - 7 ? j - (n - 7) : j;
        on = fx < 7 && fy < 7 && (fx == 0 || fx == 6 || fy == 0 || fy == 6 || (fx > 1 && fx < 5 && fy > 1 && fy < 5));
      } else { a = a * 1103515245u + 12345u; on = ((a >> 16) & 0x7fff) > 0x3fff * 1.04; }
      if (on)
        for (int y = 0; y < m; y++)
          for (int x = 0; x < m; x++) fb[(p + j * m + y) * UI_W + o + i * m + x] = 0;
    }
}

static UiSession demo(const char *project = "nebula-api", bool codex = false) {
  UiSession s;
  s.codex = codex;
  strcpy(s.project, project);
  s.elapsed = 252;
  s.ctx = 70;
  return s;
}

int main(int argc, char **argv) {
  dir = argc > 1 ? argv[1] : "./";
  UiView v;
  const char *longCmd = "RUN  rm -rf dist && npm run build -- --prod --sourcemap";

  UiSession w = demo();
  w.state = AG_WAITING;
  strcpy(w.text, longCmd);
  v.screen = UI_SESSION; v.s = &w;
  uiDraw(fb, v, 1250); save("01");
  w.dismissed = true;
  uiDraw(fb, v, 1250); save("01b");

  UiSession th = demo("orbit-web", true);
  th.state = AG_THINKING;
  strcpy(th.text, "Refactor the auth flow");
  v.s = &th;
  uiDraw(fb, v, 300); save("02");

  const char *verbs[3] = {"EDIT", "RUN", "READ"};
  const char *targets[3] = {"src/net/websocket_client.cpp", "npm test -- --watch=false", "lib/scheduler/queue.ts"};
  const char *names[3] = {"03a", "03b", "03c"};
  for (int i = 0; i < 3; i++) {
    UiSession k = demo();
    k.state = AG_WORKING;
    strcpy(k.verb, verbs[i]);
    strcpy(k.target, targets[i]);
    v.s = &k;
    uiDraw(fb, v, 300); save(names[i]);
  }

  UiSession d = demo();
  d.state = AG_DONE; d.elapsed = 408; d.files = 3; d.since = 0;
  v.s = &d;
  uiDraw(fb, v, 1000); save("04");
  for (int f = 0; f < 8; f++) { uiDraw(fb, v, f * 50); char nm[24]; snprintf(nm, sizeof nm, "04_anim_%d", f); save(nm); }

  UiSession e = demo();
  e.state = AG_ERROR; e.since = 0;
  strcpy(e.text, "npm test: 4 failing");
  v.s = &e;
  uiDraw(fb, v, 3000); save("05");

  v.screen = UI_IDLE;
  v.haveTime = true; v.hh = 11; v.mm = 20; strcpy(v.date, "WED 16 DEC");
  v.doneToday = 7; v.agentSecToday = 4320; v.longestSecToday = 1105;
  const char *rp[3] = {"JogDeck", "ESP32-S3-HUB75-RGB-Matrix", "design"};
  AgState rr[3] = {AG_DONE, AG_IDLE, AG_ERROR};
  uint32_t ra[3] = {190, 720, 3900};
  for (int i = 0; i < 3; i++) { strcpy(v.recent[i].project, rp[i]); v.recent[i].result = rr[i]; v.recent[i].ageSec = ra[i]; }
  v.recentCount = 3;
  uiDraw(fb, v, 0); save("06");
  v.quiet = true;
  uiDraw(fb, v, 0); save("06b");
  v.quiet = false;

  // the list with two at work (shown by itself), and an idle session picked with the wheel
  UiSession a1 = demo("JogDeck"), a2 = demo("ESP32-S3-HUB75-RGB-Matrix", true);
  a1.state = AG_WORKING; a1.elapsed = 266; strcpy(a1.verb, "EDIT"); strcpy(a1.target, "examples/03_Projects/AgentLight/Ui.cpp");
  a2.state = AG_THINKING; a2.elapsed = 41; strcpy(a2.text, "Make the scroll text smoother at 60 fps");
  v.screen = UI_LIST; v.rows[0] = &a1; v.rows[1] = &a2; v.rowCount = 2; v.cursor = 0;
  uiDraw(fb, v, 0); save("07c");
  UiSession id = demo("JogDeck");
  id.state = AG_IDLE; id.elapsed = 408; id.files = 3; strcpy(id.text, "Fix the idle screen");
  v.screen = UI_SESSION; v.s = &id;
  uiDraw(fb, v, 0); save("12");

  UiSession l1 = demo("nebula-api"), l2 = demo("orbit-web", true), l3 = demo("kite-cli"), l4 = demo("lumen-docs", true);
  l1.state = AG_WAITING; l1.elapsed = 252; strcpy(l1.text, "RUN  git push --force origin main");
  l2.state = AG_WORKING; l2.elapsed = 760; strcpy(l2.verb, "EDIT"); strcpy(l2.target, "src/auth/session.ts");
  l3.state = AG_THINKING; l3.elapsed = 65; strcpy(l3.text, "Add retry to the uploader");
  v.screen = UI_LIST;
  v.rows[0] = &l1; v.rows[1] = &l2; v.rows[2] = &l3; v.rowCount = 3; v.cursor = 0;
  uiDraw(fb, v, 0); save("07");
  UiSession e2 = demo("kite-cli");
  e2.state = AG_ERROR; e2.elapsed = 301; strcpy(e2.text, "API Error: rate limit");
  l4.state = AG_THINKING; l4.elapsed = 40;
  v.rows[1] = &e2; v.rows[2] = &l2; v.rows[3] = &l4; v.rowCount = 4; v.cursor = 2;
  uiDraw(fb, v, 0); save("07b");

  v.screen = UI_SETUP;
  strcpy(v.command, "curl 192.168.1.23:8080|sh");
  uiDraw(fb, v, 0);
  fakeQr(212, 4, 68);
  save("08");

  v.screen = UI_OFFLINE;
  strcpy(v.lastSeen, "last seen 14:02");
  uiDraw(fb, v, 0); save("09");

  UiSession w2 = demo();
  w2.state = AG_WAITING;
  strcpy(w2.text, "RUN  git push --force origin main");
  v.screen = UI_WAIT_V2; v.s = &w2;
  uiDraw(fb, v, 1250); save("10");

  static const char *items[] = {"PHONE SETTINGS", "SOUNDS", "QUIET HOURS", "BRIGHTNESS", "APPS"};
  static const char *values[] = {"", "ON", "22-08", "70%", ""};
  v.screen = UI_MENU; v.items = items; v.values = values; v.itemCount = 5; v.sel = 1;
  uiDraw(fb, v, 0); save("11");
  v.sel = 2;
  uiDraw(fb, v, 0); save("11b");

  // extra: a long path, a very long turn, a 1-row list
  UiSession k = demo();
  k.state = AG_WORKING; k.elapsed = 6100;
  strcpy(k.verb, "EDIT");
  strcpy(k.target, "/Users/someone/projects/nebula-api/src/components/settings/NotificationPreferencesPanel.tsx");
  v.screen = UI_SESSION; v.s = &k;
  uiDraw(fb, v, 0); save("x1_longpath");
  return 0;
}
