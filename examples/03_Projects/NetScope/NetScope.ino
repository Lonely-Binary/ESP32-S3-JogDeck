// NetScope - a pocket network toolbox: Wi-Fi around you, who is on your network, its health and drops, Bluetooth and tracker checks
/*
  NetScope - see your own network and the air around you, for JogDeck.

  Twelve tools in four groups:
    WI-FI        WIFI SCAN (networks, signal, channel, lock type; open and WEP
                 networks get a calm red mark), CHANNELS (the quietest one),
                 SIGNAL HUNT (walk toward a router, the beeps get faster)
    MY NETWORK   WHO'S ON (every device on your Wi-Fi, maker and name),
                 NEW DEVICE ALERT (light and sound when an unknown device
                 joins), HEALTH (ping, loss, DNS, the last 60 s), OUTAGE LOG
                 (every drop, kept across restarts), PORT CHECK (risky open
                 ports on a device of yours)
    BLUETOOTH    BLE SCAN (what is around, a rough count of people),
                 TRACKER CHECK (is an item tracker staying with you?),
                 FIND IT (hotter / colder toward your own earbuds or tag)
    EXTRAS       GUEST QR (scan to join your guest Wi-Fi)

    Wheel up / down    move
    Press              open, choose, start
    Hold               back (in the menu: phone setup, sound, apps)

  NetScope only listens and asks your own devices simple questions (ARP,
  ping, a name, whether a port answers). It never sends anything to other
  people's networks or devices. Use it only on networks you own or may test.
  The ESP32-S3 has a 2.4 GHz radio only: 5 GHz networks are not seen.

  Board: ESP32S3 Dev Module, Flash 16MB, PSRAM OPI,
         Partition "16M Flash (3MB APP/9.9MB FATFS)"
  Libraries: LonelyBinaryJogDeck

  Design: "SONAR" - font JetBrains Mono (SIL OFL 1.1).
  Device makers from the IEEE OUI list.
  MIT License - Lonely Binary
*/
#define APP_VERSION "1.0.0"   // what changed: CHANGELOG.md
#include <LonelyBinaryJogDeck.h>
#include <JogDeckSettings.h>
#include <JogDeckApps.h>
#include <Preferences.h>
#include <WiFi.h>
#include <math.h>
#include <time.h>
#include "qrcode.h"            // part of the ESP32 board package
#include "Ui.h"
#include "Lan.h"
#include "Radio.h"
#include "zones.h"
// Text that is too long for its field is cut on purpose (snprintf keeps the start).
#pragma GCC diagnostic ignored "-Wformat-truncation"

JogDeckSettings settings("NetScope", APP_VERSION);
static Preferences prefs;

// ── Types (here, before the first function) ─────────────────────────────────
struct Known { uint8_t mac[6]; uint32_t first; };   // first seen (unix time, 0 = clock not set then)
struct Out { uint32_t a, b; };       // unix times
enum Scr : uint8_t {
  S_MENU, S_SET, S_PHONE,
  S_WIFI, S_NET, S_CHAN, S_HUNTPICK, S_HUNT,
  S_WHOS, S_DEV, S_WATCH, S_HEALTH, S_OUTAGE, S_PORTPICK, S_PORTS,
  S_BLE, S_TRACK, S_TRACKRES, S_STEPS, S_FINDPICK, S_FIND,
  S_GUEST, S_ALERT, S_DONE
};
struct Trk { uint8_t addr[6]; uint8_t kind; uint32_t first, last; uint16_t hits; };

// ── Settings ────────────────────────────────────────────────────────────────
static bool soundOn = true, lightOn = true, watchOn = true;
static int everyMin = 5, trackMin = 20, bright = 80, dimAfter = 0;
static char guestSsid[33] = "", guestPass[64] = "";
static bool guestOpen = false;
struct NameOf { uint8_t mac[6]; char name[32]; };
static NameOf myNames[32];
static int myNameN = 0;

static bool parseMac(const char *s, uint8_t *m) {
  int k = 0;
  while (*s && k < 6) {
    while (*s && !isxdigit((uint8_t)*s)) s++;
    if (!isxdigit((uint8_t)s[0]) || !isxdigit((uint8_t)s[1])) return false;
    char h[3] = {s[0], s[1], 0};
    m[k++] = (uint8_t)strtoul(h, nullptr, 16);
    s += 2;
  }
  return k == 6;
}

static void applySettings() {
  int z = constrain((int)settings.getInt("tz"), 0, ZONE_COUNT - 1);
  setenv("TZ", ZONES[z].tz, 1);
  tzset();
  soundOn = settings.getBool("sound");
  lightOn = settings.getBool("light");
  watchOn = settings.getBool("watch");
  everyMin = constrain((int)settings.getInt("every"), 1, 60);
  trackMin = 10 + 10 * constrain((int)settings.getInt("tmin"), 0, 2);
  bright = constrain((int)settings.getInt("bright"), 5, 100);
  dimAfter = settings.getInt("dim");
  snprintf(guestSsid, sizeof guestSsid, "%s", settings.get("gssid").c_str());
  snprintf(guestPass, sizeof guestPass, "%s", settings.get("gpass").c_str());
  guestOpen = settings.getInt("gsec") == 1;
  String t = settings.get("target");
  t.trim();
  lanTarget(t.c_str());
  myNameN = 0;
  int n = settings.lines("names");
  for (int i = 0; i < n && myNameN < 32; i++) {
    String m = settings.line("names", i, 0), nm = settings.line("names", i, 1);
    nm.trim();
    if (nm.length() && parseMac(m.c_str(), myNames[myNameN].mac)) {
      snprintf(myNames[myNameN].name, sizeof myNames[0].name, "%s", nm.c_str());
      myNameN++;
    }
  }
  JogDeck.brightness(bright);
  JogDeck.speaker.volume(30);
}

// ── Time ────────────────────────────────────────────────────────────────────
static bool clockSet() { return time(nullptr) > 1700000000; }
static uint32_t unixNow() { return (uint32_t)time(nullptr); }
static int minuteOfDay(uint32_t t) {
  time_t tt = t;
  struct tm tm;
  localtime_r(&tt, &tm);
  return tm.tm_hour * 60 + tm.tm_min;
}
static uint32_t dayStart(uint32_t t) {          // local midnight before t
  time_t tt = t;
  struct tm tm;
  localtime_r(&tt, &tm);
  tm.tm_hour = tm.tm_min = tm.tm_sec = 0;
  return (uint32_t)mktime(&tm);
}

// ── Known devices (NEW DEVICE ALERT), kept in flash ─────────────────────────

static const int KNOWN_MAX = 128;
static Known known[KNOWN_MAX];
static int knownN = 0;
static bool learned = false;          // the first looks learn everything quietly
static int learnLooks = 0;            // devices that sleep miss a look: learn over the first 3
static uint8_t seenNew[32][6];        // new ones already alerted this time (not remembered)
static int seenNewN = 0;

static int knownAt(const uint8_t *mac) {
  for (int i = 0; i < knownN; i++)
    if (!memcmp(known[i].mac, mac, 6)) return i;
  return -1;
}
static void knownSave() {
  prefs.putBytes("known", known, knownN * sizeof(Known));
  prefs.putBool("learned", learned);
  prefs.putUChar("looks", learnLooks);
}
static void remember(const uint8_t *mac) {
  if (knownAt(mac) >= 0) return;
  if (knownN == KNOWN_MAX) memmove(known, known + 1, (--knownN) * sizeof(Known));
  memcpy(known[knownN].mac, mac, 6);
  known[knownN].first = clockSet() ? unixNow() : 0;
  knownN++;
}
static bool isNewDev(const uint8_t *mac) { return learnLooks >= 3 && knownAt(mac) < 0; }

// ── Outage log, kept in flash (the last 7 days) ─────────────────────────────

static const int OUT_MAX = 64;
static Out outs[OUT_MAX];
static int outN = 0;
static uint32_t downAt = 0;          // an outage going on now (unix), 0 = none
static uint32_t monitorFrom = 0;     // when watching began (unix)
static void outSave() {
  uint32_t old = unixNow() - 8 * 86400;
  int k = 0;
  for (int i = 0; i < outN; i++)
    if (outs[i].b > old) outs[k++] = outs[i];
  outN = k;
  prefs.putBytes("outs", outs, outN * sizeof(Out));
}
static void outAdd(uint32_t a, uint32_t b) {
  if (outN == OUT_MAX) memmove(outs, outs + 1, (--outN) * sizeof(Out));
  outs[outN++] = {a, b};
  outSave();
}

// ── Sound and light ─────────────────────────────────────────────────────────
static void beep(int hz, int ms) { if (soundOn) JogDeck.speaker.tone(hz, ms); }
static void click() { beep(1800, 6); }

// ── Screens ─────────────────────────────────────────────────────────────────

static Scr scr = S_MENU, alertBack = S_MENU, doneBack = S_MENU;
static int menuSel = 0, setSel = 0, listSel = 0;
static float sweepFrom = UI_MENU_A[0], sweepTo = UI_MENU_A[0];
static uint32_t sweepAt = 0, lastInput = 0, doneUntil = 0;
static bool flushNext = true, screenOff = false;
static UiView v;
static UiRow rows[UI_MAX_ROWS];

static const char *TOOL_NAME[12] = {"WIFI SCAN", "CHANNELS", "SIGNAL HUNT", "WHO'S ON", "NEW DEVICE ALERT", "HEALTH",
                                    "OUTAGE LOG", "PORT CHECK", "BLE SCAN", "TRACKER CHECK", "FIND IT", "GUEST QR"};
static const char *TOOL_SUB[12] = {"networks around you", "find the quietest channel", "walk toward the router",
                                   "devices on your Wi-Fi", "know when someone joins", "ping, loss and DNS",
                                   "every drop, day and night", "spot risky open ports", "bluetooth around you",
                                   "is a tag following you?", "locate your own earbuds", "scan to join guest Wi-Fi"};
static const char *GROUP_NAME[4] = {"WI-FI", "MY NETWORK", "BLUETOOTH", "EXTRAS"};

static void cp(char *d, size_t n, const char *s) { snprintf(d, n, "%s", s); }
#define CP(d, s) cp(d, sizeof(d), s)

// ── QR codes ────────────────────────────────────────────────────────────────
static uint8_t qrBits[41 * 41];
static int qrSize = 0;
static char qrText[160] = "";
static void copyQr(esp_qrcode_handle_t q) {
  int n = esp_qrcode_get_size(q);
  if (n > 41) { qrSize = 0; return; }
  qrSize = n;
  for (int y = 0; y < n; y++)
    for (int x = 0; x < n; x++) qrBits[y * n + x] = esp_qrcode_get_module(q, x, y);
}
static void makeQr(const char *text) {
  if (!strcmp(text, qrText)) return;
  snprintf(qrText, sizeof qrText, "%s", text);
  qrSize = 0;
  if (!text[0]) return;
  esp_qrcode_config_t cfg = ESP_QRCODE_CONFIG_DEFAULT();
  cfg.display_func = copyQr;
  cfg.max_qrcode_version = 6;
  cfg.qrcode_ecc_level = ESP_QRCODE_ECC_LOW;
  esp_qrcode_generate(&cfg, text);
}
static void wifiQrEscape(char *out, size_t n, const char *s) {
  size_t k = 0;
  for (; *s && k + 2 < n; s++) {
    if (strchr("\\;,:\"", *s)) out[k++] = '\\';
    out[k++] = *s;
  }
  out[k] = 0;
}

// ── Devices on the network ──────────────────────────────────────────────────
static LanHost *hosts = nullptr;      // PSRAM, sorted by address
static int hostN = 0;
static uint32_t lastSweepAt = 0, sweepsSeen = 0;
static uint32_t hostOrder(uint32_t ipNet) { return ntohl(ipNet); }
static void readHosts() {
  // the first look fills in live; later ones keep showing the last full list until they finish
  hostN = lanHosts(hosts, LAN_MAX, lanSweeping() && !lanSweeps());
  for (int i = 1; i < hostN; i++)
    for (int j = i; j > 0 && hostOrder(hosts[j].ip) < hostOrder(hosts[j - 1].ip); j--) {
      LanHost t = hosts[j];
      hosts[j] = hosts[j - 1];
      hosts[j - 1] = t;
    }
}
static const char *devName(const LanHost &h) {
  for (int i = 0; i < myNameN; i++)
    if (!memcmp(myNames[i].mac, h.mac, 6)) return myNames[i].name;
  if (h.self) return "This JogDeck";
  if (h.name[0]) return h.name;
  if (h.gateway) return "Router";
  return "Unknown";
}
static void macText(char *out, size_t n, const uint8_t *m) {
  snprintf(out, n, "%02X:%02X:%02X:%02X:%02X:%02X", m[0], m[1], m[2], m[3], m[4], m[5]);
}
static void ipText(char *out, size_t n, uint32_t ipNet) {
  uint32_t h = ntohl(ipNet);
  snprintf(out, n, "%lu.%lu.%lu.%lu", (unsigned long)(h >> 24), (unsigned long)((h >> 16) & 255),
           (unsigned long)((h >> 8) & 255), (unsigned long)(h & 255));
}
static int lastOctet(uint32_t ipNet) { return ntohl(ipNet) & 255; }

// After each look: learn, or find the new ones
static uint8_t alertMac[6];
static uint32_t alertIp = 0;
static bool alertTest = false;
static uint32_t alertAt = 0;
static void startAlert(const LanHost *h) {
  alertTest = h == nullptr;
  if (h) { memcpy(alertMac, h->mac, 6); alertIp = h->ip; }
  if (scr != S_ALERT) alertBack = scr == S_DONE ? doneBack : scr;
  scr = S_ALERT;
  alertAt = millis();
  if (screenOff) { screenOff = false; JogDeck.brightness(bright); }
  for (int k = 0; k < 3; k++) { beep(880, 90); beep(0, 50); beep(1320, 120); beep(0, 160); }
}
static void afterSweep() {
  static LanHost all[LAN_MAX];
  int n = lanHosts(all, LAN_MAX, false);
  if (!n) return;
  if (learnLooks < 3) {
    for (int i = 0; i < n; i++) remember(all[i].mac);
    learned = true;
    learnLooks++;
    knownSave();
    return;
  }
  for (int i = 0; i < n; i++) {
    if (all[i].self || knownAt(all[i].mac) >= 0) continue;
    bool told = false;
    for (int k = 0; k < seenNewN; k++) told |= !memcmp(seenNew[k], all[i].mac, 6);
    if (told) continue;
    if (seenNewN < 32) memcpy(seenNew[seenNewN++], all[i].mac, 6);
    if (watchOn && scr != S_ALERT) { startAlert(&all[i]); break; }
  }
}

// ── Wi-Fi lists ─────────────────────────────────────────────────────────────
static WNet nets[WIFI_MAX];
static int netN = 0, sortMode = 0;   // 0 signal, 1 name, 2 channel
static uint32_t netsFrom = 0, netsAt = 0;
static bool waitScan = false;     // the scanning screen, until the scan the person waits for is in
static uint8_t selBssid[6];
static uint8_t netCh = 0, netEnc = 0;
static char netName[33] = "";
static int8_t curve[139];
static uint32_t curveAt = 0;
static void readNets() {
  netN = wifiNets(nets, WIFI_MAX);
  if (netsFrom != wifiScans()) { netsFrom = wifiScans(); netsAt = millis(); waitScan = false; }
  if (sortMode == 1) {
    for (int i = 1; i < netN; i++)
      for (int j = i; j > 0 && strcasecmp(nets[j].ssid[0] ? nets[j].ssid : "~", nets[j - 1].ssid[0] ? nets[j - 1].ssid : "~") < 0; j--) {
        WNet t = nets[j]; nets[j] = nets[j - 1]; nets[j - 1] = t;
      }
  } else if (sortMode == 2) {
    for (int i = 1; i < netN; i++)
      for (int j = i; j > 0 && nets[j].ch < nets[j - 1].ch; j--) {
        WNet t = nets[j]; nets[j] = nets[j - 1]; nets[j - 1] = t;
      }
  }
}
static const char *netLabel(const WNet &w) { return w.ssid[0] ? w.ssid : "(hidden)"; }
static bool encBad(uint8_t e) { return e == WE_OPEN || e == WE_WEP || e == WE_WPA; }
static const char *badNote(uint8_t e) {
  return e == WE_OPEN ? "NO PASSWORD \xC2\xB7 CARE" : e == WE_WEP ? "OLD LOCK \xC2\xB7 NOT SAFE" : "OLD LOCK \xC2\xB7 UPDATE IT";
}

// ── SIGNAL HUNT / FIND IT ───────────────────────────────────────────────────
static int huntDbm = -128, huntPeak = -128;
static uint32_t nextBeep = 0, beepAt = 0;
static int8_t hist[16];              // FIND IT: smoothed dBm every 250 ms
static int histN = 0;
static uint32_t histAt = 0;
static uint8_t findAddr[6];
static char findName[24] = "";
static uint8_t findType = BT_T_UNKNOWN;
static int findDbm = -128, findPeak = -128;
static uint32_t findHeard = 0;

// ── PORT CHECK ──────────────────────────────────────────────────────────────
static uint32_t portIp = 0;
static char portName[32] = "";
static int portFirst = 0;
static bool portRisky(uint16_t p) { return p == 23 || p == 21 || p == 5900; }

static BDev bl[BLE_MAX];          // a Bluetooth list to work in
static void viewTrackRes(uint32_t ms);
static void viewWhos(uint32_t ms);

// ── TRACKER CHECK ───────────────────────────────────────────────────────────

static Trk trk[32];
static int trkN = 0;
static uint32_t trackStart = 0, trackSample = 0;
static int trackTotal = 1200;        // s
static int stepSel = 0;
static bool fakeTrack = false;       // serial test: keep the made-up tracker "heard"
static uint32_t trkMinStay() { return (uint32_t)min(600, trackTotal / 2) * 1000; }
static bool trkStaying(const Trk &t, uint32_t now) {
  if (now - t.last > 30000 || t.last - t.first < trkMinStay()) return false;
  uint32_t samples = (t.last - t.first) / 10000 + 1;
  return t.hits * 10 >= samples * 6;
}
static void trackTick(uint32_t now) {
  if (now - trackSample < 10000) return;
  trackSample = now;
  if (fakeTrack && trkN) { trk[0].last = now; trk[0].hits++; }
  BDev *list = bl;
  int n = bleDevices(list, BLE_MAX, 12000);
  for (int i = 0; i < n; i++) {
    if (list[i].track == TR_NONE) continue;
    int at = -1;
    for (int k = 0; k < trkN; k++)
      if (!memcmp(trk[k].addr, list[i].addr, 6)) at = k;
    if (at < 0) {
      if (trkN == 32) continue;
      at = trkN++;
      memcpy(trk[at].addr, list[i].addr, 6);
      trk[at].kind = list[i].track;
      trk[at].first = now;
      trk[at].hits = 0;
    }
    trk[at].last = now;
    trk[at].hits++;
  }
}

// ── Leaving and entering screens ────────────────────────────────────────────
static bool usesBle(Scr s) { return s == S_BLE || s == S_TRACK || s == S_FINDPICK || s == S_FIND; }
static void go(Scr s) {
  Scr was = scr;
  scr = s;
  if (was == S_MENU || was == S_SET) listSel = s == S_OUTAGE ? -1 : 0;   // a tool opens at its top
  if (!usesBle(s) && bleOn()) bleStop();
  if (s != S_NET && s != S_HUNT) wifiFollowStop();
  lanHealth(s == S_HEALTH);
  if (was == S_PORTS && s != S_PORTS) lanPortStop();
  switch (s) {
    case S_WIFI:
    case S_CHAN:
    case S_HUNTPICK:
      if (s == S_WIFI && (was == S_MENU || was == S_SET)) sortMode = 0;
      if (was == S_MENU || was == S_SET || !netN) {
        if (!wifiScanning()) wifiScanStart();
        waitScan = true;
      }
      break;
    case S_WHOS:
    case S_PORTPICK:
      if (settings.online() && !lanSweeping() && (!lanSweeps() || millis() - lastSweepAt > 60000)) {
        lanSweep();
        lastSweepAt = millis();
      }
      break;
    case S_BLE: bleStart(false); break;
    case S_TRACK:
      bleStart(false);
      trkN = 0;
      fakeTrack = false;
      trackStart = trackSample = millis();
      trackTotal = trackMin * 60;
      break;
    case S_FINDPICK: bleStart(false); break;
    case S_FIND:
      bleStart(true);
      histN = 0;
      findDbm = findPeak = -128;
      findHeard = millis();
      break;
    case S_NET:
      for (int i = 0; i < 139; i++) curve[i] = -128;
      curveAt = 0;
      break;
    case S_HUNT: huntDbm = huntPeak = -128; break;
    case S_PHONE:
      if (!settings.online() && !settings.setupOpen()) settings.openSetup();
      break;
    default: break;
  }
  flushNext = true;
}
static void done(const char *title, const char *l2, const char *l3, Scr back) {
  doneBack = back;
  scr = S_DONE;
  doneUntil = millis() + 2500;
  v = UiView();
  v.screen = UI_MESSAGE;
  v.msgIcon = IC_CHECK;
  v.msgIconCol = C_OK;
  v.titleCol = C_OK;
  v.line2Y = 46;
  CP(v.title, title);
  CP(v.line2, l2);
  CP(v.line3, l3);
}

// ── Building the view ───────────────────────────────────────────────────────
static void message(uint8_t icon, uint32_t col, const char *header, const char *title, const char *l2, const char *l3) {
  v.screen = UI_MESSAGE;
  v.msgIcon = icon;
  v.msgIconCol = col;
  CP(v.header, header);
  CP(v.title, title);
  CP(v.line2, l2);
  CP(v.line3, l3);
}
static void notOnline() {
  message(IC_WIFIOFF, C_DIM, "MY NETWORK", "NOT ON WI-FI", "Add your Wi-Fi in phone setup", "MENU \xE2\x86\x92 HOLD \xE2\x86\x92 PHONE SETUP");
}
static float easeOut(float x) { x = x < 0 ? 0 : x > 1 ? 1 : x; return 1 - (1 - x) * (1 - x) * (1 - x); }

static void viewMenu(uint32_t ms) {
  v.screen = UI_MENU;
  float k = easeOut((ms - sweepAt) / 165.0f);
  v.sweep = sweepFrom + (sweepTo - sweepFrom) * k;
  if (scr == S_SET) {
    static const char *SN[3] = {"PHONE SETUP", "SOUND: ON", "APPS"};
    static const uint8_t SI[3] = {IC_PHONE, IC_SOUND, IC_APPS};
    snprintf(v.header, sizeof v.header, "SETTINGS  %d/3", setSel + 1);
    CP(v.title, setSel == 1 ? (soundOn ? "SOUND: ON" : "SOUND: OFF") : SN[setSel]);
    if (setSel == 0) CP(v.line2, "Wi-Fi, guest QR, names");
    else if (setSel == 1) CP(v.line2, "beeps and alert tone");
    else if (JogDeckApps.updateAvailable()) snprintf(v.line2, sizeof v.line2, "NEW %s \xC2\xB7 update or apps", JogDeckApps.latest());
    else CP(v.line2, "v" APP_VERSION " \xC2\xB7 all JogDeck apps");
    v.icon = SI[setSel];
    v.angles = UI_SET_A;
    v.groups = UI_SET_G;
    v.dots = 3;
    v.sel = setSel;
    return;
  }
  snprintf(v.header, sizeof v.header, "%s  %02d/12", GROUP_NAME[UI_MENU_G[menuSel]], menuSel + 1);
  CP(v.title, TOOL_NAME[menuSel]);
  CP(v.line2, TOOL_SUB[menuSel]);
  v.icon = menuSel;
  v.angles = UI_MENU_A;
  v.groups = UI_MENU_G;
  v.dots = 12;
  v.sel = menuSel;
}

static void netRow(UiRow &r, const WNet &w) {
  r = UiRow();
  CP(r.name, netLabel(w));
  snprintf(r.right, sizeof r.right, "%d", w.rssi);
  r.dbm = w.rssi;
  r.icon = IC_NONE;
  r.bad = encBad(w.enc);
}
static bool firstScanShowing(uint32_t ms) { return waitScan && wifiScanning(); }
static void viewScanning(uint32_t ms) {
  v.screen = UI_WIFI;
  v.scanning = true;
  CP(v.header, "SCANNING 2.4 GHz");
  CP(v.title, "SCANNING");
  float p = min(1.0f, (ms - wifiScanBegan()) / 2200.0f);
  v.progress = p;
  snprintf(v.line2, sizeof v.line2, "CH %d OF 13", (int)min(13.0f, 1 + p * 12));
  int n = min(netN, 4);
  for (int k = 0; k < n; k++) netRow(rows[k], nets[k]);
  v.rows = rows;
  v.rowCount = n;
}
static void viewWifi(uint32_t ms) {
  if (firstScanShowing(ms)) { viewScanning(ms); return; }
  v.screen = UI_WIFI;
  snprintf(v.header, sizeof v.header, "%d NETS \xC2\xB7 %d HIDDEN", netN, wifiHidden());
  static const char *SORTS[3] = {"SIGNAL", "NAME", "CHANNEL"};
  rows[0] = UiRow();
  rows[0].sortRow = true;
  snprintf(rows[0].name, sizeof rows[0].name, "SORT: %s", SORTS[sortMode]);
  int n = min(netN, UI_MAX_ROWS - 1);
  for (int i = 0; i < n; i++) netRow(rows[i + 1], nets[i]);
  v.rows = rows;
  v.rowCount = n + 1;
  listSel = constrain(listSel, 0, n);
  v.sel = listSel;
  if (listSel == 0) {
    snprintf(v.line2, sizeof v.line2, "NOW: BY %s", SORTS[sortMode]);
    snprintf(v.line3, sizeof v.line3, "PRESS: BY %s", SORTS[(sortMode + 1) % 3]);
    return;
  }
  const WNet &w = nets[listSel - 1];
  CP(v.title, netLabel(w));
  v.dbm = w.rssi;
  v.channel = w.ch;
  CP(v.enc, wifiEncName(w.enc));
  v.encBad = encBad(w.enc);
  CP(v.badNote, badNote(w.enc));
  CP(v.line3, "PRESS FOR DETAILS");
}
static void viewNet(uint32_t ms) {
  v.screen = UI_NETDETAIL;
  CP(v.title, netName);
  uint32_t age;
  int r = wifiFollowRssi(&age);
  if (age > 4000) r = -128;
  v.dbm = r;
  macText(v.mac, sizeof v.mac, selBssid);
  v.channel = netCh;
  CP(v.enc, wifiEncName(netEnc));
  v.encBad = encBad(netEnc);
  if (ms - curveAt >= 400) {
    curveAt = ms;
    memmove(curve, curve + 1, 138);
    curve[138] = r > -128 ? (int8_t)r : -128;
  }
  memcpy(v.curve, curve, 139);
}
static void viewChannels(uint32_t ms) {
  if (firstScanShowing(ms)) { viewScanning(ms); return; }
  v.screen = UI_CHANNELS;
  double score[14] = {0};
  for (int i = 0; i < netN; i++) {
    double p = pow(10, (nets[i].rssi + 100) / 20.0);
    for (int c = 1; c <= 13; c++) {
      int d = abs(c - nets[i].ch);
      if (d < 4) score[c] += p * (1 - d / 4.0);
    }
  }
  // strongest first in each column
  static WNet byRssi[WIFI_MAX];
  int n = wifiNets(byRssi, WIFI_MAX);
  for (int i = 0; i < n; i++) {
    int c = byRssi[i].ch;
    if (c < 1 || c > 13) continue;
    if (v.chanN[c] < 8) v.chan[c][v.chanN[c]] = byRssi[i].rssi;
    v.chanN[c]++;
  }
  int best = 1;
  for (int c : {1, 6, 11})
    if (score[c] < score[best]) best = c;
  v.best = n ? best : 0;
  v.progress = min(1.0f, (ms - netsAt) / 700.0f);
}
static void viewHuntPick(uint32_t ms) {
  if (firstScanShowing(ms)) { viewScanning(ms); return; }
  v.screen = UI_WIFI;
  int n = 0;
  for (int i = 0; i < netN && n < UI_MAX_ROWS; i++) netRow(rows[n++], nets[i]);
  snprintf(v.header, sizeof v.header, "HUNT \xC2\xB7 PICK A NETWORK");
  v.rows = rows;
  v.rowCount = n;
  if (!n) { CP(v.title, "NO NETWORKS"); CP(v.line3, "PRESS: LOOK AGAIN"); return; }
  listSel = constrain(listSel, 0, n - 1);
  v.sel = listSel;
  const WNet &w = nets[listSel];
  CP(v.title, netLabel(w));
  v.dbm = w.rssi;
  v.channel = w.ch;
  CP(v.enc, wifiEncName(w.enc));
  CP(v.line3, "PRESS: HUNT");
}
static void viewHunt(uint32_t ms) {
  v.screen = UI_HUNT;
  snprintf(v.header, sizeof v.header, "HUNT \xC2\xB7 %s", netName);
  uint32_t age;
  int r = wifiFollowRssi(&age);
  if (age > 3000) r = -128;
  if (r > -128) {
    huntDbm = huntDbm > -128 ? (huntDbm * 2 + r) / 3 : r;
    if (huntDbm > huntPeak) huntPeak = huntDbm;
  } else {
    huntDbm = -128;
  }
  v.dbm = huntDbm;
  v.peak = huntPeak;
  if (huntPeak > -128) snprintf(v.line2, sizeof v.line2, "dBm   PEAK %d", huntPeak);
  else CP(v.line2, "dBm   listening");
  float f = huntDbm > -128 ? constrain((huntDbm + 90) / 60.0f, 0.0f, 1.0f) : 0;
  int rate = (int)lroundf(1 + f * 9);
  if (huntDbm > -128) {
    snprintf(v.line3, sizeof v.line3, "%d BEEPS/S", rate);
    if ((int32_t)(ms - nextBeep) >= 0) {
      nextBeep = ms + 1000 / rate;
      beepAt = ms;
      beep(600 + (int)(f * 1400), 30);
    }
  } else {
    CP(v.line3, "WALK AROUND");
  }
  v.beepOn = ms - beepAt < 90;
}

static void devRow(UiRow &r, const LanHost &h) {
  r = UiRow();
  CP(r.name, devName(h));
  snprintf(r.right, sizeof r.right, ".%d", lastOctet(h.ip));
  snprintf(r.sub, sizeof r.sub, ".%d \xC2\xB7 %s", lastOctet(h.ip), lanVendor(h.mac));
  r.isNew = !h.self && isNewDev(h.mac);
  r.icon = IC_NONE;
}
static void viewWhos(uint32_t ms) {
  if (!settings.online() && !hostN) { notOnline(); return; }
  v.screen = UI_WHOSON;
  int n = min(hostN, UI_MAX_ROWS), nw = 0;
  for (int i = 0; i < n; i++) {
    devRow(rows[i], hosts[i]);
    nw += rows[i].isNew;
  }
  v.rows = rows;
  v.rowCount = n;
  listSel = constrain(listSel, 0, max(0, n - 1));
  v.sel = listSel;
  v.count = hostN;
  v.newCount = nw;
  v.sweep = (ms % 3000) / 3000.0f * 360;
  v.blipCount = min(n, 48);
  for (int i = 0; i < v.blipCount; i++) {
    const uint8_t *m = hosts[i].mac;
    v.blips[i] = {(int16_t)((m[3] * 7 + m[4] * 13 + m[5] * 31) % 360), (uint8_t)(8 + lastOctet(hosts[i].ip) % 23), rows[i].isNew,
                  rows[i].isNew ? (uint32_t)C_HOT : (uint32_t)C_AMB};
  }
  if (lanSweeping()) snprintf(v.line3, sizeof v.line3, "looking\xE2\x80\xA6 %d%%", lanProgress());
}
static void viewDev(uint32_t ms) {
  if (!hostN) { go(S_WHOS); viewWhos(ms); return; }
  listSel = constrain(listSel, 0, hostN - 1);
  const LanHost &h = hosts[listSel];
  v.screen = UI_DEVDETAIL;
  snprintf(v.header, sizeof v.header, "DEVICE %02d/%02d", listSel + 1, hostN);
  CP(v.title, devName(h));
  ipText(v.line2, sizeof v.line2, h.ip);
  macText(v.mac, sizeof v.mac, h.mac);
  v.encBad = !h.self && isNewDev(h.mac);
  int k = knownAt(h.mac);
  char seen[32];
  if (h.self) CP(seen, "this is me");
  else if (k < 0) CP(seen, learned ? "new \xC2\xB7 press: remember" : "first look");
  else if (!known[k].first || !clockSet()) CP(seen, "known");
  else {
    int d = (int)((unixNow() - known[k].first) / 86400);
    if (d < 1) CP(seen, "first seen today");
    else snprintf(seen, sizeof seen, "first seen %d d ago", d);
  }
  snprintf(v.line3, sizeof v.line3, "%s \xC2\xB7 %s", lanVendor(h.mac), seen);
}
static void viewWatch(uint32_t ms) {
  if (!settings.online()) { notOnline(); return; }
  v.screen = UI_WATCH;
  CP(v.header, "NEW DEVICE ALERT");
  CP(v.title, watchOn ? "WATCHING" : "PAUSED");
  v.titleCol = watchOn ? C_AMB : C_DIM;
  if (lightOn && soundOn) snprintf(v.line2, sizeof v.line2, "%d KNOWN \xC2\xB7 LIGHT + SOUND ON", knownN);
  else if (!lightOn && !soundOn) snprintf(v.line2, sizeof v.line2, "%d KNOWN \xC2\xB7 SCREEN ONLY", knownN);
  else snprintf(v.line2, sizeof v.line2, "%d KNOWN \xC2\xB7 %s ON", knownN, lightOn ? "LIGHT" : "SOUND");
  CP(v.line3, ((ms / 3000) & 1) ? "UP/DOWN: PAUSE OR WATCH" : "PRESS: TEST ALERT");
  v.ping = watchOn;
}
static void viewAlert(uint32_t ms) {
  v.screen = UI_ALERT;
  if (alertTest) {
    CP(v.title, "TEST ALERT");
    CP(v.line2, "This is how it looks");
    CP(v.line3, "press or hold: close");
    return;
  }
  CP(v.title, "NEW DEVICE");
  LanHost h = {};
  h.ip = alertIp;
  memcpy(h.mac, alertMac, 6);
  for (int i = 0; i < hostN; i++)
    if (!memcmp(hosts[i].mac, alertMac, 6)) h = hosts[i];
  snprintf(v.line2, sizeof v.line2, "%s \xC2\xB7 .%d", devName(h), lastOctet(h.ip));
  snprintf(v.line3, sizeof v.line3, "%s \xC2\xB7 just joined", lanVendor(h.mac));
}
static void viewHealth(uint32_t ms) {
  LanSample s[60];
  int n = lanSamples(s, 60);
  if (!settings.online() && !n) { notOnline(); return; }   // a drop while watching shows as DOWN
  v.screen = UI_HEALTH;
  CP(v.header, "HEALTH \xC2\xB7 LAST 60 s");
  for (int i = 0; i < 60; i++) v.lat[i] = -2;
  int lost = 0, slow = 0, last3 = 0;
  for (int i = 0; i < n; i++) {
    v.lat[60 - n + i] = s[i].net >= 0 ? s[i].net : -1;
    if (s[i].net < 0) lost++;
    else if (s[i].net >= 150) slow++;
    if (i >= n - 3 && s[i].net < 0) last3++;
  }
  if (!n) { v.verdict = 3; CP(v.title, "CHECKING"); }
  else if ((n >= 3 && last3 == 3) || !settings.online()) { v.verdict = 2; CP(v.title, "DOWN"); v.titleFont = F_B32; }
  else if (lost * 10 >= n || slow * 2 >= n - lost) { v.verdict = 1; CP(v.title, "SLOW"); v.titleFont = F_B32; }
  else { v.verdict = 0; CP(v.title, "NETWORK OK"); }
  char gw[8] = "--", net[8] = "--";
  if (n && s[n - 1].gw >= 0) snprintf(gw, sizeof gw, "%d", s[n - 1].gw);
  if (n && s[n - 1].net >= 0) snprintf(net, sizeof net, "%d", s[n - 1].net);
  static uint32_t showIpUntil = 0;
  if (listSel == 1) { showIpUntil = ms + 6000; listSel = 0; }
  if ((int32_t)(showIpUntil - ms) > 0)
    snprintf(v.line2, sizeof v.line2, "PUBLIC IP %s", lanPublicOk() > 0 ? lanPublicIp() : lanPublicOk() == 0 ? "failed" : "...");
  else
    snprintf(v.line2, sizeof v.line2, "ROUTER %s  NET %s ms", gw, net);
  snprintf(v.loss, sizeof v.loss, "LOSS %d%%", n ? lost * 100 / n : 0);
  v.checks[0] = n ? (s[n - 1].gw >= 0 ? 1 : 0) : -1;
  v.checks[1] = lanDnsOk();
  v.checks[2] = lanPublicOk();
}
static void viewOutage(uint32_t ms) {
  if (!clockSet()) {
    message(IC_OUTAGE, C_DIM, "OUTAGE LOG", "NO CLOCK YET", settings.online() ? "Setting the time..." : "Join Wi-Fi to set the time",
            "The log needs the time of day");
    return;
  }
  v.screen = UI_OUTAGE;
  uint32_t now = unixNow(), today = dayStart(now), week = now - 7 * 86400;
  int weekN = 0;
  uint32_t weekS = 0;
  v.segCount = 0;
  auto addSeg = [&](uint32_t a, uint32_t b) {
    if (b > week) { weekN++; weekS += b - max(a, week); }
    if (b > today && v.segCount < 32) {
      v.segs[v.segCount++] = {(int16_t)(a > today ? minuteOfDay(a) : 0), (int16_t)minuteOfDay(b)};
    }
  };
  for (int i = 0; i < outN; i++) addSeg(outs[i].a, outs[i].b);
  if (downAt) addSeg(downAt, now);
  v.count = v.segCount;
  CP(v.title, "OUTAGES TODAY");
  snprintf(v.line2, sizeof v.line2, "WEEK %d \xC2\xB7 %lu MIN DOWN", weekN, (unsigned long)((weekS + 59) / 60));
  v.nowMin = minuteOfDay(now);
  v.fromMin = monitorFrom > today ? minuteOfDay(monitorFrom) : 0;
  if (!v.segCount) {
    CP(v.header, "");
    CP(v.line3, downAt ? "DOWN NOW" : "NO DROPS");
    v.segSel = -1;
    return;
  }
  if (listSel < 0 || listSel >= v.segCount) listSel = v.segCount - 1;
  v.segSel = listSel;
  const UiSeg &s = v.segs[listSel];
  int len = s.b - s.a;
  bool now_ = downAt && listSel == v.segCount - 1;
  snprintf(v.header, sizeof v.header, "%02d:%02d \xC2\xB7 %s%d MIN", s.a / 60, s.a % 60, now_ ? "NOW " : "", len < 1 ? 1 : len);
  if (len < 1) snprintf(v.header, sizeof v.header, "%02d:%02d \xC2\xB7 <1 MIN", s.a / 60, s.a % 60);
  snprintf(v.line3, sizeof v.line3, "%d OF %d", listSel + 1, v.segCount);
}
static int portHosts(int *idx) {                // devices that can be checked: not JogDeck itself
  int n = 0;
  for (int i = 0; i < hostN && n < UI_MAX_ROWS; i++)
    if (!hosts[i].self) idx[n++] = i;
  return n;
}
static void viewPortPick(uint32_t ms) {
  if (!settings.online()) { notOnline(); return; }
  int idx[UI_MAX_ROWS];
  int n = portHosts(idx);
  if (!n) {
    message(IC_PORTS, C_AMB, "PORT CHECK", lanSweeping() ? "LOOKING" : "NO DEVICES", lanSweeping() ? "finding your devices first" : "press to look again",
            "only devices on your own Wi-Fi");
    return;
  }
  v.screen = UI_PICK;
  CP(v.header, "PICK A DEVICE");
  for (int k = 0; k < n; k++) {
    const LanHost &h = hosts[idx[k]];
    rows[k] = UiRow();
    CP(rows[k].name, devName(h));
    snprintf(rows[k].right, sizeof rows[k].right, ".%d", lastOctet(h.ip));
    rows[k].icon = IC_NONE;
  }
  v.rows = rows;
  v.rowCount = n;
  listSel = constrain(listSel, 0, n - 1);
  v.sel = listSel;
  const LanHost &h = hosts[idx[listSel]];
  CP(v.title, devName(h));
  ipText(v.line2, sizeof v.line2, h.ip);
  CP(v.line3, "PRESS: START");
}
static void viewPorts(uint32_t ms) {
  v.screen = UI_PORTS;
  uint8_t st[LAN_PORTS];
  lanPortStates(st);
  int done_ = 0, open = 0, risky = 0;
  uint16_t firstRisky = 0;
  for (int i = 0; i < LAN_PORTS; i++) {
    v.ports[i] = {LAN_PORT_LIST[i], st[i], portRisky(LAN_PORT_LIST[i])};
    if (st[i]) done_++;
    if (st[i] == 1) { open++; if (v.ports[i].risky) { risky++; if (!firstRisky) firstRisky = LAN_PORT_LIST[i]; } }
  }
  v.portCount = LAN_PORTS;
  v.portsDone = done_;
  v.portFirst = constrain(portFirst, 0, LAN_PORTS - 5);
  bool busy = lanPortsBusy();
  static bool wasBusy = false;
  if (wasBusy && !busy) {                         // done: show the first risky open port
    for (int i = 0; i < LAN_PORTS; i++)
      if (st[i] == 1 && v.ports[i].risky) { portFirst = constrain(i - 2, 0, LAN_PORTS - 5); break; }
    v.portFirst = portFirst;
  }
  wasBusy = busy;
  v.running = busy;
  if (busy) {
    snprintf(v.header, sizeof v.header, "PORT CHECK \xC2\xB7 %s", portName);
    CP(v.title, "CHECKING");
    snprintf(v.line2, sizeof v.line2, "%d OF %d PORTS", done_, LAN_PORTS);
    return;
  }
  snprintf(v.header, sizeof v.header, "PORT CHECK \xC2\xB7 %s .%d", portName, lastOctet(portIp));
  if (risky) {
    v.titleCol = C_RED;
    if (firstRisky == 23) { CP(v.title, "TELNET OPEN"); CP(v.line2, "TURN TELNET OFF IN ITS SETTINGS"); }
    else if (firstRisky == 21) { CP(v.title, "FTP OPEN"); CP(v.line2, "FTP SENDS PASSWORDS UNLOCKED"); }
    else { CP(v.title, "VNC OPEN"); CP(v.line2, "SCREEN SHARING IS ON"); }
    snprintf(v.line3, sizeof v.line3, "%d RISKY \xC2\xB7 %d OPEN \xC2\xB7 %d CHECKED", risky, open, LAN_PORTS);
  } else {
    v.titleCol = C_OK;
    CP(v.title, "ALL CLEAR");
    CP(v.line2, "NO RISKY PORTS FOUND");
    snprintf(v.line3, sizeof v.line3, "%d OPEN \xC2\xB7 %d CHECKED", open, LAN_PORTS);
  }
}

static void bleRow(UiRow &r, const BDev &d) {
  r = UiRow();
  CP(r.name, d.name[0] ? d.name : "Unnamed");
  r.icon = d.type;                       // UiBleType has the same order as BType
  snprintf(r.right, sizeof r.right, "%d", d.avg);
  if (d.track) snprintf(r.sub, sizeof r.sub, "TRACKER \xC2\xB7 %s", bleTrackName(d.track));
  else snprintf(r.sub, sizeof r.sub, "%s \xC2\xB7 %d dBm", bleTypeName(d.type), d.avg);
  r.hot = d.type == BT_T_TAG;
}
static void viewBle(uint32_t ms) {
  v.screen = UI_BLE;
  int n = bleDevices(bl, BLE_MAX, 30000);
  int phones = 0, wear = 0;
  for (int i = 0; i < n; i++) {
    if (bl[i].type == BT_T_PHONE) phones++;
    if (bl[i].type == BT_T_WATCH || bl[i].type == BT_T_HEAD) wear++;
  }
  v.count = n;
  int people = max(phones, (wear + 1) / 2);
  if (people) snprintf(v.crowd, sizeof v.crowd, "~%d", people);
  int k = min(n, UI_MAX_ROWS);
  for (int i = 0; i < k; i++) bleRow(rows[i], bl[i]);
  v.rows = rows;
  v.rowCount = k;
  listSel = constrain(listSel, 0, max(0, k - 1));
  v.sel = listSel;
}
static void viewTrack(uint32_t ms) {
  int el = (ms - trackStart) / 1000;
  if (el >= trackTotal) { go(S_TRACKRES); viewTrackRes(ms); return; }
  v.screen = UI_TRACKSCAN;
  v.elapsed = el;
  v.total = trackTotal;
  CP(v.header, "TRACKER CHECK");
  CP(v.title, "CHECKING");
  snprintf(v.line2, sizeof v.line2, "%02d:%02d / %02d:%02d", el / 60, el % 60, trackTotal / 60, trackTotal % 60);
  int passed = 0, staying = 0, near = 0;
  v.blipCount = 0;
  for (int i = 0; i < trkN; i++) {
    bool here = ms - trk[i].last <= 30000;
    if (trkStaying(trk[i], ms)) staying++;
    else if (!here) passed++;
    if (here) {
      near++;
      if (v.blipCount < 48)
        v.blips[v.blipCount++] = {(int16_t)((trk[i].addr[4] * 13 + trk[i].addr[5] * 31) % 360), (uint8_t)(8 + trk[i].addr[3] % 20),
                                  false, (uint32_t)C_DIM};
    }
  }
  if (staying) snprintf(v.line3, sizeof v.line3, "%d staying near, still checking", staying);
  else if (near) snprintf(v.line3, sizeof v.line3, "%d near now, %d passed by", near, passed);
  else if (passed) snprintf(v.line3, sizeof v.line3, "%d passed by, none stayed", passed);
  else CP(v.line3, "no tags around");
}
static void viewTrackRes(uint32_t ms) {
  int staying = 0, passed = 0;
  uint32_t longest = 0;
  for (int i = 0; i < trkN; i++) {
    if (trkStaying(trk[i], trackStart + trackTotal * 1000UL)) {
      staying++;
      longest = max(longest, trk[i].last - trk[i].first);
    } else {
      passed++;
    }
  }
  v.screen = UI_MESSAGE;
  v.msgIconX = 8;
  v.msgX = 48;
  v.line2Font = F_B14;
  v.line2Y = 42;
  snprintf(v.header, sizeof v.header, "TRACKER CHECK \xC2\xB7 %d MIN", trackTotal / 60);
  if (!staying) {
    v.msgIcon = IC_SHIELD;
    v.msgIconCol = C_OK;
    CP(v.title, "NO TRACKERS");
    v.titleCol = C_OK;
    CP(v.line2, "FOLLOWING YOU");
    v.line2Col = C_OK;
    if (passed) snprintf(v.line3, sizeof v.line3, "%d tag%s passed by and left", passed, passed == 1 ? "" : "s");
    else CP(v.line3, "no tags around \xC2\xB7 press: again");
  } else {
    v.msgIcon = IC_TAG;
    v.msgIconCol = C_AMB;
    snprintf(v.title, sizeof v.title, "%d TRACKER%s", staying, staying == 1 ? "" : "S");
    if (longest < 60000) CP(v.line2, "SEEN FOR <1 MIN");
    else snprintf(v.line2, sizeof v.line2, "SEEN FOR %lu MIN", (unsigned long)(longest / 60000));
    v.line2Col = C_AMB;
    CP(v.line3, "PRESS: WHAT TO DO");
    v.ping = true;
  }
}
static void viewSteps(uint32_t ms) {
  static const char *A[3] = {"Check bags, pockets", "Make it ring with an", "Still worried? Talk to"};
  static const char *B[3] = {"and your car.", "item-finder app.", "a friend or the police."};
  v.screen = UI_STEPS;
  stepSel = constrain(stepSel, 0, 2);
  snprintf(v.header, sizeof v.header, "WHAT TO DO  %d/3", stepSel + 1);
  CP(v.title, A[stepSel]);
  CP(v.line2, B[stepSel]);
  CP(v.line3, stepSel < 2 ? "DOWN: NEXT STEP" : "HOLD: BACK TO MENU");
  v.sel = stepSel;
  v.count = 3;
}
static int findList(BDev *out) {                // own devices worth finding: named or typed, heard lately
  int n = bleDevices(bl, BLE_MAX, 20000), k = 0;
  for (int i = 0; i < n && k < UI_MAX_ROWS; i++)
    if (bl[i].name[0] || (bl[i].type != BT_T_UNKNOWN && bl[i].type != BT_T_BEACON)) out[k++] = bl[i];
  return k;
}
static BDev pick[UI_MAX_ROWS];
static int pickN = 0;
static void viewFindPick(uint32_t ms) {
  pickN = findList(pick);
  v.screen = UI_PICK;
  CP(v.header, "FIND IT \xC2\xB7 MY DEVICES");
  for (int i = 0; i < pickN; i++) {
    rows[i] = UiRow();
    if (pick[i].name[0]) CP(rows[i].name, pick[i].name);
    else snprintf(rows[i].name, sizeof rows[i].name, "%s %02X%02X", bleTypeName(pick[i].type), pick[i].addr[4], pick[i].addr[5]);
    rows[i].icon = pick[i].type;
    snprintf(rows[i].right, sizeof rows[i].right, "%d", pick[i].avg);
  }
  v.rows = rows;
  v.rowCount = pickN;
  if (!pickN) {
    CP(v.title, "LISTENING");
    CP(v.line2, "wake your device");
    CP(v.line3, "it shows up here");
    return;
  }
  listSel = constrain(listSel, 0, pickN - 1);
  v.sel = listSel;
  CP(v.title, rows[listSel].name);
  CP(v.line2, bleTypeName(pick[listSel].type));
  CP(v.line3, "PRESS: START");
}
static void viewFind(uint32_t ms) {
  BDev d;
  bool got = bleGet(findAddr, d) && ms - d.last < 5000;
  if (!got && findName[0]) {                    // its address changed: the same name will do
    int n = bleDevices(bl, BLE_MAX, 3000);
    for (int i = 0; i < n; i++)
      if (!strcmp(bl[i].name, findName)) { d = bl[i]; memcpy(findAddr, d.addr, 6); got = true; break; }
  }
  if (got) { findDbm = d.avg; findHeard = d.last; }
  else if (ms - findHeard > 5000) findDbm = -128;
  if (findDbm > findPeak) findPeak = findDbm;
  if (ms - histAt >= 250) {
    histAt = ms;
    if (histN == 16) memmove(hist, hist + 1, 15), histN = 15;
    hist[histN++] = findDbm > -128 ? findDbm : -128;
  }
  v.screen = UI_FIND;
  snprintf(v.header, sizeof v.header, "FIND IT \xC2\xB7 %s", findName[0] ? findName : bleTypeName(findType));
  v.dbm = findDbm;
  float f = findDbm > -128 ? constrain((findDbm + 90) / 55.0f, 0.0f, 1.0f) : 0;
  v.level = f;
  const char *w = "LOST";
  if (findDbm > -128) {
    w = f > 0.8f ? "HOT" : f > 0.55f ? "WARM" : f > 0.3f ? "COOL" : "COLD";
    if (histN >= 13 && hist[histN - 13] > -128) {
      int d3 = findDbm - hist[histN - 13];
      if (d3 >= 4) w = "WARMER";
      else if (d3 <= -4) w = "COLDER";
    }
  }
  CP(v.word, w);
  if (findPeak > -128) snprintf(v.line2, sizeof v.line2, "PEAK %d", findPeak);
  if (findDbm > -128) {
    int rate = (int)lroundf(1 + f * 9);
    snprintf(v.line3, sizeof v.line3, "%d BEEPS/S", rate);
    if ((int32_t)(ms - nextBeep) >= 0) {
      nextBeep = ms + 1000 / rate;
      beepAt = ms;
      beep(700 + (int)(f * 1500), 25);
    }
  } else {
    CP(v.line3, "NOT HEARD");
  }
  v.beepOn = ms - beepAt < 90;
}
static void viewGuest(uint32_t ms) {
  if (!guestSsid[0]) {
    message(IC_GUEST, C_DIM, "GUEST WI-FI", "NOT SET YET", "Type the guest Wi-Fi in phone setup", "MENU \xE2\x86\x92 HOLD \xE2\x86\x92 PHONE SETUP");
    return;
  }
  char s[80], p[140], q[240];
  wifiQrEscape(s, sizeof s, guestSsid);
  wifiQrEscape(p, sizeof p, guestPass);
  if (guestOpen || !guestPass[0]) snprintf(q, sizeof q, "WIFI:T:nopass;S:%s;;", s);
  else snprintf(q, sizeof q, "WIFI:T:WPA;S:%s;P:%s;;", s, p);
  makeQr(q);
  v.screen = UI_GUEST;
  CP(v.header, "GUEST WI-FI");
  CP(v.title, guestSsid);
  CP(v.line2, "SCAN TO JOIN");
  CP(v.line3, guestOpen || !guestPass[0] ? "open network, no password" : "password set in phone setup");
  v.qr = qrBits;
  v.qrSize = qrSize;
}
static void viewPhone(uint32_t ms) {
  v.screen = UI_MESSAGE;
  v.msgIcon = IC_PHONE;
  v.qrBox = true;
  if (settings.setupOpen() && !settings.online()) {
    CP(v.header, "PHONE SETUP \xC2\xB7 JOIN WI-FI");
    char ap[24];
    CP(ap, settings.apName());
    for (char *c = ap; *c; c++) *c = toupper((uint8_t)*c);
    CP(v.title, ap);
    String a = settings.address();
    if (a.startsWith("http://")) a = a.substring(7);
    snprintf(v.line2, sizeof v.line2, "then open %s", a.c_str());
  } else if (settings.online()) {
    CP(v.header, "PHONE SETUP");
    String a = settings.address();
    if (a.startsWith("http://")) a = a.substring(7);
    CP(v.title, a.c_str());
    v.titleFont = F_B14;
    v.titleY = 22;
    CP(v.line2, "or jogdeck.local");
    v.line2Y = 42;
  } else {
    CP(v.header, "PHONE SETUP");
    CP(v.title, "OPENING");
    CP(v.line2, "one moment");
  }
  CP(v.line3, "HOLD: DONE");
}

static void buildView(uint32_t ms) {
  if (scr == S_DONE) {
    if ((int32_t)(ms - doneUntil) >= 0) go(doneBack);
    else return;                                  // v keeps the message
  }
  v = UiView();
  switch (scr) {
    case S_MENU:
    case S_SET: viewMenu(ms); break;
    case S_PHONE: viewPhone(ms); break;
    case S_WIFI: viewWifi(ms); break;
    case S_NET: viewNet(ms); break;
    case S_CHAN: viewChannels(ms); break;
    case S_HUNTPICK: viewHuntPick(ms); break;
    case S_HUNT: viewHunt(ms); break;
    case S_WHOS: viewWhos(ms); break;
    case S_DEV: viewDev(ms); break;
    case S_WATCH: viewWatch(ms); break;
    case S_HEALTH: viewHealth(ms); break;
    case S_OUTAGE: viewOutage(ms); break;
    case S_PORTPICK: viewPortPick(ms); break;
    case S_PORTS: viewPorts(ms); break;
    case S_BLE: viewBle(ms); break;
    case S_TRACK: viewTrack(ms); break;
    case S_TRACKRES: viewTrackRes(ms); break;
    case S_STEPS: viewSteps(ms); break;
    case S_FINDPICK: viewFindPick(ms); break;
    case S_FIND: viewFind(ms); break;
    case S_GUEST: viewGuest(ms); break;
    case S_ALERT: viewAlert(ms); break;
    case S_DONE: break;
  }
}

// ── The wheel ───────────────────────────────────────────────────────────────
static void moveSweep(float to) {
  sweepFrom = sweepFrom + (sweepTo - sweepFrom) * easeOut((millis() - sweepAt) / 165.0f);
  sweepTo = to;
  sweepAt = millis();
}
static void openTool(int i) {
  static const Scr T[12] = {S_WIFI, S_CHAN, S_HUNTPICK, S_WHOS, S_WATCH, S_HEALTH, S_OUTAGE, S_PORTPICK, S_BLE, S_TRACK, S_FINDPICK, S_GUEST};
  go(T[i]);
}
static void onWheel(JogEvent e) {
  lastInput = millis();
  if (screenOff) { screenOff = false; JogDeck.brightness(bright); flushNext = true; return; }
  int d = e == JOG_UP ? -1 : e == JOG_DOWN ? 1 : 0;
  switch (scr) {
    case S_MENU:
      if (d) { menuSel = (menuSel + d + 12) % 12; moveSweep(UI_MENU_A[menuSel]); click(); }
      else if (e == JOG_CENTER) openTool(menuSel);
      else if (e == JOG_HOLD) { scr = S_SET; setSel = 0; sweepFrom = sweepTo = UI_SET_A[0]; }
      break;
    case S_SET:
      if (d) { setSel = (setSel + d + 3) % 3; moveSweep(UI_SET_A[setSel]); click(); }
      else if (e == JOG_HOLD) { scr = S_MENU; sweepFrom = sweepTo = UI_MENU_A[menuSel]; }
      else if (e == JOG_CENTER) {
        if (setSel == 0) go(S_PHONE);
        else if (setSel == 1) { soundOn = !soundOn; settings.set("sound", (long)soundOn); click(); }
        else {
          JogDeckApps.open();         // the Apps screen: update, or another program
          lastInput = millis();
          scr = S_MENU;
          sweepFrom = sweepTo = UI_MENU_A[menuSel];
          flushNext = true;
        }
      }
      break;
    case S_PHONE:
      if (e == JOG_HOLD || e == JOG_CENTER) { scr = S_SET; }
      break;
    case S_WIFI:
      if (d) listSel = constrain(listSel + d, 0, netN);
      else if (e == JOG_CENTER) {
        if (listSel == 0) { sortMode = (sortMode + 1) % 3; readNets(); }
        else {
          const WNet &w = nets[listSel - 1];
          memcpy(selBssid, w.bssid, 6);
          netCh = w.ch; netEnc = w.enc;
          CP(netName, netLabel(w));
          wifiFollow(w.bssid, w.ch);
          go(S_NET);
        }
      } else if (e == JOG_HOLD) go(S_MENU);
      break;
    case S_NET:
      if (e == JOG_HOLD || e == JOG_CENTER) go(S_WIFI);
      break;
    case S_CHAN:
      if (e == JOG_CENTER) { wifiScanStart(); waitScan = true; }
      else if (e == JOG_HOLD) go(S_MENU);
      break;
    case S_HUNTPICK:
      if (d) listSel = constrain(listSel + d, 0, max(0, netN - 1));
      else if (e == JOG_CENTER) {
        if (!netN) { wifiScanStart(); waitScan = true; break; }
        const WNet &w = nets[listSel];
        memcpy(selBssid, w.bssid, 6);
        CP(netName, netLabel(w));
        wifiFollow(w.bssid, w.ch);
        go(S_HUNT);
      } else if (e == JOG_HOLD) go(S_MENU);
      break;
    case S_HUNT:
      if (e == JOG_CENTER) huntPeak = huntDbm;
      else if (e == JOG_HOLD) go(S_HUNTPICK);
      break;
    case S_WHOS:
      if (d) listSel = constrain(listSel + d, 0, max(0, hostN - 1));
      else if (e == JOG_CENTER && hostN) go(S_DEV);
      else if (e == JOG_CENTER && settings.online() && !lanSweeping()) { lanSweep(); lastSweepAt = millis(); }
      else if (e == JOG_HOLD) go(S_MENU);
      break;
    case S_DEV:
      if (d) listSel = constrain(listSel + d, 0, max(0, hostN - 1));
      else if (e == JOG_CENTER && hostN) {
        const LanHost &h = hosts[listSel];
        if (!h.self && knownAt(h.mac) < 0) {
          remember(h.mac);
          learned = true;
          knownSave();
          char l2[48];
          snprintf(l2, sizeof l2, ".%d is now a known device", lastOctet(h.ip));
          done("REMEMBERED", l2, "RENAME IT IN PHONE SETUP", S_DEV);
        } else go(S_WHOS);
      } else if (e == JOG_HOLD) go(S_WHOS);
      break;
    case S_WATCH:
      if (d) { watchOn = !watchOn; settings.set("watch", (long)watchOn); click(); }
      else if (e == JOG_CENTER) startAlert(nullptr);
      else if (e == JOG_HOLD) go(S_MENU);
      break;
    case S_ALERT:
      JogDeck.rgb(0, 0, 0);
      JogDeck.speaker.stop();
      if (e == JOG_CENTER && !alertTest) {
        remember(alertMac);
        knownSave();
        char l2[48];
        snprintf(l2, sizeof l2, ".%d is now a known device", lastOctet(alertIp));
        done("REMEMBERED", l2, "RENAME IT IN PHONE SETUP", alertBack);
      } else if (e == JOG_CENTER || e == JOG_HOLD) {
        go(alertBack);
      }
      break;
    case S_HEALTH:
      if (e == JOG_CENTER) listSel = 1;        // show the public address for a while
      else if (e == JOG_HOLD) go(S_MENU);
      break;
    case S_OUTAGE:
      if (d) listSel += d;
      else if (e == JOG_HOLD || e == JOG_CENTER) go(S_MENU);
      break;
    case S_PORTPICK: {
      int idx[UI_MAX_ROWS];
      int n = portHosts(idx);
      if (d) listSel = constrain(listSel + d, 0, max(0, n - 1));
      else if (e == JOG_CENTER) {
        if (!n) { if (settings.online() && !lanSweeping()) { lanSweep(); lastSweepAt = millis(); } break; }
        const LanHost &h = hosts[idx[constrain(listSel, 0, n - 1)]];
        portIp = h.ip;
        CP(portName, devName(h));
        portFirst = 0;
        if (lanPortCheck(portIp)) go(S_PORTS);
      } else if (e == JOG_HOLD) go(S_MENU);
      break;
    }
    case S_PORTS:
      if (d) portFirst = constrain(portFirst + d, 0, LAN_PORTS - 5);
      else if (e == JOG_CENTER && !lanPortsBusy()) lanPortCheck(portIp);
      else if (e == JOG_HOLD) go(S_PORTPICK);
      break;
    case S_BLE:
      if (d) listSel += d;
      else if (e == JOG_CENTER) {
        int n = bleDevices(bl, BLE_MAX, 30000);
        if (listSel < n) {
          memcpy(findAddr, bl[listSel].addr, 6);
          CP(findName, bl[listSel].name);
          findType = bl[listSel].type;
          go(S_FIND);
        }
      } else if (e == JOG_HOLD) go(S_MENU);
      break;
    case S_TRACK:
      if (e == JOG_HOLD) go(S_MENU);
      break;
    case S_TRACKRES: {
      bool found = false;
      for (int i = 0; i < trkN; i++) found |= trkStaying(trk[i], trackStart + trackTotal * 1000UL);
      if (e == JOG_CENTER) {
        if (found) { stepSel = 0; go(S_STEPS); }
        else go(S_TRACK);
      } else if (e == JOG_HOLD) go(S_MENU);
      break;
    }
    case S_STEPS:
      if (d) stepSel = constrain(stepSel + d, 0, 2);
      else if (e == JOG_HOLD) go(S_MENU);
      else if (e == JOG_CENTER) stepSel = (stepSel + 1) % 3;
      break;
    case S_FINDPICK:
      if (d) listSel = constrain(listSel + d, 0, max(0, pickN - 1));
      else if (e == JOG_CENTER && pickN) {
        const BDev &b = pick[constrain(listSel, 0, pickN - 1)];
        memcpy(findAddr, b.addr, 6);
        CP(findName, b.name);
        findType = b.type;
        go(S_FIND);
      } else if (e == JOG_HOLD) go(S_MENU);
      break;
    case S_FIND:
      if (e == JOG_CENTER) findPeak = findDbm;
      else if (e == JOG_HOLD) go(S_FINDPICK);
      break;
    case S_GUEST:
      if (e == JOG_HOLD || e == JOG_CENTER) go(S_MENU);
      break;
    case S_DONE:
      go(doneBack);
      break;
  }
  flushNext = true;
}

// ── Serial debug: drive every tool, print what it found ─────────────────────
//   u d c h       up, down, press, hold
//   i             memory, Wi-Fi, the network tasks
//   w             the last Wi-Fi scan (channel, signal, lock; names only as "joined")
//   b             Bluetooth: counts by type, trackers
//   l             devices on the network (last number, maker, named or not)
//   t <n>         open tool n (1..12)
//   port <n>      PORT CHECK the device .n (own subnet only)
//   x <s>         Wi-Fi off for s seconds (to test the outage log)
//   alert         a test alert
//   tt <s> [fake] a short TRACKER CHECK; "fake" adds a made-up tracker that stays
//   forget        forget the known devices (they are learned again)
//   shot          the frame buffer, raw RGB565
static String cmd;
static uint32_t wifiBackAt = 0;
static void shot() {
  Serial.printf("SHOT %d %d\n", UI_W, UI_H);
  Serial.write((const uint8_t *)JogDeck.display.framebuffer(), UI_W * UI_H * 2);
  Serial.print("\nEND\n");
}
static void info() {
  Serial.printf("heap %u, psram %u, wifi %s, clock %s, screen %d, known %d (learned %d), outages %d%s\n", (unsigned)ESP.getFreeHeap(),
                (unsigned)ESP.getFreePsram(), settings.online() ? "on" : "off", clockSet() ? "set" : "not set", scr, knownN,
                learned, outN, downAt ? " (down now)" : "");
  lanInfo();
  LanLink l;
  lanLink(l);
  Serial.printf("link known %d up %d for %lus\n", l.known, l.up, (unsigned long)((millis() - l.since) / 1000));
}
static void wifiPrint() {
  static WNet all[WIFI_MAX];
  int n = wifiNets(all, WIFI_MAX);
  uint8_t mine[6] = {0};
  if (WiFi.status() == WL_CONNECTED) WiFi.BSSID(mine);
  Serial.printf("wifi: %d networks, %d hidden, scans %lu\n", n, wifiHidden(), (unsigned long)wifiScans());
  for (int i = 0; i < n; i++)
    Serial.printf("  ch %2d %4d dBm %-4s %s\n", all[i].ch, all[i].rssi, wifiEncName(all[i].enc),
                  !memcmp(all[i].bssid, mine, 6) ? "joined" : all[i].ssid[0] ? "" : "hidden");
}
static void blePrint() {
  int n = bleDevices(bl, BLE_MAX, 30000), c[6] = {0}, tr = 0, named = 0;
  for (int i = 0; i < n; i++) { c[bl[i].type]++; tr += bl[i].track != TR_NONE; named += bl[i].name[0] != 0; }
  Serial.printf("ble: %d heard in 30 s (%d named): head %d watch %d phone %d tag %d beacon %d unknown %d, trackers away from owner %d\n",
                n, named, c[0], c[1], c[2], c[3], c[4], c[5], tr);
  for (int i = 0; i < n && i < 12; i++) Serial.printf("  %4d dBm %-10s %s\n", bl[i].avg, bleTypeName(bl[i].type), bleTrackName(bl[i].track));
}
static void lanPrint() {
  readHosts();
  Serial.printf("lan: %d devices, sweeps %lu\n", hostN, (unsigned long)lanSweeps());
  for (int i = 0; i < hostN; i++)
    Serial.printf("  .%-3d %-12s %s%s%s%s\n", lastOctet(hosts[i].ip), lanVendor(hosts[i].mac), hosts[i].name[0] ? "named " : "",
                  hosts[i].self ? "self " : "", hosts[i].gateway ? "gateway " : "", isNewDev(hosts[i].mac) ? "NEW" : "");
}
static JogEvent fromSerial() {
  while (Serial.available()) {
    char c = Serial.read();
    if (!cmd.length() && strchr("udchiwbl", c)) {
      switch (c) {
        case 'u': return JOG_UP;
        case 'd': return JOG_DOWN;
        case 'c': return JOG_CENTER;
        case 'h': return JOG_HOLD;
        case 'i': info(); break;
        case 'w': wifiPrint(); break;
        case 'b': blePrint(); break;
        case 'l': lanPrint(); break;
      }
      continue;
    }
    if (c == '\n' || c == '\r') {
      cmd.trim();
      if (cmd == "shot") shot();
      else if (cmd == "alert") startAlert(nullptr);
      else if (cmd.startsWith("tt ")) {          // a short TRACKER CHECK (test): tt <seconds> [fake]
        menuSel = 9;
        go(S_TRACK);
        trackTotal = constrain(cmd.substring(3).toInt(), 20, 1800);
        if (cmd.endsWith("fake")) {                // one made-up tracker that stays, to see that screen
          trk[0] = {{0xC0, 1, 2, 3, 4, 5}, TR_FINDMY, millis(), millis(), 0};
          trkN = 1;
          fakeTrack = true;
        }
      }
      else if (cmd == "forget") { knownN = 0; learned = false; learnLooks = 0; seenNewN = 0; knownSave(); Serial.println("known devices forgotten"); }
      else if (cmd.startsWith("t ")) {
        int n = cmd.substring(2).toInt();
        if (n >= 1 && n <= 12) { menuSel = n - 1; openTool(menuSel); }
      } else if (cmd.startsWith("port ")) {
        int n = cmd.substring(5).toInt();
        uint32_t me = ntohl((uint32_t)WiFi.localIP());
        uint32_t ip = htonl((me & 0xFFFFFF00) | (n & 255));
        portIp = ip;
        CP(portName, "test");
        portFirst = 0;
        bool ok = lanPortCheck(ip);
        Serial.printf("port check .%d: %s\n", n, ok ? "started" : "refused");
        if (ok) go(S_PORTS);
      } else if (cmd.startsWith("x ")) {
        int s = constrain(cmd.substring(2).toInt(), 1, 120);
        Serial.printf("wifi off for %d s\n", s);
        WiFi.setAutoReconnect(false);
        WiFi.disconnect(false, false);
        wifiBackAt = millis() + s * 1000UL;
      } else if (cmd == "ports") {
        uint8_t st[LAN_PORTS];
        lanPortStates(st);
        for (int i = 0; i < LAN_PORTS; i++) Serial.printf("  %u %s\n", LAN_PORT_LIST[i], st[i] == 1 ? "open" : st[i] == 2 ? "shut" : "...");
      }
      cmd = "";
    } else if (cmd.length() < 24) {
      cmd += c;
    }
  }
  return JOG_NONE;
}

// ── Setup and loop ──────────────────────────────────────────────────────────
static char zoneOptions[2600];

void setup() {
  Serial.begin(115200);
  JogDeck.display.setSpiHz(40000000);
  JogDeck.begin();
  JogDeckApps.begin(settings);  // hold the wheel UP at power-on: update, or install another project

  int n = 0;
  for (int z = 0; z < ZONE_COUNT; z++) {
    char off[12];
    zoneOffset(z, off, sizeof off);
    n += snprintf(zoneOptions + n, sizeof zoneOptions - n, "%s%s %s", z ? "|" : "", off, ZONES[z].places);
  }
  settings.group("Guest Wi-Fi");
  settings.text("gssid", "Guest network name", "", "GUEST QR shows a code that joins this network.");
  settings.secret("gpass", "Guest password", "Kept only on this JogDeck, inside the QR code.");
  settings.choice("gsec", "Guest security", "WPA2 / WPA3|Open (no password)", 0);
  settings.group("Your devices");
  settings.list("names", "Names for your devices", "",
                "One a line: the MAC address, a bar, a name. Example: 3C:9A:17:42:B8:05 | Living Room TV. "
                "WHO'S ON shows each device's MAC.");
  settings.toggle("watch", "Watch for new devices", true, "An alert with light and sound when an unknown device joins.");
  settings.number("every", "Look for new devices every (minutes)", 5, 1, 60);
  settings.group("Checks");
  settings.text("target", "Internet ping target", "1.1.1.1", "HEALTH and OUTAGE LOG ping this address (or name).");
  settings.choice("tmin", "TRACKER CHECK length", "10 minutes|20 minutes|30 minutes", 1,
                  "Trackers that stay with you over this time are shown. Walk or ride as usual meanwhile.");
  settings.choice("tz", "Time zone", zoneOptions, 0, "For the outage log: a new day starts at midnight here.");
  settings.group("Sound, light, screen");
  settings.toggle("sound", "Sound", true, "Beeps, and the alert tone.");
  settings.toggle("light", "Light on the back at alerts", true);
  settings.number("bright", "Brightness (%)", 80, 5, 100);
  settings.number("dim", "Screen off after (minutes untouched, 0 = never)", 0, 0, 240,
                  "Alerts and the wheel switch it on again.");
  settings.load();

  prefs.begin("netscope", false);
  knownN = prefs.getBytesLength("known") / sizeof(Known);
  if (knownN > KNOWN_MAX) knownN = 0;
  if (knownN) prefs.getBytes("known", known, knownN * sizeof(Known));
  learned = prefs.getBool("learned", false);
  learnLooks = prefs.getUChar("looks", learned ? 3 : 0);
  outN = prefs.getBytesLength("outs") / sizeof(Out);
  if (outN > OUT_MAX) outN = 0;
  if (outN) prefs.getBytes("outs", outs, outN * sizeof(Out));
  hosts = (LanHost *)ps_calloc(LAN_MAX, sizeof(LanHost));

  lanBegin();
  applySettings();

  buildView(millis());
  uiDraw(JogDeck.display.framebuffer(), v, millis());
  JogDeck.display.flush();

  settings.begin();
  lastInput = millis();
}

static void watchLink() {
  static bool wasUp = true;
  LanLink l;
  lanLink(l);
  if (!l.known) return;
  if (!monitorFrom && clockSet()) monitorFrom = unixNow();
  uint32_t ago = (millis() - l.since) / 1000;
  if (wasUp && !l.up) {
    downAt = clockSet() ? unixNow() - ago : 0;
    Serial.println("outage: started");
  } else if (!wasUp && l.up) {
    if (downAt) outAdd(downAt, unixNow() - ago);
    Serial.printf("outage: ended, %lus\n", downAt ? (unsigned long)(unixNow() - ago - downAt) : 0UL);
    downAt = 0;
  }
  wasUp = l.up;
}

static void lights(uint32_t ms) {
  static uint8_t last = 0;
  uint8_t want = 0;
  if (scr == S_ALERT && lightOn) want = ((ms - alertAt) % 600) < 300 ? 1 : 2;
  if (want == last) return;
  last = want;
  if (want == 1) JogDeck.rgb(40, 24, 0);
  else JogDeck.rgb(0, 0, 0);
}

void loop() {
  uint32_t ms = millis();
  settings.loop();
  wifiLoop();

  static bool wasOnline = false;
  bool online = settings.online();
  if (online != wasOnline) {
    wasOnline = online;
    if (online) {
      WiFi.setSleep(false);       // no power saving: pings and signal readings stay true
      int z = constrain((int)settings.getInt("tz"), 0, ZONE_COUNT - 1);
      configTzTime(ZONES[z].tz, "pool.ntp.org", "time.google.com");
    }
  }
  if (settings.changed()) applySettings();
  if (wifiBackAt && (int32_t)(ms - wifiBackAt) >= 0) {     // the serial "x" test is over
    wifiBackAt = 0;
    WiFi.setAutoReconnect(true);
    WiFi.reconnect();
    Serial.println("wifi back on");
  }

  // Looking for new devices: in the background every few minutes, more often in WHO'S ON
  if (online && !lanSweeping()) {
    uint32_t gap = scr == S_WHOS ? 60000UL : (uint32_t)everyMin * 60000UL;
    if ((watchOn || scr == S_WHOS) && (!lastSweepAt || ms - lastSweepAt > gap) && ms > 15000) {
      lanSweep();
      lastSweepAt = ms;
    }
  }
  if (lanSweeps() != sweepsSeen && !lanSweeping()) {
    sweepsSeen = lanSweeps();
    afterSweep();
  }
  if (scr == S_WHOS || scr == S_DEV || scr == S_PORTPICK || scr == S_ALERT) readHosts();
  // WIFI SCAN keeps looking every 20 s; the list updates when the new one is in
  if ((scr == S_WIFI || scr == S_CHAN || scr == S_HUNTPICK) && !wifiScanning() && ms - wifiScanBegan() > 20000) wifiScanStart();
  if (wifiScans() != netsFrom && !wifiScanning()) {
    uint8_t keep[6];
    bool have = scr == S_WIFI && listSel > 0 && listSel <= netN;
    if (have) memcpy(keep, nets[listSel - 1].bssid, 6);
    readNets();
    if (have)
      for (int i = 0; i < netN; i++)
        if (!memcmp(nets[i].bssid, keep, 6)) listSel = i + 1;
  }
  watchLink();
  if (scr == S_TRACK || (scr == S_ALERT && alertBack == S_TRACK)) trackTick(ms);   // keeps counting under an alert

  JogEvent e = JogDeck.jog();
  if (e == JOG_NONE) e = fromSerial();
  if (e != JOG_NONE) onWheel(e);

  if (dimAfter && !screenOff && scr != S_ALERT && (int32_t)(ms - lastInput) > dimAfter * 60000L) {
    screenOff = true;
    JogDeck.brightness(0);
  }
  lights(ms);

  // draw about 30 times a second; send it only when the picture changed
  static uint32_t lastFrame = 0, lastHash = 0;
  if (ms - lastFrame >= 33 && !screenOff) {
    lastFrame = ms;
    uint16_t *fb = JogDeck.display.framebuffer();
    buildView(ms);
    uiDraw(fb, v, ms);
    if (scr == S_PHONE) settings.drawQr(208, 0, 76, LB_RGB(0x0D, 0x08, 0x03), LB_RGB(0xFF, 0xF1, 0xD6));
    uint32_t h = 2166136261u;
    const uint32_t *p = (const uint32_t *)fb;
    for (int i = 0; i < UI_W * UI_H / 2; i++) h = (h ^ p[i]) * 16777619u;
    if (h != lastHash || flushNext) { lastHash = h; flushNext = false; JogDeck.display.flush(); }
  }
  delay(1);
}
