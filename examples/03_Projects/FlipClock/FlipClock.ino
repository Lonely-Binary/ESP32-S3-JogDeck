// FlipClock - a split-flap clock with world time zones, set over Wi-Fi
//
// Six white flap cards (HH MM SS) that really flip, and under them the date,
// the city and its UTC offset. Time comes from the internet (NTP), with the
// summer-time rules of each city.
//
// Wheel:  UP / DOWN    the next or previous city (the cards riffle to its time)
//         press        seconds on / off
//         hold         the settings menu (see menu.ino): alarm, cities, date and
//                      time, 12 / 24 hour, seconds, brightness, night dimming,
//                      the phone page's QR code, and Apps (update or install over Wi-Fi)
//         while the alarm rings: press to stop it, UP / DOWN to snooze 9 minutes
// The same settings are on the phone page too (http://jogdeck.local).
// The flips can make a sound (four to pick from, off at first), at their own volume.
// Hold the wheel IN while JogDeck starts to open the setup Wi-Fi (JogDeck-XXXX).
//
// Board: ESP32-S3 DevKitC N16R8. Tools: Flash Size 16MB, PSRAM OPI PSRAM,
// Partition Scheme "16M Flash (3MB APP/9.9MB FATFS)".
// Font: Noto Sans (SIL Open Font License 1.1).
#define APP_VERSION "1.5.0"   // what changed: CHANGELOG.md
#include <LonelyBinaryJogDeck.h>
#include <JogDeckApps.h>
#include <JogDeckSettings.h>
#include <time.h>
#include <sys/time.h>
#include <esp_heap_caps.h>
#include <esp_sntp.h>
#include <WiFi.h>

#include "clock_ui.h"
#include "zones.h"

JogDeckSettings settings("FlipClock", APP_VERSION);
static FlipUi ui;
static uint16_t *fb;

// ── Settings ────────────────────────────────────────────────────────────────
#define MAX_CITIES 12
#define SOUND_COUNT 4                        // flip sounds: Soft, Paper, Tick, Wood (0 = off)
struct Config {
  int  cities = 0;
  char name[MAX_CITIES][20];           // as shown: upper case
  char label[MAX_CITIES][20];          // as typed
  char tz[MAX_CITIES][48];
  int  zone[MAX_CITIES];               // in ZONES, or -1: the rule in rule[]
  char rule[MAX_CITIES][48];
  bool h12 = false, seconds = true;
  int  bright = 80;
  bool night = true;
  int  nightFrom = 22 * 60, nightTo = 7 * 60, nightBright = 15;   // minutes of the day
  bool manual = false;                  // time set by hand, not from the internet
  bool alarm = false;
  int  alarmH = 7, alarmM = 0, alarmDays = 0, alarmVolume = 70;
  int  flipSound = 0, flipVolume = 20;  // 0 = no sound
  int  cards = 0;                       // 0 white cards, 1 black cards
} cfg;

enum AlarmDays { AD_EVERY, AD_WEEKDAYS, AD_WEEKENDS, AD_ONCE };

static int  cur = 0;                    // the city on screen
static bool curDirty = false;
static uint32_t curChangedAt = 0;

static void declareSettings() {
  // the time-zone list for the page: "UTC+10 Sydney, Melbourne, Canberra, Hobart (summer time)|..."
  static char zoneOptions[ZONE_COUNT * 72];
  int n = 0;
  for (int z = 0; z < ZONE_COUNT; z++) {
    char off[12];
    zoneOffset(z, off, sizeof off);
    n += snprintf(zoneOptions + n, sizeof zoneOptions - n, "%s%s %s%s", z ? "|" : "", off, ZONES[z].places,
                  zoneSummer(z) ? " (summer time)" : "");
  }
  settings.picks("cities", "Cities", zoneOptions, "Sydney | 0\nLondon | 21\nNew York | 25\nTokyo | 6", MAX_CITIES,
                 "UP and DOWN on the wheel go through them. Give one your own name if you like, e.g. Mum.");
  settings.choice("clock", "Clock", "24 hour (15:00)|12 hour (3:00 PM)", 0);
  settings.choice("cards", "Cards", "White cards, black digits|Black cards, white digits", 0);
  settings.choice("source", "Time", "From the internet|Set by hand", 0,
                  "Set by hand: the clock keeps the time you give it and never asks the internet.");
  settings.dateTime("settime", "Set the date and time",
                    "Saving a date or time here sets Time to \"Set by hand\".");
  settings.toggle("alarm", "Alarm", false, "Rings in the first city's time. Press the wheel to stop, UP or DOWN to snooze 9 minutes.");
  settings.time("alarmat", "Alarm time", "07:00");
  settings.choice("alarmdays", "Alarm days", "Every day|Monday to Friday|Saturday and Sunday|Once (then off)", 0);
  settings.number("alarmvol", "Alarm volume (%)", 70, 1, 100);
  settings.number("bright", "Brightness (%)", 80, 5, 100);
  settings.toggle("night", "Dim at night", true, "Night hours are in the first city's time.");
  settings.time("nfrom", "Night starts at", "22:00");
  settings.time("nto", "Night ends at", "07:00");
  settings.number("nbright", "Night brightness (%)", 15, 1, 100);
  settings.choice("flipsound", "Flip sound", "Off|Soft|Paper|Tick|Wood", 0, "A sound each time a card lands.");
  settings.number("flipvol", "Flip sound volume (%)", 20, 5, 100);
}

static void copyUpper(char *dst, const String &src, size_t n) {
  size_t i = 0;
  for (; i < n - 1 && i < src.length(); i++) dst[i] = toupper((unsigned char)src[i]);
  dst[i] = 0;
}

// "+10", "-3:30", "UTC+5:45", "GMT-8" -> a POSIX rule like "<+0545>-5:45". False if it is not one.
static bool offsetRule(String r, char *out, size_t n) {
  r.trim();
  if (r.startsWith("UTC") || r.startsWith("utc") || r.startsWith("GMT") || r.startsWith("gmt")) r = r.substring(3);
  r.trim();
  if (!r.length()) { snprintf(out, n, "UTC0"); return true; }
  if (r[0] != '+' && r[0] != '-') return false;
  int colon = r.indexOf(':');
  for (unsigned i = 1; i < r.length(); i++)
    if (!isdigit((unsigned char)r[i]) && (int)i != colon) return false;
  int h = r.substring(1, colon < 0 ? r.length() : colon).toInt();
  int m = colon < 0 ? 0 : r.substring(colon + 1).toInt();
  if (h > 14 || m > 59) return false;
  char sign = r[0], posix = sign == '+' ? '-' : '+';       // POSIX counts the other way
  if (m) snprintf(out, n, "<%c%02d%02d>%c%d:%02d", sign, h, m, posix, h, m);
  else snprintf(out, n, "<%c%02d>%c%d", sign, h, posix, h);
  return true;
}

// A zone by its name or one of its places ("Melbourne" -> Sydney's zone), or -1
static int findZone(const String &want) {
  for (int z = 0; z < ZONE_COUNT; z++) {
    if (want.equalsIgnoreCase(ZONES[z].name)) return z;
    String places = ZONES[z].places;
    int from = 0;
    while (from < (int)places.length()) {
      int comma = places.indexOf(',', from);
      if (comma < 0) comma = places.length();
      String p = places.substring(from, comma);
      p.trim();
      if (want.equalsIgnoreCase(p)) return z;
      from = comma + 1;
    }
  }
  return -1;
}

// Write the cities back as "Name | zone" lines (from the menu)
static void saveCities() {
  String all;
  for (int i = 0; i < cfg.cities; i++) {
    if (i) all += "\n";
    all += cfg.label[i];
    all += " | ";
    if (cfg.zone[i] >= 0) all += String(cfg.zone[i]); else all += cfg.rule[i];
  }
  settings.set("cities", all);
}

// "22:30" (or an old "22") -> minutes of the day
static int minutesOf(const String &v, int fallback) {
  int colon = v.indexOf(':');
  int h = v.toInt(), m = colon < 0 ? 0 : v.substring(colon + 1).toInt();
  if (!v.length() || h < 0 || h > 23 || m < 0 || m > 59) return fallback;
  return h * 60 + m;
}

static void readSettings() {
  cfg.cities = 0;
  int lines = settings.lines("cities");
  for (int i = 0; i < lines && cfg.cities < MAX_CITIES; i++) {
    String name = settings.line("cities", i, 0);
    String rule = settings.line("cities", i, 1);
    name.trim(); rule.trim();
    if (!name.length()) continue;
    int c = cfg.cities;
    // what it keeps time with: a zone number, a city's name, a UTC offset, or a POSIX rule
    int z = -1;
    char made[24];
    const char *tz = nullptr;
    bool digits = rule.length() > 0;
    for (unsigned k = 0; k < rule.length(); k++) if (!isdigit((unsigned char)rule[k])) digits = false;
    if (digits) z = rule.toInt();
    else z = findZone(rule.length() ? rule : name);
    if (z >= ZONE_COUNT) z = -1;
    if (z >= 0) tz = ZONES[z].tz;
    else if (rule.length()) tz = offsetRule(rule, made, sizeof made) ? made : rule.c_str();
    if (!tz) { Serial.printf("unknown city: %s\n", name.c_str()); continue; }
    cfg.zone[c] = z;
    strncpy(cfg.rule[c], z >= 0 ? "" : rule.c_str(), sizeof cfg.rule[0] - 1);
    cfg.rule[c][sizeof cfg.rule[0] - 1] = 0;
    strncpy(cfg.label[c], name.c_str(), sizeof cfg.label[0] - 1);
    cfg.label[c][sizeof cfg.label[0] - 1] = 0;
    copyUpper(cfg.name[c], name, sizeof cfg.name[0]);
    strncpy(cfg.tz[c], tz, sizeof cfg.tz[0] - 1);
    cfg.tz[c][sizeof cfg.tz[0] - 1] = 0;
    cfg.cities++;
  }
  if (!cfg.cities) {
    strcpy(cfg.name[0], "UTC"); strcpy(cfg.label[0], "UTC"); strcpy(cfg.tz[0], "UTC0");
    cfg.zone[0] = 22; cfg.rule[0][0] = 0; cfg.cities = 1;
  }
  cfg.h12 = settings.getInt("clock") == 1;
  String sec = settings.get("seconds");           // set with the wheel (press on the clock), not on the page
  cfg.seconds = sec.length() ? sec.toInt() != 0 : true;
  cfg.bright = settings.getInt("bright");
  cfg.night = settings.getBool("night");
  cfg.nightFrom = minutesOf(settings.get("nfrom"), 22 * 60);
  cfg.nightTo = minutesOf(settings.get("nto"), 7 * 60);
  cfg.nightBright = settings.getInt("nbright");
  cfg.manual = settings.getInt("source") == 1;
  cfg.alarm = settings.getBool("alarm");
  cfg.alarmDays = settings.getInt("alarmdays");
  cfg.alarmVolume = settings.getInt("alarmvol");
  cfg.flipSound = constrain((int)settings.getInt("flipsound"), 0, SOUND_COUNT);
  cfg.flipVolume = settings.getInt("flipvol");
  cfg.cards = settings.getInt("cards") == 1 ? 1 : 0;
  ui.theme(cfg.cards);
  String at = settings.get("alarmat");
  int colon = at.indexOf(':');
  int ah = at.toInt(), am = colon < 0 ? 0 : at.substring(colon + 1).toInt();
  if (ah >= 0 && ah < 24 && am >= 0 && am < 60) { cfg.alarmH = ah; cfg.alarmM = am; }
  cur = settings.get("cur").toInt();
  if (cur < 0 || cur >= cfg.cities) cur = 0;
  JogDeck.speaker.volume(cfg.alarmVolume);
}

// ── Flip sounds: made at start-up, played from RAM (playWav does not wait) ──
#define SND_RATE 16000
#define SND_N 560                            // 35 ms
static uint8_t soundWav[SOUND_COUNT][44 + SND_N * 2];
static const char *const SOUND_NAME[SOUND_COUNT + 1] = {"OFF", "SOFT", "PAPER", "TICK", "WOOD"};

static void put32(uint8_t *p, uint32_t v) { p[0] = v; p[1] = v >> 8; p[2] = v >> 16; p[3] = v >> 24; }
static void put16(uint8_t *p, uint16_t v) { p[0] = v; p[1] = v >> 8; }

static void makeSounds() {
  for (int k = 0; k < SOUND_COUNT; k++) {
    uint8_t *h = soundWav[k];
    memcpy(h, "RIFF", 4); put32(h + 4, 36 + SND_N * 2); memcpy(h + 8, "WAVEfmt ", 8);
    put32(h + 16, 16); put16(h + 20, 1); put16(h + 22, 1); put32(h + 24, SND_RATE);
    put32(h + 28, SND_RATE * 2); put16(h + 32, 2); put16(h + 34, 16);
    memcpy(h + 36, "data", 4); put32(h + 40, SND_N * 2);
    uint32_t seed = 12345 + k;
    float lp = 0, lp2 = 0;
    for (int i = 0; i < SND_N; i++) {
      float t = (float)i / SND_RATE;
      seed = seed * 1664525 + 1013904223;
      float noise = ((int32_t)seed >> 8) / 8388608.0f;
      lp += 0.30f * (noise - lp);
      lp2 += 0.10f * (lp - lp2);
      float v = 0;
      switch (k) {
        case 0:   // soft: a muffled tap
          v = lp2 * expf(-t / 0.004f) * 2.2f + sinf(2 * PI * 420 * t) * expf(-t / 0.006f) * 0.35f;
          break;
        case 1:   // paper: the snap of a card
          v = lp * expf(-t / 0.0018f) * 0.9f + sinf(2 * PI * 1350 * t) * expf(-t / 0.0045f) * 0.45f
            + sinf(2 * PI * 210 * t) * expf(-t / 0.007f) * 0.35f;
          break;
        case 2:   // tick: a small clock tick
          v = sinf(2 * PI * 3200 * t) * expf(-t / 0.0012f) * 0.6f + noise * expf(-t / 0.0006f) * 0.3f;
          break;
        case 3:   // wood: a hollow knock
          v = (sinf(2 * PI * 620 * t) * 0.6f + sinf(2 * PI * 1580 * t) * 0.25f) * expf(-t / 0.008f)
            + lp * expf(-t / 0.0015f) * 0.3f;
          break;
      }
      int s = (int)(v * 24000);
      put16(h + 44 + i * 2, (uint16_t)(int16_t)constrain(s, -32767, 32767));
    }
  }
}

// sound 1..SOUND_COUNT at volume (%), now
static void playFlipSound(int sound, int volume) {
  if (sound < 1 || sound > SOUND_COUNT) return;
  JogDeck.speaker.volume(volume);
  JogDeck.speaker.playWav(soundWav[sound - 1], sizeof soundWav[0]);
}

// ── Time ────────────────────────────────────────────────────────────────────
static bool clockValid() { return time(nullptr) > 1700000000; }

static void localIn(int city, time_t t, struct tm &tm) {
  setenv("TZ", cfg.tz[city], 1);
  tzset();
  localtime_r(&t, &tm);
}

static const char *const WDAY[] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};
static const char *const MON[] = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN", "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};

// "UTC+11", "UTC+5:30", "UTC-3"
static void offsetText(const struct tm &tm, char *out, size_t n) {
  char z[8];
  strftime(z, sizeof z, "%z", &tm);                 // "+1100"
  int hh = (z[1] - '0') * 10 + (z[2] - '0'), mm = (z[3] - '0') * 10 + (z[4] - '0');
  if (mm) snprintf(out, n, "UTC%c%d:%02d", z[0], hh, mm);
  else snprintf(out, n, "UTC%c%d", z[0], hh);
}

// ── Screen state ────────────────────────────────────────────────────────────
enum Mode { M_START, M_CLOCK, M_SETTINGS, M_MENU, M_NET };
static Mode mode = M_CLOCK;
static bool autoLeave = false;              // settings screen opened by itself
static bool ntpStarted = false;
static int  lastSec = -1, lastCity = -1;
static bool lastH12 = false;
static uint32_t lastFlipAt = 0;
static int  brightNow = -1;

static void applyBrightness(const struct tm *home) {
  int b = cfg.bright;
  if (cfg.night && home) {
    int h = home->tm_hour * 60 + home->tm_min;
    bool night = cfg.nightFrom == cfg.nightTo ? false
               : cfg.nightFrom < cfg.nightTo ? (h >= cfg.nightFrom && h < cfg.nightTo)
                                             : (h >= cfg.nightFrom || h < cfg.nightTo);
    if (night) b = cfg.nightBright;
  }
  if (b != brightNow) { brightNow = b; JogDeck.brightness(b); }
}

static void startNtp() {
  if (cfg.manual) {
    if (ntpStarted) { esp_sntp_stop(); ntpStarted = false; }
    return;
  }
  if (ntpStarted || !settings.online()) return;
  configTime(0, 0, "pool.ntp.org", "time.google.com", "time.cloudflare.com");
  ntpStarted = true;
}

// ── Wi-Fi only when it is needed ────────────────────────────────────────────
// On at power-on until the time is set, for "Sync the time now" and "Phone
// settings" in the menu, and for a few seconds once a day to keep the time
// right. Off the rest of the time.
static bool wifiOn = false;
static volatile bool ntpSynced = false;     // set by SNTP when it has set the clock
static time_t lastSync = 0;

static void onSntpSync(struct timeval *) { ntpSynced = true; lastSync = time(nullptr); }

static void wifiUp() {
  if (wifiOn) return;
  settings.begin(0);                        // start joining, don't wait
  if (settings.setupOpen()) settings.closeSetup();
  wifiOn = true;
}

static void wifiDown() {
  if (!wifiOn) return;
  if (ntpStarted) { esp_sntp_stop(); ntpStarted = false; }
  settings.end();
  wifiOn = false;
}

static void restartNtp() {
  if (ntpStarted) esp_sntp_stop();
  ntpStarted = false;
  ntpSynced = false;
  startNtp();
}

// Once a day: Wi-Fi on, ask for the time, Wi-Fi off (or after 90 s, and try again in an hour)
static bool     rsActive = false;
static uint32_t rsAt = 0;
static time_t   rsNext = 0;

static void dailySync(uint32_t now) {
  if (cfg.manual || !clockValid()) return;
  if (rsActive) {
    if (ntpSynced || now - rsAt > 90000) {
      Serial.printf("daily sync: %s\n", ntpSynced ? "done" : "no answer, again in an hour");
      rsActive = false;
      rsNext = time(nullptr) + (ntpSynced ? 86400 : 3600);
      wifiDown();
    }
    return;
  }
  if (!rsNext) rsNext = (lastSync ? lastSync : time(nullptr)) + 86400;
  if (wifiOn || mode != M_CLOCK || time(nullptr) < rsNext) return;
  wifiUp();
  restartNtp();
  rsActive = true;
  rsAt = now;
}

// The page's date and time pickers: UTC seconds, used once
static void applyTypedTime() {
  long t = settings.get("settime").toInt();
  if (!t) return;
  settings.set("settime", "");
  if (t < 1700000000) return;
  if (!cfg.manual) { cfg.manual = true; settings.set("source", 1L); startNtp(); }   // stops the internet time
  struct timeval tv = {(time_t)t, 0};
  settimeofday(&tv, nullptr);
  lastSec = -1;
  Serial.printf("clock set from the page: %ld\n", t);
}

// ── Alarm ───────────────────────────────────────────────────────────────────
static bool     ringing = false;
static uint32_t ringStart = 0, nextBeep = 0;
static time_t   snoozeUntil = 0;
static int32_t  lastAlarmMinute = -1;

static void startRing(uint32_t now) {
  ringing = true;
  ringStart = now;
  nextBeep = now;
  JogDeck.speaker.stop();
  JogDeck.speaker.volume(cfg.alarmVolume);
}

static void stopRing() {
  if (!ringing) return;
  ringing = false;
  JogDeck.speaker.stop();
  JogDeck.rgb(0, 0, 0);
  lastSec = -1;                                 // put the date back in the info row
}

static void snooze() {
  stopRing();
  snoozeUntil = time(nullptr) + 9 * 60;
}

// Called once a second with the first city's time
static void checkAlarm(const struct tm &home, time_t t, uint32_t now) {
  if (snoozeUntil && t >= snoozeUntil) { snoozeUntil = 0; startRing(now); return; }
  int32_t minute = home.tm_yday * 1440 + home.tm_hour * 60 + home.tm_min;
  if (!cfg.alarm || minute == lastAlarmMinute) return;
  if (home.tm_hour != cfg.alarmH || home.tm_min != cfg.alarmM) return;
  lastAlarmMinute = minute;
  bool weekend = home.tm_wday == 0 || home.tm_wday == 6;
  if (cfg.alarmDays == AD_WEEKDAYS && weekend) return;
  if (cfg.alarmDays == AD_WEEKENDS && !weekend) return;
  if (cfg.alarmDays == AD_ONCE) { cfg.alarm = false; settings.set("alarm", 0L); }
  snoozeUntil = 0;
  startRing(now);
}

// Beep-beep-beep-beep, a pause, again; the light on the back flashes with it.
static void ring(uint32_t now) {
  if (!ringing) return;
  if (now - ringStart > 10 * 60000UL) { stopRing(); return; }     // 10 minutes is enough
  JogDeck.stayAwake();
  bool on = ((now - ringStart) % 1000) < 560 && (((now - ringStart) % 140) < 70);
  JogDeck.rgb(on ? 255 : 0, on ? 40 : 0, 0);
  if ((int32_t)(now - nextBeep) >= 0) {
    nextBeep = now + 1000;
    for (int i = 0; i < 4; i++) { JogDeck.speaker.tone(2300, 70); JogDeck.speaker.tone(0, 70); }
  }
}

static void alarmText(char *out, size_t n) {
  if (cfg.h12) snprintf(out, n, "%d:%02d %s", cfg.alarmH % 12 == 0 ? 12 : cfg.alarmH % 12, cfg.alarmM, cfg.alarmH < 12 ? "AM" : "PM");
  else snprintf(out, n, "%02d:%02d", cfg.alarmH, cfg.alarmM);
}

// Work out the cards and the info row for now. force: also when the second has not changed.
static void updateClock(uint32_t now, bool force) {
  ui.setSeconds(cfg.seconds);
  ui.dots(cfg.cities, cur);
  if (!clockValid()) {
    uint8_t blank[6] = {BLANK, BLANK, BLANK, BLANK, BLANK, BLANK};
    ui.show(blank, now);
    const char *msg = cfg.manual ? "SET THE TIME ON THE PAGE"
                    : settings.setupOpen() ? "JOIN WI-FI" : settings.online() ? "SETTING THE CLOCK" : "CONNECTING TO WI-FI";
    char right[40];
    snprintf(right, sizeof right, "%s", settings.setupOpen() ? settings.apName()
                                        : cfg.manual && settings.online() ? "JOGDECK.LOCAL" : cfg.name[cur]);
    ui.info(msg, right, now, 0, 255);
    applyBrightness(nullptr);
    return;
  }
  time_t t = time(nullptr);
  struct tm tm;
  localIn(cur, t, tm);
  if (!force && tm.tm_sec == lastSec && cur == lastCity && cfg.h12 == lastH12) return;
  bool cityChanged = lastCity >= 0 && cur != lastCity;
  bool formatChanged = cfg.h12 != lastH12;
  lastSec = tm.tm_sec; lastCity = cur; lastH12 = cfg.h12;

  int h = tm.tm_hour;
  uint8_t d[6];
  if (cfg.h12) {
    int h12 = h % 12 == 0 ? 12 : h % 12;
    d[0] = h12 >= 10 ? 1 : BLANK;
    d[1] = h12 % 10;
  } else {
    d[0] = h / 10; d[1] = h % 10;
  }
  d[2] = tm.tm_min / 10; d[3] = tm.tm_min % 10;
  d[4] = tm.tm_sec / 10; d[5] = tm.tm_sec % 10;
  uint8_t wrap[6] = {(uint8_t)(cfg.h12 ? 0 : 3), 10, 6, 10, 6, 10};
  ui.show(d, now, cityChanged || formatChanged, wrap);
  lastFlipAt = now;

  char left[48], right[40], off[12], al[12];
  int n;
  bool showAlarm = cfg.alarm || snoozeUntil;
  if (ringing) {
    alarmText(al, sizeof al);
    // the left text swaps every second while it rings; the roll animates it
    if ((t & 1) == 0) n = snprintf(left, sizeof left, "ALARM %s", al);
    else n = snprintf(left, sizeof left, "PRESS TO STOP");
  }
  offsetText(tm, off, sizeof off);
  int cityLen = snprintf(right, sizeof right, "%s  ", cfg.name[cur]);
  snprintf(right + cityLen, sizeof right - cityLen, "%s", off);
  if (!ringing) {
    // the longest left text that still fits next to the city (and the dots)
    int room = 262 - uiTextWidth(right);              // the dots step aside when there is no room
    alarmText(al, sizeof al);
    for (int tryNo = 0; tryNo < 4; tryNo++) {
      bool year = !showAlarm && tryNo == 0, ampm = cfg.h12 && tryNo < 2, word = tryNo < 1 || (!cfg.h12 && tryNo < 2);
      n = snprintf(left, sizeof left, "%s %d %s", WDAY[tm.tm_wday], tm.tm_mday, MON[tm.tm_mon]);
      if (year) n += snprintf(left + n, sizeof left - n, " %d", tm.tm_year + 1900);
      if (ampm) n += snprintf(left + n, sizeof left - n, " %s", h < 12 ? "AM" : "PM");
      if (snoozeUntil) n += snprintf(left + n, sizeof left - n, "  SNOOZE");
      else if (cfg.alarm) n += snprintf(left + n, sizeof left - n, word ? "  ALARM %s" : "  AL %s", al);
      if (uiTextWidth(left) <= room) break;
    }
  }
  ui.info(left, right, now, ringing ? (uint8_t)strlen(left) : 3, cityLen);

  struct tm home;
  localIn(0, t, home);
  applyBrightness(&home);
  checkAlarm(home, t, now);
}

// ── Input: the wheel, or the serial debug ───────────────────────────────────
static JogEvent simQueue[8];
static uint8_t  simCount = 0;
static int      simHeld = 0;              // 1 up, -1 down, 2 centre
static uint32_t simNext = 0, simPressAt = 0;
static bool     simHoldFired = false;

static void simPush(JogEvent e) { if (simCount < 8) simQueue[simCount++] = e; }

static JogEvent readWheel(uint32_t now) {
  if ((simHeld == 1 || simHeld == -1) && (int32_t)(now - simNext) >= 0) {
    simPush(simHeld == 1 ? JOG_UP : JOG_DOWN);
    simNext = now + 120;
  }
  if (simHeld == 2 && !simHoldFired && now - simPressAt >= 600) { simHoldFired = true; simPush(JOG_HOLD); }
  JogEvent e = JogDeck.jog();
  if (e == JOG_NONE && simCount) {
    e = simQueue[0];
    memmove(simQueue, simQueue + 1, --simCount * sizeof(JogEvent));
  }
  return e;
}

static void changeCity(int step, uint32_t now) {
  if (cfg.cities < 2) return;
  cur = (cur + step + cfg.cities) % cfg.cities;
  curDirty = true;
  curChangedAt = now;
  updateClock(now, true);
}

static void enterSettings() {
  mode = M_SETTINGS;
  wifiOn = true;
  if (!settings.online() && !settings.setupOpen()) settings.openSetup();
  settings.drawScreen();
}

// menu.ino
void menuOpen(uint32_t now);
void menuOpenAt(int item, uint32_t now);
void menuOpenDate(uint32_t now);
void netLoop(JogEvent e, uint32_t now);
void menuClose(uint32_t now);
void menuLoop(JogEvent e, uint32_t now);

static void startScreen(uint32_t now);

static void leaveSettings(uint32_t now) {
  mode = M_CLOCK;
  autoLeave = false;
  if (settings.setupOpen() && settings.online()) settings.closeSetup();
  if (!clockValid()) { startScreen(now); return; }
  wifiDown();
  updateClock(now, true);
}

// ── Starting up: Wi-Fi, then the time, shown step by step ───────────────────
// Never a blank screen: each step says what it is doing, how long it has been
// trying, and when it does not work, why and what the wheel can do about it.
#define JOIN_MS 25000                       // then say it did not work (it keeps trying)
#define TIME_MS 20000
enum StartStep { ST_WIFI, ST_TIME };
static StartStep stStep = ST_WIFI;
static uint32_t  stAt = 0, stFrameAt = 0;

static bool simOffline = false;            // serial debug: pretend the Wi-Fi is not there
static bool isOnline() { return settings.online() && !simOffline; }

static bool wifiSaved() { return settings.wifiName()[0] != 0; }

static void startScreen(uint32_t now) {
  mode = M_START;
  stStep = isOnline() || cfg.manual ? ST_TIME : ST_WIFI;
  stAt = now;
  if (settings.setupOpen() && !autoLeave) settings.closeSetup();
}

// Go on without Wi-Fi: the time by hand, straight into the menu at Date
static void goManual(uint32_t now) {
  cfg.manual = true;
  settings.set("source", 1L);
  wifiDown();
  mode = M_CLOCK;
  menuOpenDate(now);
}

static void startLoop(JogEvent e, uint32_t now) {
  if (clockValid() && !simOffline) {        // done: the cards flip from blank to the time
    wifiDown();                             // not needed until tomorrow's sync
    mode = M_CLOCK;
    lastCity = -1;
    lastSec = -1;
    updateClock(now, true);
    return;
  }
  // the steps move on by themselves
  if (stStep == ST_WIFI && isOnline()) { stStep = ST_TIME; stAt = now; startNtp(); }
  if (stStep == ST_TIME && !isOnline() && !cfg.manual) { stStep = ST_WIFI; stAt = now; }
  uint32_t on = now - stAt;
  bool failed = cfg.manual || (stStep == ST_WIFI ? on > JOIN_MS : on > TIME_MS);
  if (!wifiSaved() && stStep == ST_WIFI) failed = true;

  // the wheel
  if (e == JOG_CENTER) {
    if (cfg.manual) { goManual(now); return; }
    if (stStep == ST_WIFI && !wifiSaved()) { enterSettings(); autoLeave = true; return; }
    if (failed) {                           // try again
      stAt = now;
      wifiUp();
      if (stStep == ST_WIFI) settings.closeSetup();         // tries the saved Wi-Fi again
      else restartNtp();
    }
  } else if (e == JOG_HOLD && stStep == ST_WIFI) { settings.openSetup(); enterSettings(); autoLeave = true; return; }
  else if (e == JOG_DOWN && failed && !cfg.manual) { goManual(now); return; }
  else if (e == JOG_UP && cfg.manual) {    // use the internet after all
    cfg.manual = false;
    settings.set("source", 0L);
    wifiUp();
    restartNtp();
    startScreen(now);
    return;
  }

  if (now - stFrameAt < 33) { delay(2); return; }
  stFrameAt = now;
  char main[48], detail[64];
  StartView v = {stStep, failed, main, detail, nullptr, -1, now};
  const char *net = settings.wifiName();
  if (cfg.manual) {
    v.step = ST_TIME;
    snprintf(main, sizeof main, "Set the time by hand");
    snprintf(detail, sizeof detail, "The clock was off: it does not know the time.");
    v.keys = "PRESS set it  UP use the internet";
  } else if (stStep == ST_WIFI && !wifiSaved()) {
    snprintf(main, sizeof main, "No Wi-Fi saved yet");
    snprintf(detail, sizeof detail, "A phone can give JogDeck your Wi-Fi.");
    v.keys = "PRESS set up Wi-Fi  DOWN no Wi-Fi";
  } else if (stStep == ST_WIFI && !failed) {
    snprintf(main, sizeof main, "Joining %s", net);
    snprintf(detail, sizeof detail, "%lu s", (unsigned long)(on / 1000));
    v.progress = (float)on / JOIN_MS;
    v.keys = "HOLD change Wi-Fi";
  } else if (stStep == ST_WIFI) {
    bool seen = WiFi.status() != WL_NO_SSID_AVAIL;
    snprintf(main, sizeof main, seen ? "Can't join %s" : "Can't find %s", net);
    snprintf(detail, sizeof detail, seen ? "Is the password right? Still trying." : "Is it on and in range? Still trying.");
    v.keys = "PRESS retry  HOLD new Wi-Fi  DOWN no Wi-Fi";
  } else if (!failed) {
    snprintf(main, sizeof main, "Getting the time");
    snprintf(detail, sizeof detail, "on %s", net);
    v.progress = (float)on / TIME_MS;
  } else {
    snprintf(main, sizeof main, "No answer from the time server");
    snprintf(detail, sizeof detail, "The Wi-Fi works; is the internet on? Still trying.");
    v.keys = "PRESS retry  DOWN set it by hand";
  }
  uiStart(fb, v);
  JogDeck.display.flush();
}

// ── Serial debug ────────────────────────────────────────────────────────────
// u d c h      wheel up / down / press / hold;  U D C  hold or let go
// shot         the screen as RLE: "SHOT 284 76 <bytes>\n" + [count, lo, hi]... + "\nEND"
// s            status: frame time, heap, PSRAM, time, city
// fz <ms>      freeze the animation <ms> after the last flip started; fz  run again
// time <unix>  set the clock by hand (no Wi-Fi needed)
// flip         make the seconds flip now (pretend a second went by)
// alarm        ring now;  set <key> <value>  change a setting as the page would
// start [off] [s]  the start screen, s seconds into its step; off: pretend no Wi-Fi.  online  stop pretending
static long pendingFreeze = -1;
static uint32_t frameUs = 0, drawUs = 0, flushUs = 0, frames = 0, fps = 0, fpsAt = 0;

static void sendShot() {
  uint32_t bytes = 0;
  for (int i = 0; i < UI_W * UI_H;) {
    int n = 1;
    while (i + n < UI_W * UI_H && n < 255 && fb[i + n] == fb[i]) n++;
    bytes += 3;
    i += n;
  }
  Serial.printf("SHOT %d %d %lu\n", UI_W, UI_H, (unsigned long)bytes);
  uint8_t out[192];
  int k = 0;
  for (int i = 0; i < UI_W * UI_H;) {
    int n = 1;
    while (i + n < UI_W * UI_H && n < 255 && fb[i + n] == fb[i]) n++;
    out[k++] = n; out[k++] = fb[i] & 255; out[k++] = fb[i] >> 8;
    if (k >= 189) { Serial.write(out, k); k = 0; }
    i += n;
  }
  if (k) Serial.write(out, k);
  Serial.println("\nEND");
}

static void status() {
  time_t t = time(nullptr);
  struct tm tm;
  localIn(cur, t, tm);
  char buf[32];
  strftime(buf, sizeof buf, "%Y-%m-%d %H:%M:%S %z", &tm);
  Serial.printf("fps %lu  frame %lu us (draw %lu, flush %lu)  heap %u  psram %u\n", (unsigned long)fps,
                (unsigned long)frameUs, (unsigned long)drawUs, (unsigned long)flushUs, ESP.getFreeHeap(), ESP.getFreePsram());
  Serial.printf("city %d/%d %s  %s  valid %d  wifi %s%s%s  mode %d  bright %d  synced %lds ago\n", cur + 1, cfg.cities,
                cfg.name[cur], buf, clockValid(), wifiOn ? "on " : "off ", settings.online() ? "online " : "",
                settings.setupOpen() ? "setup" : "", mode, brightNow, lastSync ? (long)(time(nullptr) - lastSync) : -1L);
}

static void serialDebug(uint32_t now) {
  static char line[96];
  static uint8_t len = 0;
  while (Serial.available()) {
    char ch = Serial.read();
    if (ch != '\n' && ch != '\r') { if (len < sizeof line - 1) line[len++] = ch; continue; }
    if (!len) continue;
    line[len] = 0;
    len = 0;
    const char *arg = strchr(line, ' ');
    long n = arg ? atol(arg + 1) : -1;
    if (!strcmp(line, "u")) simPush(JOG_UP);
    else if (!strcmp(line, "d")) simPush(JOG_DOWN);
    else if (!strcmp(line, "c")) simPush(JOG_CENTER);
    else if (!strcmp(line, "h")) simPush(JOG_HOLD);
    else if (!strcmp(line, "U")) { simHeld = simHeld == 1 ? 0 : 1; simNext = now; }
    else if (!strcmp(line, "D")) { simHeld = simHeld == -1 ? 0 : -1; simNext = now; }
    else if (!strcmp(line, "C")) {
      if (simHeld == 2) { simHeld = 0; if (!simHoldFired) simPush(JOG_CENTER); }
      else { simHeld = 2; simPressAt = now; simHoldFired = false; }
    }
    else if (!strcmp(line, "shot")) sendShot();
    else if (!strcmp(line, "s")) status();
    else if (!strncmp(line, "fz", 2)) {
      if (n < 0) { ui.freeze = false; pendingFreeze = -1; }
      else if (!ui.freeze) pendingFreeze = n;      // wait for the next flip, then stop there
      else { ui.frozenAt = lastFlipAt + n; ui.render(fb, now); JogDeck.display.flush(); Serial.println("FROZEN"); }
    }
    else if (!strncmp(line, "time", 4) && n > 0) {
      struct timeval tv = {(time_t)n, 0};
      settimeofday(&tv, nullptr);
      updateClock(now, true);
    }
    else if (!strcmp(line, "flip")) { lastSec = -1; updateClock(now, true); }
    else if (!strncmp(line, "start", 5)) {          // start [off] [s]: the start screen, s seconds in
      const char *a = line + 5;
      simOffline = strstr(a, "off") != nullptr;
      long secs = 0;
      for (const char *q = a; *q; q++) if (isdigit((unsigned char)*q)) { secs = atol(q); break; }
      startScreen(now);
      stAt = now - secs * 1000;
    }
    else if (!strcmp(line, "online")) simOffline = false;
    else if (!strcmp(line, "daily")) rsNext = 1;                // the daily sync, now
    else if (!strcmp(line, "alarm")) { startRing(now); updateClock(now, true); }
    else if (!strncmp(line, "set ", 4)) {          // set <key> <value>: change a setting as the page would
      const char *k = line + 4, *v = strchr(k, ' ');
      if (v) { String key(k, v - k), val(v + 1); val.replace("\\n", "\n"); settings.set(key.c_str(), val); readSettings(); applyTypedTime(); lastSec = -1; lastAlarmMinute = -1; }
    }
    else Serial.printf("? %s\n", line);
  }
}

// ── Setup and loop ──────────────────────────────────────────────────────────
static void *psram(size_t n) { return heap_caps_malloc(n, MALLOC_CAP_SPIRAM); }

void setup() {
  Serial.begin(115200);
  JogDeck.display.setSpiHz(40000000);
  JogDeck.begin();
  JogDeckApps.begin(settings);  // hold the wheel UP at power-on: update, or install another project
  fb = JogDeck.display.framebuffer();
  if (!fb || !ui.begin(psram)) {
    Serial.println("FlipClock needs PSRAM (ESP32-S3 N16R8, PSRAM: OPI).");
    while (true) delay(1000);
  }
  makeSounds();
  declareSettings();
  settings.load();
  readSettings();
  ui.setSeconds(cfg.seconds);

  bool heldIn = JogDeck.held(JOG_CENTER);
  sntp_set_time_sync_notification_cb(onSntpSync);
  if (heldIn) {                                 // wheel held in: change the Wi-Fi
    settings.begin(0);
    enterSettings();
    autoLeave = true;
  } else if (cfg.manual) {                      // time by hand: no Wi-Fi at all
    if (!clockValid()) startScreen(millis());
  } else {                                      // join Wi-Fi, don't wait: the start screen shows it
    wifiUp();
    startScreen(millis());
  }
  Serial.println("FlipClock ready. Debug: u d c h, U D C, shot, s, fz <ms>, time <unix>, flip");
}

void loop() {
  uint32_t now = millis();
  serialDebug(now);
  settings.loop();
  startNtp();
  if (settings.changed()) {
    int keep = cur;
    readSettings();
    if (keep < cfg.cities) cur = keep;
    applyTypedTime();
    lastAlarmMinute = -1;
    brightNow = -1;
    lastCity = -1;
    updateClock(now, true);
  }

  JogEvent e = readWheel(now);
  if (mode == M_START) { startLoop(e, now); return; }
  if (mode == M_NET) {
    if (!ui.freeze) updateClock(now, false);        // the clock and the alarm go on
    netLoop(e, now);
    return;
  }
  if (mode == M_MENU) {
    if (!ui.freeze) updateClock(now, false);        // the clock and the alarm go on
    if (ringing) menuClose(now);
    else { menuLoop(e, now); return; }
  }
  if (mode == M_SETTINGS) {
    if (settings.screenChanged()) settings.drawScreen();
    if (e == JOG_CENTER) leaveSettings(now);
    // opened because there was no Wi-Fi: on with the start once a phone gave it one
    else if (autoLeave && settings.online()) { autoLeave = false; if (settings.setupOpen()) settings.closeSetup(); startScreen(now); }
    delay(5);
    return;
  }
  if (!clockValid() && mode == M_CLOCK) { startScreen(now); return; }
  if (ringing && e != JOG_NONE) {
    if (e == JOG_UP || e == JOG_DOWN) snooze(); else stopRing();
    updateClock(now, true);
    e = JOG_NONE;
  }
  ring(now);
  if (e == JOG_UP) changeCity(-1, now);
  else if (e == JOG_DOWN) changeCity(1, now);
  else if (e == JOG_CENTER) {
    cfg.seconds = !cfg.seconds;
    settings.set("seconds", cfg.seconds ? 1L : 0L);
    updateClock(now, true);
  } else if (e == JOG_HOLD) { menuOpen(now); return; }

  if (curDirty && now - curChangedAt > 3000) { settings.set("cur", (long)cur); curDirty = false; }
  dailySync(now);

  if (!ui.freeze) {
    uint32_t flipBefore = lastFlipAt;
    updateClock(now, false);
    if (pendingFreeze >= 0 && lastFlipAt != flipBefore) {
      ui.freeze = true;
      ui.frozenAt = lastFlipAt + pendingFreeze;
      pendingFreeze = -1;
      ui.render(fb, now);
      JogDeck.display.flush();
      Serial.println("FROZEN");
    }
  }

  static bool wasBusy = true;
  static uint32_t lastFrame = 0;
  bool busy = ui.busy(now) || ui.freeze;
  if ((busy || wasBusy || now - lastFrame > 1000) && !ui.freeze) {
    uint32_t t0 = micros();
    wasBusy = ui.render(fb, now);
    uint32_t t1 = micros();
    JogDeck.display.flush();
    uint32_t t2 = micros();
    drawUs = t1 - t0; flushUs = t2 - t1; frameUs = t2 - t0;
    uint8_t landed = ui.landed();
    if (landed && cfg.flipSound && !ringing && !JogDeck.speaker.playing()) playFlipSound(cfg.flipSound, cfg.flipVolume);
    lastFrame = now;
    frames++;
  } else delay(2);
  if (now - fpsAt >= 1000) { fps = frames; frames = 0; fpsAt = now; }
}
