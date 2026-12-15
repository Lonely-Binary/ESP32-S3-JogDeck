// Weather - now, 24 hours and 7 days for up to three cities, from Open-Meteo
/*
  Weather - a desk weather screen for JogDeck.

  Now, the next 24 hours, the next 7 days and the details (humidity, wind,
  sunrise and sunset, UV), for up to three places. Data from Open-Meteo, which
  is free and needs no key. It updates itself every 15 minutes and keeps the
  last weather when an update fails.

    Wheel up / down    change page: now -> 24 hours -> 7 days -> details
    Press              update now
    Hold               menu: change city, C / F, settings, apps

  Everything else is set on a web page: the first time, JogDeck opens its own
  Wi-Fi (scan the code on the screen); after that, at http://jogdeck.local.

  Board: ESP32S3 Dev Module, Flash 16MB, PSRAM OPI,
         Partition "16M Flash (3MB APP/9.9MB FATFS)"
  Libraries: LonelyBinaryJogDeck, ArduinoJson 7

  Design: "Pixel Instrument" - fonts Pixelify Sans and VT323 (SIL OFL 1.1).
  MIT License - Lonely Binary
*/
#define APP_VERSION "1.3.0"   // what changed: CHANGELOG.md
#include <LonelyBinaryJogDeck.h>
#include <JogDeckSettings.h>
#include <JogDeckApps.h>
#include <WiFi.h>
#include <time.h>
#include "ui.h"
#include "net.h"

JogDeckSettings settings("Weather", APP_VERSION);

static UiState  ui;
static Weather  wx[UI_MAX_CITIES];
static Place    places[UI_MAX_CITIES];
static uint32_t nextFetch[UI_MAX_CITIES];   // millis() of the next update, per city
static char     lastError[32] = "";
static uint32_t lastInput = 0;
static bool     redraw = true;
static bool     flushNext = false;   // send the next frame even if it looks the same (the Apps screen drew over it)

static const uint32_t RETRY_MS = 5 * 60 * 1000UL;   // after a failed update

// ── Settings ────────────────────────────────────────────────────────────────
static uint32_t everyMs() { return (uint32_t)settings.getInt("every") * 60000UL; }

// The places from the settings page. A place already looked up keeps its
// latitude and longitude (kept in flash as "p0".."p2").
static void loadPlaces() {
  int n = settings.lines("cities");
  if (n > UI_MAX_CITIES) n = UI_MAX_CITIES;
  ui.cities = 0;
  for (int i = 0; i < n; i++) {
    Place p;
    strlcpy(p.query, settings.line("cities", i).c_str(), sizeof p.query);
    String saved = settings.get((String("p") + i).c_str());      // query|name|lat|lon
    int a = saved.indexOf('|'), b = saved.indexOf('|', a + 1), c = saved.indexOf('|', b + 1);
    if (a > 0 && c > b && saved.substring(0, a) == p.query) {
      strlcpy(p.name, saved.substring(a + 1, b).c_str(), sizeof p.name);
      p.lat = saved.substring(b + 1, c).toFloat();
      p.lon = saved.substring(c + 1).toFloat();
      p.known = true;
    } else {
      String up = p.query;
      int comma = up.indexOf(',');
      if (comma > 0) up = up.substring(0, comma);
      up.trim(); up.toUpperCase();
      strlcpy(p.name, up.c_str(), 17);
    }
    if (strcmp(places[i].query, p.query) != 0) {   // a new place: forget its weather
      wx[i] = Weather();
      nextFetch[i] = 0;
    }
    places[i] = p;
    strlcpy(ui.city[i], p.name, sizeof ui.city[i]);
    ui.cities++;
  }
  for (int i = ui.cities; i < UI_MAX_CITIES; i++) { places[i] = Place(); wx[i] = Weather(); }
  long cur = settings.get("cur").toInt();
  ui.cityIdx = (cur >= 0 && cur < ui.cities) ? cur : 0;
}

static void savePlace(int i) {
  const Place &p = places[i];
  char v[96];
  snprintf(v, sizeof v, "%s|%s|%.4f|%.4f", p.query, p.name, p.lat, p.lon);
  settings.set((String("p") + i).c_str(), String(v));
}

static void loadLooks() {
  ui.fahrenheit = settings.getInt("units") == 1;
  ui.clock12 = settings.getInt("clock") == 0;
}

// ── Time ────────────────────────────────────────────────────────────────────
static bool clockSet() { return time(nullptr) > 1700000000; }

// Minutes after midnight at the place shown, or -1
static int localMinutes(const Weather &w) {
  if (!w.valid) return -1;
  if (!clockSet()) return w.updated;
  return (int)((((int64_t)time(nullptr) + w.utcOffset) % 86400) / 60);
}

// ── Screens ─────────────────────────────────────────────────────────────────
static Weather &cur() { return wx[ui.cityIdx]; }

static void showPages() {
  ui.screen = cur().valid ? S_PAGES : (lastError[0] && !netBusy() ? S_NODATA : S_BOOT);
  ui.wx = &cur();
  if (ui.screen == S_BOOT) {
    strlcpy(ui.line1, ui.cities ? ui.city[ui.cityIdx] : "WEATHER", sizeof ui.line1);
    strlcpy(ui.line2, !settings.online() ? "JOINING WI-FI" : places[ui.cityIdx].known ? "LOADING" : "FINDING THE PLACE",
            sizeof ui.line2);
  } else if (ui.screen == S_NODATA) {
    strlcpy(ui.line1, ui.cities ? ui.city[ui.cityIdx] : "NO CITY SET", sizeof ui.line1);
    snprintf(ui.line2, sizeof ui.line2, "%s - RETRY SOON", lastError);
  }
  redraw = true;
}

static void upper(char *dst, const char *src, size_t n) {
  size_t i = 0;
  for (; src[i] && i + 1 < n; i++) dst[i] = toupper((uint8_t)src[i]);
  dst[i] = 0;
}

// Setup (no Wi-Fi yet) or the settings address, from what JogDeckSettings says
static void showCode(Screen which) {
  ui.screen = which;
  String m1 = settings.message(1), m2 = settings.message(2);
  ui.line3[0] = 0;
  if (which == S_SETUP && m1.startsWith("Join ")) {
    strlcpy(ui.line1, "SET UP WI-FI", sizeof ui.line1);
    snprintf(ui.line2, sizeof ui.line2, "SCAN, OR JOIN \"%s\"", settings.apName());
  } else {
    // "Settings: 192.168.1.23" / "or jogdeck.local": the address as numbers, for
    // phones that cannot find jogdeck.local
    strlcpy(ui.line1, which == S_SETUP ? "SET UP WI-FI" : "SETTINGS", sizeof ui.line1);
    if (m1.startsWith("Settings: ")) m1 = "OPEN " + m1.substring(10);
    strlcpy(ui.line2, m1.c_str(), sizeof ui.line2);
    strlcpy(ui.line3, m2.c_str(), sizeof ui.line3);
  }
  upper(ui.line2, String(ui.line2).c_str(), sizeof ui.line2);
  upper(ui.line3, String(ui.line3).c_str(), sizeof ui.line3);
  redraw = true;
}

// ── Updates ─────────────────────────────────────────────────────────────────
static void fetch(int i) {
  if (i >= ui.cities || !settings.online()) return;
  if (netRequest(i, places[i])) {
    if (i == ui.cityIdx) { ui.status = ST_UPDATING; ui.statusAt = millis(); }
    if (i == ui.cityIdx && !wx[i].valid && (ui.screen == S_BOOT || ui.screen == S_NODATA || ui.screen == S_PAGES))
      showPages();
    redraw = true;
  }
}

static void takeResult() {
  static NetResult r;
  if (!netResult(r)) return;
  int i = r.city;
  if (i < 0 || i >= ui.cities || strcmp(places[i].query, r.place.query) != 0) return;   // settings changed meanwhile
  if (r.placeFound) {
    places[i] = r.place;
    strlcpy(ui.city[i], r.place.name, sizeof ui.city[i]);
    savePlace(i);
  }
  if (r.ok) {
    wx[i] = r.wx;
    lastError[0] = 0;
    nextFetch[i] = millis() + everyMs();
  } else {
    strlcpy(lastError, r.error, sizeof lastError);
    nextFetch[i] = millis() + RETRY_MS;
  }
  if (i == ui.cityIdx) {
    ui.status = r.ok ? ST_OK : (wx[i].valid ? ST_FAILED : ST_OK);
    if (ui.screen == S_PAGES || ui.screen == S_BOOT || ui.screen == S_NODATA) showPages();
  }
  Serial.printf("[wx] city %d %s: %s\n", i, places[i].name, r.ok ? "ok" : r.error);
  redraw = true;
}

// ── Light ───────────────────────────────────────────────────────────────────
static void lights(uint32_t ms) {
  static uint32_t lastAt = 0;
  static int lastBright = -1;
  static uint32_t lastRgb = 0xFFFFFFFF;
  Weather &w = cur();
  bool night = w.valid && !w.day;
  int b = settings.getInt(night ? "night" : "bright");
  if (b != lastBright) { JogDeck.brightness(b); lastBright = b; }
  uint8_t r = 0, g = 0, bl = 0;
  if (w.valid && settings.getBool("glow")) {
    uiColorOfWeather(w, ms, &r, &g, &bl);
    float k = night ? 0.06f : 0.25f;
    r *= k; g *= k; bl *= k;
  }
  uint32_t rgb = (r << 16) | (g << 8) | bl;
  if (rgb != lastRgb && ms - lastAt >= 20) { JogDeck.rgb(r, g, bl); lastRgb = rgb; lastAt = ms; }
}

// The sun comes up and goes down between updates too
static void followSun() {
  for (int i = 0; i < ui.cities; i++) {
    Weather &w = wx[i];
    int m = localMinutes(w);
    if (m < 0 || w.sunrise < 0 || w.sunset < 0) continue;
    bool day = m >= w.sunrise && m < w.sunset;
    if (day != w.day) { w.day = day; redraw = true; }
  }
}

// ── Input ───────────────────────────────────────────────────────────────────
static void slideTo(uint8_t page, int8_t dir) {
  ui.fromPage = ui.page;
  ui.page = page;
  ui.slideDir = dir;
  ui.slideAt = millis();
  redraw = true;
}

static void openMenu() {
  ui.screen = S_MENU;
  ui.menuIdx = ui.cityIdx < ui.cities ? ui.cityIdx : 0;
  ui.menuAt = millis();
  ui.slideDir = 0;
  redraw = true;
}

static void closeMenu() {
  ui.menuClosedAt = millis();
  ui.slideDir = 0;
  showPages();
}

static JogEvent simHeld = JOG_NONE;   // a held key from the serial debug (below)

// APPS in the menu: the Apps screen (update, or install another project) takes over the
// display and the wheel until the wheel is held; an install restarts JogDeck instead.
// Then back to the pages, drawn again from scratch.
static void openApps() {
  simHeld = JOG_NONE;
  JogDeckApps.open();
  simHeld = JOG_NONE;
  lastInput = millis();                   // the minute alone starts now
  ui.menuAt = ui.menuClosedAt = 0;        // no dimmed menu on the way out
  ui.slideDir = 0;
  showPages();
  flushNext = true;
}

static void onWheel(JogEvent e) {
  lastInput = millis();
  int n = uiMenuCount(ui);
  switch (ui.screen) {
    case S_PAGES:
      if (e == JOG_DOWN) slideTo((ui.page + 1) % PAGE_COUNT, +1);
      else if (e == JOG_UP) slideTo((ui.page + PAGE_COUNT - 1) % PAGE_COUNT, -1);
      else if (e == JOG_CENTER) fetch(ui.cityIdx);
      else if (e == JOG_HOLD) openMenu();
      break;
    case S_BOOT:
    case S_NODATA:
      if (e == JOG_CENTER) fetch(ui.cityIdx);
      else if (e == JOG_HOLD) openMenu();
      break;
    case S_MENU:
      if (e == JOG_DOWN) ui.menuIdx = (ui.menuIdx + 1) % n;
      else if (e == JOG_UP) ui.menuIdx = (ui.menuIdx + n - 1) % n;
      else if (e == JOG_HOLD) closeMenu();
      else if (e == JOG_CENTER) {
        if (ui.menuIdx < ui.cities) {               // a city
          ui.cityIdx = ui.menuIdx;
          settings.set("cur", (long)ui.cityIdx);
          ui.page = P_NOW;
          ui.status = ST_OK;
          closeMenu();
          if (!wx[ui.cityIdx].valid || millis() >= nextFetch[ui.cityIdx]) fetch(ui.cityIdx);
        } else if (ui.menuIdx == ui.cities) {        // C / F
          ui.fahrenheit = !ui.fahrenheit;
          settings.set("units", (long)(ui.fahrenheit ? 1 : 0));
        } else if (ui.menuIdx == ui.cities + 1) {    // the settings page
          showCode(S_SETTINGS);
        } else {                                     // APPS
          openApps();
        }
      }
      redraw = true;
      break;
    case S_SETTINGS:
      if (e == JOG_CENTER || e == JOG_HOLD) closeMenu();
      break;
    case S_SETUP:
      break;
  }
}

// ── Serial debug: the wheel, screenshots, test states ────────────────────────
//   u d c h       up, down, press, hold
//   U D           hold up / down (repeats like the wheel); any key lets go
//   shot          the framebuffer, raw RGB565
//   i             frame time, heap, PSRAM, network
//   type N        show weather type N (0-8) on the now page, -1 = real
//   night N       1 / 0 / -1
//   fail          the next update fails
//   r             update now
static uint32_t simNext = 0, frameUs = 0, frameMaxUs = 0;
static String   cmd;

static void shot() {
  Serial.printf("SHOT %d %d\n", UI_W, UI_H);
  Serial.write((const uint8_t *)JogDeck.display.framebuffer(), UI_W * UI_H * 2);
  Serial.print("\nEND\n");
}

static void info() {
  Weather &w = cur();
  Serial.printf("frame %lu us (max %lu), heap %u, psram %u, wifi %s %s, clock %s\n", (unsigned long)frameUs,
                (unsigned long)frameMaxUs, ESP.getFreeHeap(), ESP.getFreePsram(), settings.online() ? "on" : "off",
                WiFi.localIP().toString().c_str(), clockSet() ? "set" : "not set");
  Serial.printf("city %d/%d %s (%s) lat %.3f lon %.3f, screen %d page %d status %d, next update in %ld s\n",
                ui.cityIdx, ui.cities, places[ui.cityIdx].name, places[ui.cityIdx].query, places[ui.cityIdx].lat,
                places[ui.cityIdx].lon, ui.screen, ui.page, ui.status,
                (long)((int32_t)(nextFetch[ui.cityIdx] - millis()) / 1000));
  if (w.valid)
    Serial.printf("  %.1fC feels %.1f code %d cond %d %s hum %d wind %.0f/%d uv %.1f rise %d set %d upd %d start %d\n",
                  w.temp, w.feels, w.code, w.cond, w.day ? "day" : "night", w.humidity, w.wind, w.windDir, w.uv,
                  w.sunrise, w.sunset, w.updated, w.startHour);
  frameMaxUs = 0;
}

static JogEvent fromSerial() {
  uint32_t now = millis();
  while (Serial.available()) {
    char c = Serial.read();
    if (!cmd.length() && strchr("udchUDir", c)) {
      simHeld = JOG_NONE;
      switch (c) {
        case 'u': return JOG_UP;
        case 'd': return JOG_DOWN;
        case 'c': return JOG_CENTER;
        case 'h': return JOG_HOLD;
        case 'U': simHeld = JOG_UP;   simNext = now + 400; return JOG_UP;
        case 'D': simHeld = JOG_DOWN; simNext = now + 400; return JOG_DOWN;
        case 'i': info(); break;
        case 'r': fetch(ui.cityIdx); break;
      }
      continue;
    }
    if (c == '\n' || c == '\r') {
      cmd.trim();
      if (cmd == "shot") shot();
      else if (cmd.startsWith("type ")) { ui.forceCond = cmd.substring(5).toInt(); redraw = true; }
      else if (cmd.startsWith("night ")) { ui.forceNight = cmd.substring(6).toInt(); redraw = true; }
      else if (cmd == "fail") { netFailNext(); Serial.println("next update fails"); }
      cmd = "";
    } else if (cmd.length() < 24) {
      cmd += c;
    }
  }
  if (simHeld != JOG_NONE && (int32_t)(now - simNext) >= 0) { simNext = now + 120; return simHeld; }
  return JOG_NONE;
}

// ── Setup and loop ──────────────────────────────────────────────────────────
void setup() {
  Serial.begin(115200);
  JogDeck.display.setSpiHz(40000000);
  JogDeck.begin();
  JogDeckApps.begin(settings);  // hold the wheel UP at power-on: update, or install another project

  settings.list("cities", "Cities", "Melbourne",
                "Up to 3 places, one per line. When a name is shared, add the country code: Melbourne, AU");
  settings.choice("units", "Temperature", "Celsius (\xC2\xB0""C)|Fahrenheit (\xC2\xB0""F)", 0);
  settings.choice("clock", "Clock", "12 hour (3 PM)|24 hour (15:00)", 0);
  settings.number("every", "Update every (minutes)", 15, 5, 120);
  settings.number("bright", "Brightness (%)", 80, 5, 100);
  settings.number("night", "Brightness after sunset (%)", 40, 5, 100,
                  "The same as Brightness switches night dimming off");
  settings.toggle("glow", "The light on the back shows the weather", true);
  settings.load();
  loadPlaces();
  loadLooks();
  netBegin();

  ui.wx = &cur();
  showPages();                                 // "JOINING WI-FI"
  uiRender(JogDeck.display.framebuffer(), ui, millis());
  JogDeck.display.flush();

  settings.begin();
  if (settings.online()) configTime(0, 0, "pool.ntp.org", "time.google.com");
  lastInput = millis();
}

void loop() {
  uint32_t ms = millis();
  settings.loop();

  // Wi-Fi: the setup screen until it is joined
  static bool wasOnline = false;
  bool online = settings.online();
  if (online != wasOnline) {
    wasOnline = online;
    if (online) {
      configTime(0, 0, "pool.ntp.org", "time.google.com");
      if (ui.screen == S_SETUP) showPages();
    }
  }
  if (settings.setupOpen() && !online && ui.screen != S_SETUP) showCode(S_SETUP);
  if ((ui.screen == S_SETUP || ui.screen == S_SETTINGS) && settings.screenChanged()) {
    showCode(ui.screen);
  }
  if (ui.screen == S_SETUP && online) showPages();

  if (settings.changed()) {
    loadPlaces();
    loadLooks();
    for (int i = 0; i < UI_MAX_CITIES; i++)
      if (nextFetch[i] && nextFetch[i] > ms + everyMs()) nextFetch[i] = ms + everyMs();
    if (ui.screen != S_SETTINGS && ui.screen != S_SETUP) showPages();
    redraw = true;
  }

  takeResult();
  if (online && !netBusy() && ui.cities && (int32_t)(ms - nextFetch[ui.cityIdx]) >= 0) fetch(ui.cityIdx);

  JogEvent e = JogDeck.jog();
  if (e == JOG_NONE) e = fromSerial();
  if (e != JOG_NONE) onWheel(e);

  // left alone: back to "now"
  if ((int32_t)(millis() - lastInput) > 60000) {
    lastInput = millis();
    if (ui.screen == S_MENU || ui.screen == S_SETTINGS) closeMenu();
    else if (ui.screen == S_PAGES && ui.page != P_NOW) slideTo(P_NOW, -1);
  }
  static uint32_t sunAt = 0;
  if (ms - sunAt > 10000) { sunAt = ms; followSun(); }

  lights(ms);

  // draw: about 30 frames a second while something moves, and only when the
  // picture changed
  static uint32_t lastFrame = 0, lastHash = 0;
  if ((redraw || uiAnimating(ui, ms)) && ms - lastFrame >= 33) {
    lastFrame = ms;
    redraw = false;
    uint32_t t0 = micros();
    uint16_t *fb = JogDeck.display.framebuffer();
    ui.wx = &cur();
    uiRender(fb, ui, ms);
    if (ui.screen == S_SETUP || ui.screen == S_SETTINGS) settings.drawQr(1, 1, 74);
    uint32_t h = 2166136261u;
    const uint32_t *p = (const uint32_t *)fb;
    for (int i = 0; i < UI_W * UI_H / 2; i++) h = (h ^ p[i]) * 16777619u;
    if (h != lastHash || flushNext) { lastHash = h; flushNext = false; JogDeck.display.flush(); }
    frameUs = micros() - t0;
    if (frameUs > frameMaxUs) frameMaxUs = frameUs;
  }
  delay(1);
}
