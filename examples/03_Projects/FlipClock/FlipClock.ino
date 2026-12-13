// FlipClock - a split-flap clock with world time zones, set over Wi-Fi
//
// Six white flap cards (HH MM SS) that really flip, and under them the date,
// the city and its UTC offset. Time comes from the internet (NTP), with the
// summer-time rules of each city.
//
// Wheel:  UP / DOWN    the next or previous city (the cards riffle to its time)
//         press        seconds on / off
//         hold         the settings page: its QR code and address. Press to go back.
//         while the alarm rings: press to stop it, UP / DOWN to snooze 9 minutes
// Settings (phone or computer, http://jogdeck.local): the cities (or your own
// UTC offset), 12 / 24 hour, seconds, time from the internet or set by hand
// (date and time), an alarm, brightness and night dimming. The flips are silent.
// Hold the wheel IN while JogDeck starts to open the setup Wi-Fi (JogDeck-XXXX).
//
// Board: ESP32-S3 DevKitC N16R8. Tools: Flash Size 16MB, PSRAM OPI PSRAM,
// Partition Scheme "16M Flash (3MB APP/9.9MB FATFS)".
// Font: Noto Sans (SIL Open Font License 1.1).
#include <LonelyBinaryJogDeck.h>
#include <JogDeckSettings.h>
#include <time.h>
#include <sys/time.h>
#include <esp_heap_caps.h>
#include <esp_sntp.h>

#include "clock_ui.h"
#include "zones.h"

JogDeckSettings settings("FlipClock");
static FlipUi ui;
static uint16_t *fb;

// ── Settings ────────────────────────────────────────────────────────────────
#define MAX_CITIES 12
struct Config {
  int  cities = 0;
  char name[MAX_CITIES][20];
  char tz[MAX_CITIES][48];
  bool h12 = false, seconds = true;
  int  bright = 80;
  bool night = true;
  int  nightFrom = 22, nightTo = 7, nightBright = 15;
  bool manual = false;                  // time set by hand, not from the internet
  bool alarm = false;
  int  alarmH = 7, alarmM = 0, alarmDays = 0, alarmVolume = 70;
} cfg;

enum AlarmDays { AD_EVERY, AD_WEEKDAYS, AD_WEEKENDS, AD_ONCE };

static int  cur = 0;                    // the city on screen
static bool curDirty = false;
static uint32_t curChangedAt = 0;

static void declareSettings() {
  settings.list("cities", "Cities", "Sydney\nLondon\nNew York\nTokyo",
                "One per line; UP and DOWN on the wheel go through them. Known: Sydney, Melbourne, Canberra, "
                "Hobart, Brisbane, Adelaide, Darwin, Perth, Auckland, Tokyo, Seoul, Beijing, Shanghai, Hong Kong, "
                "Taipei, Singapore, Kuala Lumpur, Manila, Bangkok, Jakarta, Ho Chi Minh, Delhi, Mumbai, Dubai, "
                "Moscow, Istanbul, Cairo, Johannesburg, Athens, Berlin, Paris, Rome, Madrid, Amsterdam, Stockholm, "
                "London, Dublin, Lisbon, Reykjavik, UTC, Sao Paulo, Buenos Aires, New York, Toronto, Chicago, "
                "Mexico City, Denver, Phoenix, Los Angeles, San Francisco, Vancouver, Anchorage, Honolulu. "
                "Your own time zone: Name | UTC offset, e.g. Home | +10 or Kathmandu | +5:45 "
                "(no summer time), or Name | POSIX rule, e.g. Home | AEST-10AEDT,M10.1.0,M4.1.0/3");
  settings.choice("clock", "Clock", "24 hour (15:00)|12 hour (3:00 PM)", 0);
  settings.toggle("seconds", "Show seconds", true, "Six cards with seconds, or four bigger ones. Pressing the wheel switches too.");
  settings.choice("source", "Time", "From the internet|Set by hand", 0,
                  "Set by hand: the clock keeps the time you type below and never asks the internet.");
  settings.text("settime", "Set the date and time", "",
                "YYYY-MM-DD HH:MM, e.g. 2026-12-13 14:05, in the time of the city on screen. "
                "Used once when you save (Time: Set by hand), then this box empties itself.");
  settings.toggle("alarm", "Alarm", false, "Rings in the first city's time. Press the wheel to stop, UP or DOWN to snooze 9 minutes.");
  settings.text("alarmat", "Alarm time", "07:00", "HH:MM, 24 hour, e.g. 06:30 or 18:45");
  settings.choice("alarmdays", "Alarm days", "Every day|Monday to Friday|Saturday and Sunday|Once (then off)", 0);
  settings.number("alarmvol", "Alarm volume (%)", 70, 1, 100);
  settings.number("bright", "Brightness (%)", 80, 5, 100);
  settings.toggle("night", "Dim at night", true, "Night hours are in the first city's time.");
  settings.number("nfrom", "Night starts at (hour, 0-23)", 22, 0, 23);
  settings.number("nto", "Night ends at (hour, 0-23)", 7, 0, 23);
  settings.number("nbright", "Night brightness (%)", 15, 1, 100);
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

static void readSettings() {
  cfg.cities = 0;
  int lines = settings.lines("cities");
  for (int i = 0; i < lines && cfg.cities < MAX_CITIES; i++) {
    String name = settings.line("cities", i, 0);
    String rule = settings.line("cities", i, 1);
    name.trim(); rule.trim();
    if (!name.length()) continue;
    const char *tz = nullptr;
    char made[24];
    if (rule.length()) tz = offsetRule(rule, made, sizeof made) ? made : rule.c_str();
    else
      for (int z = 0; z < ZONE_COUNT; z++)
        if (name.equalsIgnoreCase(ZONES[z].name)) { tz = ZONES[z].tz; break; }
    if (!tz) { Serial.printf("unknown city: %s\n", name.c_str()); continue; }
    copyUpper(cfg.name[cfg.cities], name, sizeof cfg.name[0]);
    strncpy(cfg.tz[cfg.cities], tz, sizeof cfg.tz[0] - 1);
    cfg.tz[cfg.cities][sizeof cfg.tz[0] - 1] = 0;
    cfg.cities++;
  }
  if (!cfg.cities) { strcpy(cfg.name[0], "UTC"); strcpy(cfg.tz[0], "UTC0"); cfg.cities = 1; }
  cfg.h12 = settings.getInt("clock") == 1;
  cfg.seconds = settings.getBool("seconds");
  cfg.bright = settings.getInt("bright");
  cfg.night = settings.getBool("night");
  cfg.nightFrom = settings.getInt("nfrom");
  cfg.nightTo = settings.getInt("nto");
  cfg.nightBright = settings.getInt("nbright");
  cfg.manual = settings.getInt("source") == 1;
  cfg.alarm = settings.getBool("alarm");
  cfg.alarmDays = settings.getInt("alarmdays");
  cfg.alarmVolume = settings.getInt("alarmvol");
  String at = settings.get("alarmat");
  int colon = at.indexOf(':');
  int ah = at.toInt(), am = colon < 0 ? 0 : at.substring(colon + 1).toInt();
  if (ah >= 0 && ah < 24 && am >= 0 && am < 60) { cfg.alarmH = ah; cfg.alarmM = am; }
  cur = settings.get("cur").toInt();
  if (cur < 0 || cur >= cfg.cities) cur = 0;
  JogDeck.speaker.volume(cfg.alarmVolume);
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
enum Mode { M_CLOCK, M_SETTINGS };
static Mode mode = M_CLOCK;
static bool autoLeave = false;              // settings screen opened by itself
static bool wifiStarted = false, ntpStarted = false;
static int  lastSec = -1, lastCity = -1;
static bool lastH12 = false;
static uint32_t lastFlipAt = 0;
static int  brightNow = -1;

static void applyBrightness(const struct tm *home) {
  int b = cfg.bright;
  if (cfg.night && home) {
    int h = home->tm_hour;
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

// The "Set the date and time" box: "2026-12-13 14:05" (seconds optional) in the city on screen
static void applyTypedTime() {
  String v = settings.get("settime");
  v.trim();
  if (!v.length()) return;
  settings.set("settime", "");
  if (!cfg.manual) { Serial.println("settime ignored: Time is From the internet"); return; }
  struct tm tm = {};
  int Y, M, D, h, m, sec = 0;
  int got = sscanf(v.c_str(), "%d-%d-%d %d:%d:%d", &Y, &M, &D, &h, &m, &sec);
  if (got < 5 || Y < 2024 || M < 1 || M > 12 || D < 1 || D > 31 || h > 23 || m > 59) {
    Serial.printf("settime: can't read \"%s\"\n", v.c_str());
    return;
  }
  tm.tm_year = Y - 1900; tm.tm_mon = M - 1; tm.tm_mday = D;
  tm.tm_hour = h; tm.tm_min = m; tm.tm_sec = sec; tm.tm_isdst = -1;
  setenv("TZ", cfg.tz[cur], 1);
  tzset();
  struct timeval tv = {mktime(&tm), 0};
  settimeofday(&tv, nullptr);
  Serial.printf("clock set by hand: %s (%s)\n", v.c_str(), cfg.name[cur]);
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
  if (!settings.online() && !settings.setupOpen()) settings.openSetup();
  settings.drawScreen();
}

static void leaveSettings(uint32_t now) {
  mode = M_CLOCK;
  autoLeave = false;
  if (settings.setupOpen() && settings.online()) settings.closeSetup();
  updateClock(now, true);
}

// ── Serial debug ────────────────────────────────────────────────────────────
// u d c h      wheel up / down / press / hold;  U D C  hold or let go
// shot         the screen as RLE: "SHOT 284 76 <bytes>\n" + [count, lo, hi]... + "\nEND"
// s            status: frame time, heap, PSRAM, time, city
// fz <ms>      freeze the animation <ms> after the last flip started; fz  run again
// time <unix>  set the clock by hand (no Wi-Fi needed)
// flip         make the seconds flip now (pretend a second went by)
// alarm        ring now;  set <key> <value>  change a setting as the page would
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
  Serial.printf("city %d/%d %s  %s  valid %d  wifi %s%s  mode %d  bright %d\n", cur + 1, cfg.cities, cfg.name[cur], buf,
                clockValid(), settings.online() ? "online " : "", settings.setupOpen() ? "setup" : "", mode, brightNow);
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
  fb = JogDeck.display.framebuffer();
  if (!fb || !ui.begin(psram)) {
    Serial.println("FlipClock needs PSRAM (ESP32-S3 N16R8, PSRAM: OPI).");
    while (true) delay(1000);
  }
  declareSettings();
  settings.load();
  readSettings();
  ui.setSeconds(cfg.seconds);
  updateClock(millis(), true);
  ui.render(fb, millis());
  JogDeck.display.flush();

  settings.begin();                             // join Wi-Fi, or open setup (also when the wheel is held in)
  if (settings.setupOpen()) { enterSettings(); autoLeave = true; }
  startNtp();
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
  if (mode == M_SETTINGS) {
    if (settings.screenChanged()) settings.drawScreen();
    if (e == JOG_CENTER) leaveSettings(now);
    // opened because there was no Wi-Fi: back to the clock once it is set
    else if (autoLeave && settings.online() && clockValid()) leaveSettings(now);
    delay(5);
    return;
  }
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
  } else if (e == JOG_HOLD) { enterSettings(); return; }

  if (curDirty && now - curChangedAt > 3000) { settings.set("cur", (long)cur); curDirty = false; }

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
    lastFrame = now;
    frames++;
  } else delay(2);
  if (now - fpsAt >= 1000) { fps = frames; frames = 0; fpsAt = now; }
}
