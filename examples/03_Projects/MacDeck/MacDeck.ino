// MacDeck - your Mac's CPU, memory, disk, network and battery at a glance, and a few Mac controls on the wheel
/*
  MacDeck - a live status panel and a control lever for your Mac

  JogDeck sits next to the Mac and shows, every second: CPU (all cores),
  memory pressure (green / yellow / red, as in Activity Monitor), disk space
  and speed, network up and down, and the battery. The CONTROLS page runs
  a few Mac actions from the wheel: keep awake, mute the microphone, Focus,
  lock the screen, display off, screenshot, dark mode, eject drives and
  empty the Trash (asked twice). It warns when the disk is nearly full,
  memory pressure turns red, the battery is low, one program hogs the CPU
  for 5 minutes, or Time Machine has not backed up for a week.

  The Mac side is a small menu-bar app, JogDeck Helper (signed and
  notarised): the latest GitHub Release of this repository. The two find each other on the
  Wi-Fi (Bonjour, _macdeck._tcp), pair once with a 4-digit code shown on
  both, and sign every message after that. JogDeck only asks for actions;
  the Helper runs only the fixed ones you allow in its menu. PROTOCOL.md
  has the details.

  Controls:
    UP / DOWN   the pages: OVERVIEW, CPU, MEMORY, DISK, NETWORK, BATTERY, CONTROLS
                (on CONTROLS: the actions)
    press       CPU / MEMORY: the top 3 programs; CONTROLS: run the action;
                an alert: dismiss it; pairing: the code is the same
    hold        menu: BRIGHTNESS, SOUND, ALERTS, PAIRING, PHONE SETTINGS, APPS

  Libraries: Lonely Binary JogDeck, Lonely Binary Display, Lonely Binary GFX,
  ArduinoJson 7. Board: ESP32S3 Dev Module, 16MB flash, OPI PSRAM,
  partitions 16M Flash (3MB APP/9.9MB FATFS), USB CDC On Boot Disabled.
*/
#define APP_VERSION "1.0.1"   // what changed: CHANGELOG.md
#include <LonelyBinaryJogDeck.h>
#include <JogDeckApps.h>
#include <JogDeckSettings.h>
#include <ArduinoJson.h>
#include <WiFi.h>
#include <time.h>

#include "Link.h"
#include "Sounds.h"
#include "Ui.h"

JogDeckSettings settings("MacDeck", APP_VERSION);
static uint16_t *fb;
static UiView v;

// ── settings ─────────────────────────────────────────────────────────────────
struct Config {
  bool sound = true, alerts = true;
  int volume = 30, bright = 70;
  char name[33] = "JogDeck";
} cfg;
static const int BRIGHT_STEPS[4] = {30, 50, 70, 100};

static void declareSettings() {
  settings.group("This JogDeck");
  settings.text("name", "Name", "JogDeck", "The name JogDeck Helper shows on the Mac, e.g. Desk JogDeck.");
  settings.group("Sound and screen");
  settings.toggle("sound", "Sound", true, "Soft chimes for alerts and actions.");
  settings.number("volume", "Volume", 30, 5, 80, "30 is plenty on a small speaker.");
  settings.toggle("alerts", "Alerts", true, "Disk nearly full, memory pressure red, battery low, a program at 100 % CPU, no backup.");
  settings.number("bright", "Screen brightness (%)", 70, 5, 100);
}

static void readSettings() {
  cfg.sound = settings.getBool("sound");
  cfg.alerts = settings.getBool("alerts");
  cfg.volume = constrain((int)settings.getInt("volume"), 5, 80);
  cfg.bright = constrain((int)settings.getInt("bright"), 5, 100);
  String n = settings.get("name");
  n.trim();
  if (!n.length()) n = "JogDeck";
  strlcpy(cfg.name, n.c_str(), sizeof cfg.name);
  JogDeck.brightness(cfg.bright);
  JogDeck.speaker.volume(cfg.volume);
  linkSetName(cfg.name);
}

// ── sounds ───────────────────────────────────────────────────────────────────
static uint8_t *wavs[SND_COUNT];
static void makeSounds() {
  for (int i = 0; i < SND_COUNT; i++) {
    wavs[i] = (uint8_t *)ps_malloc(soundBytes(i));
    if (wavs[i]) makeSound(i, wavs[i]);
  }
}
static void play(int id) {
  if (!cfg.sound || !wavs[id]) return;
  JogDeck.speaker.stop();
  JogDeck.speaker.playWav(wavs[id], soundBytes(id));
}

// ── what the Mac tells ───────────────────────────────────────────────────────
struct Mac {
  bool have = false;
  char name[24] = "";
  uint32_t at = 0;                    // millis() of the last stats
  time_t now = 0; long tz = 0;        // its clock then
  int cpu = 0, p[16], e[8], np = 0, ne = 0;
  int mp = 0, mpct = 0, mpp = 0; float mu = 0, sw = 0; int mt = 0;
  float df = 0, dt = 0, dr = 0, dw = 0; char dn[24] = "MACINTOSH HD";
  struct { char n[24]; float f, t; } x[2]; int nx = 0;
  float nd = 0, nu = 0, nb = 0; int rssi = 0;
  bool bat = false; int bp = 0, bm = -1, bh = 0, bcy = 0, btc = -99; bool bc = false, bac = false;
  UiRow tc[3], tm[3]; int ntc = 0, ntm = 0;
  int bk = -1;
  int aw = 0, mic = 0, foc = 0, dark = 0;
  float tr = -1; int drives = 0, allow = 0;
} mac;

static uint8_t hCpu[UI_HIST], hMem[UI_HIST], hDisk[UI_HIST], hBat[UI_HIST];
static float hDown[UI_HIST], hUp[UI_HIST];
static int histLen = 0;

static void pushHistory() {
  if (histLen == UI_HIST) {
    memmove(hCpu, hCpu + 1, UI_HIST - 1); memmove(hMem, hMem + 1, UI_HIST - 1);
    memmove(hDisk, hDisk + 1, UI_HIST - 1); memmove(hBat, hBat + 1, UI_HIST - 1);
    memmove(hDown, hDown + 1, (UI_HIST - 1) * sizeof(float)); memmove(hUp, hUp + 1, (UI_HIST - 1) * sizeof(float));
    histLen--;
  }
  hCpu[histLen] = constrain(mac.cpu, 0, 100);
  hMem[histLen] = constrain(mac.mpct, 0, 100);
  hDisk[histLen] = mac.dt > 0 ? constrain((int)(100 * (1 - mac.df / mac.dt)), 0, 100) : 0;
  hBat[histLen] = constrain(mac.bp, 0, 100);
  hDown[histLen] = mac.nd; hUp[histLen] = mac.nu;
  histLen++;
}

// ── alerts ───────────────────────────────────────────────────────────────────
struct Alert { int kind; char big[24], sub[40]; };
static Alert alerts[4];
static int alertCount = 0;
static int kindOf(const char *k) {
  if (!strcmp(k, "mem")) return AL_MEM;
  if (!strcmp(k, "bat")) return AL_BAT;
  if (!strcmp(k, "cpu")) return AL_CPU;
  if (!strcmp(k, "bk")) return AL_BACKUP;
  return AL_DISK;
}

// ── actions ──────────────────────────────────────────────────────────────────
static const char *const ACT_KEY[A_COUNT] = {"awake", "mic", "focus", "lock", "screen", "snap", "theme", "eject", "trash"};
static int pendingAction = -1;        // waiting for its "done"
static uint32_t pendingAt = 0;
static uint32_t doneAt = 0;           // the done animation's start
static char note[20] = "";
static uint32_t noteAt = 0;
static bool optimistic[A_COUNT];      // switch states shown before the Mac confirms
static uint32_t optimisticAt = 0;

static void onMessage(JsonDocument &d) {
  const char *t = d["t"] | "";
  if (!strcmp(t, "stats")) {
    bool first = !mac.have;
    mac.have = true;
    mac.at = millis();
    strlcpy(mac.name, d["name"] | "MAC", sizeof mac.name);
    mac.now = d["now"] | 0; mac.tz = d["tz"] | 0;
    mac.cpu = d["cpu"] | 0;
    JsonArray p = d["p"], e = d["e"];
    mac.np = 0; for (int x : p) if (mac.np < 16) mac.p[mac.np++] = x;
    mac.ne = 0; for (int x : e) if (mac.ne < 8) mac.e[mac.ne++] = x;
    mac.mp = d["mp"] | 0; mac.mpct = d["mpct"] | 0; mac.mpp = d["mpp"] | -1;
    mac.mu = d["mu"] | 0.0f; mac.mt = d["mt"] | 0; mac.sw = d["sw"] | 0.0f;
    mac.df = d["df"] | 0.0f; mac.dt = d["dt"] | 0.0f; strlcpy(mac.dn, d["dn"] | "DISK", sizeof mac.dn);
    mac.dr = d["dr"] | 0.0f; mac.dw = d["dw"] | 0.0f;
    mac.nx = 0;
    for (JsonArray v2 : d["x"].as<JsonArray>()) {
      if (mac.nx >= 2) break;
      strlcpy(mac.x[mac.nx].n, v2[0] | "DRIVE", sizeof mac.x[0].n);
      mac.x[mac.nx].f = v2[1] | 0.0f; mac.x[mac.nx].t = v2[2] | 0.0f;
      mac.nx++;
    }
    mac.nd = d["nd"] | 0.0f; mac.nu = d["nu"] | 0.0f; mac.nb = d["nb"] | 0.0f; mac.rssi = d["rssi"] | 0;
    JsonObject b = d["b"];
    mac.bat = !b.isNull();
    if (mac.bat) {
      mac.bp = b["p"] | 0; mac.bc = (b["c"] | 0) != 0; mac.bac = (b["ac"] | 0) != 0; mac.bm = b["m"] | -1;
      mac.bh = b["h"] | 0; mac.bcy = b["cy"] | 0; mac.btc = b["tc"] | -99;
    }
    mac.ntc = mac.ntm = 0;
    for (int which = 0; which < 2; which++) {
      JsonArray list = d[which ? "tm" : "tc"];
      UiRow *rows = which ? mac.tm : mac.tc;
      int &n = which ? mac.ntm : mac.ntc;
      float first2 = 0;
      for (JsonArray r : list) {
        if (n >= 3) break;
        strlcpy(rows[n].name, r[0] | "?", sizeof rows[n].name);
        float val = r[1] | 0.0f;
        if (!n) first2 = val > 0 ? val : 1;
        if (which) snprintf(rows[n].value, sizeof rows[n].value, "%.1fG", val);
        else snprintf(rows[n].value, sizeof rows[n].value, "%d%%", (int)lroundf(val));
        rows[n].bar = (int)(val * 100 / first2);
        n++;
      }
    }
    mac.bk = d["bk"] | -1;
    mac.aw = d["aw"] | 0; mac.mic = d["mic"] | 0; mac.foc = d["foc"] | -1; mac.dark = d["dark"] | 0;
    mac.tr = d["tr"] | -1.0f; mac.drives = d["nx"] | 0; mac.allow = d["al"] | 0;
    pushHistory();
    if (first) Serial.printf("MacDeck: first stats from %s\n", mac.name);
  } else if (!strcmp(t, "alert")) {
    if (!cfg.alerts) return;
    Alert a;
    a.kind = kindOf(d["k"] | "disk");
    strlcpy(a.big, d["big"] | "ALERT", sizeof a.big);
    strlcpy(a.sub, d["sub"] | "", sizeof a.sub);
    for (int i = 0; i < alertCount; i++) if (alerts[i].kind == a.kind) { alerts[i] = a; return; }
    if (alertCount < 4) alerts[alertCount++] = a;
    play(a.kind == AL_MEM ? SND_ALERT_RED : SND_ALERT);
    JogDeck.stayAwake();
  } else if (!strcmp(t, "done")) {
    bool ok = (d["ok"] | 0) != 0;
    pendingAction = -1;
    if (ok) { doneAt = millis(); play(SND_DONE); }
    else {
      strlcpy(note, d["msg"] | "FAILED", sizeof note);
      noteAt = millis();
      optimisticAt = 0;
      play(SND_FAIL);
    }
  }
}

// ── pages and the wheel ──────────────────────────────────────────────────────
enum Mode { M_PAGES, M_DETAIL, M_CONFIRM, M_MENU };
static Mode mode = M_PAGES;
static int page = UI_OVERVIEW;
static int action = 0;
static int menuSel = 0;
static uint32_t lastInput = 0;
static bool repairing = false;        // PAIRING chosen in the menu
static bool phoneOpen = false;

static bool hasBattery() { return mac.bat; }
static int nextPage(int p, int dir) {
  do { p = (p + dir + 7) % 7; } while (p == UI_BATTERY && !hasBattery());
  return p;
}

static bool actOn(int a) {
  if (optimisticAt && millis() - optimisticAt < 4000) return optimistic[a];
  switch (a) {
    case A_AWAKE: return mac.aw;
    case A_MIC: return mac.mic;
    case A_FOCUS: return mac.foc == 1;
    case A_THEME: return mac.dark;
  }
  return false;
}

static void runAction(int a) {
  bool on = actOn(a);
  int arg = -1;
  if (a == A_AWAKE || a == A_MIC || a == A_FOCUS || a == A_THEME) arg = on ? 0 : 1;
  if (!(mac.allow & (1 << a))) { strlcpy(note, "OFF IN HELPER", sizeof note); noteAt = millis(); play(SND_FAIL); return; }
  if (!linkSend(ACT_KEY[a], arg)) { strlcpy(note, "MAC NOT HERE", sizeof note); noteAt = millis(); play(SND_FAIL); return; }
  pendingAction = a;
  pendingAt = millis();
  if (arg >= 0) {
    for (int i = 0; i < A_COUNT; i++) optimistic[i] = actOn(i);
    optimistic[a] = arg;
    optimisticAt = millis();
  }
}

enum { I_BRIGHT, I_SOUND, I_ALERTS, I_PAIR, I_PHONE, I_APPS, I_COUNT };
static const char *ITEMS[I_COUNT] = {"BRIGHTNESS", "SOUND", "ALERTS", "PAIRING", "PHONE SETTINGS", "APPS"};
static char valueText[I_COUNT][16];

static void redrawAll() { mode = M_PAGES; lastInput = millis(); JogDeck.brightness(cfg.bright); }

static void menuPress() {
  switch (menuSel) {
    case I_BRIGHT: {
      int k = 0;
      while (k < 4 && BRIGHT_STEPS[k] <= cfg.bright) k++;
      cfg.bright = BRIGHT_STEPS[k % 4];
      settings.set("bright", (long)cfg.bright);
      JogDeck.brightness(cfg.bright);
      break;
    }
    case I_SOUND:
      cfg.sound = !cfg.sound;
      settings.set("sound", cfg.sound ? 1L : 0L);
      if (cfg.sound) play(SND_DONE);
      break;
    case I_ALERTS: cfg.alerts = !cfg.alerts; settings.set("alerts", cfg.alerts ? 1L : 0L); break;
    case I_PAIR: repairing = true; linkAccept(true); mode = M_PAGES; break;
    case I_PHONE: mode = M_PAGES; phoneOpen = true; break;
    case I_APPS:
      JogDeckApps.open();               // its own screen; comes back when left
      redrawAll();
      break;
  }
}

static void wheel(JogEvent e) {
  if (e == JOG_NONE) return;
  uint32_t now = millis();
  lastInput = now;
  JogDeck.stayAwake();
  if (phoneOpen) { phoneOpen = false; return; }
  if (mode == M_MENU) {
    if (e == JOG_UP) menuSel = (menuSel + I_COUNT - 1) % I_COUNT;
    else if (e == JOG_DOWN) menuSel = (menuSel + 1) % I_COUNT;
    else if (e == JOG_CENTER) menuPress();
    else if (e == JOG_HOLD) mode = M_PAGES;
    return;
  }
  if (e == JOG_HOLD) {
    if (linkPairState() == PAIR_CODE) { linkPairCancel(); return; }
    if (repairing) { repairing = false; linkAccept(false); return; }
    mode = M_MENU; menuSel = 0;
    return;
  }
  // pairing: press = the code is the same
  if (linkPairState() == PAIR_CODE) { if (e == JOG_CENTER) linkPairConfirm(); return; }
  if (alertCount) {                    // an alert: press (or any move) dismisses it
    memmove(alerts, alerts + 1, sizeof(Alert) * (alertCount - 1));
    alertCount--;
    return;
  }
  if (mode == M_CONFIRM) {
    if (e == JOG_CENTER) { runAction(A_TRASH); }
    mode = M_PAGES;
    return;
  }
  if (mode == M_DETAIL) { mode = M_PAGES; return; }
  if (page == UI_CONTROLS) {
    if (e == JOG_UP) { if (action > 0) action--; else page = nextPage(page, -1); note[0] = 0; }
    else if (e == JOG_DOWN) { if (action < A_COUNT - 1) action++; else { page = UI_OVERVIEW; } note[0] = 0; }
    else if (e == JOG_CENTER) {
      if (action == A_TRASH && (mac.allow & (1 << A_TRASH))) {
        if (mac.tr == 0) { strlcpy(note, "TRASH EMPTY", sizeof note); noteAt = now; play(SND_FAIL); }
        else { mode = M_CONFIRM; play(SND_TICK); }
      } else runAction(action);
    }
    return;
  }
  if (e == JOG_UP) { page = nextPage(page, -1); if (page == UI_CONTROLS) action = A_COUNT - 1; }
  else if (e == JOG_DOWN) { page = nextPage(page, 1); if (page == UI_CONTROLS) action = 0; }
  else if (e == JOG_CENTER && (page == UI_CPU || page == UI_MEMORY)) mode = M_DETAIL;
}

// ── formatting ───────────────────────────────────────────────────────────────
static void speed(char *out, size_t n, float mbs) {   // "420MB/s", "8.6MB/s", "640KB/s"
  if (mbs >= 10) snprintf(out, n, "%dMB/s", (int)lroundf(mbs));
  else if (mbs >= 1) snprintf(out, n, "%.1fMB/s", mbs);
  else snprintf(out, n, "%dKB/s", (int)lroundf(mbs * 1000));
}
static void gb(char *out, size_t n, float g) {
  if (g >= 1000) snprintf(out, n, "%.1fT", g / 1000); else snprintf(out, n, "%dG", (int)lroundf(g));
}

static void fillPages(uint32_t now) {
  strlcpy(v.mac, mac.name, sizeof v.mac);
  v.awake = actOn(A_AWAKE);
  v.muted = actOn(A_MIC);
  v.pageCount = hasBattery() ? 7 : 6;
  v.page = page;
  if (!hasBattery() && page > UI_BATTERY) v.page = page - 1;
  v.cpu = mac.cpu; v.memPct = mac.mpct; v.memLevel = constrain(mac.mp, 0, 2);
  v.diskFree = (int)lroundf(mac.df);
  v.battery = hasBattery() ? mac.bp : -1;
  // the overview's network number: short, with a one-letter unit
  if (mac.nd >= 100) { snprintf(v.netValue, sizeof v.netValue, "%d", (int)lroundf(mac.nd)); v.netUnit[0] = 0; }
  else if (mac.nd >= 1) { snprintf(v.netValue, sizeof v.netValue, "%d", (int)lroundf(mac.nd)); strcpy(v.netUnit, "M"); }
  else if (mac.nd >= 0.1f) { snprintf(v.netValue, sizeof v.netValue, ".%d", (int)(mac.nd * 10)); strcpy(v.netUnit, "M"); }
  else { snprintf(v.netValue, sizeof v.netValue, "%d", (int)lroundf(mac.nd * 1000)); strcpy(v.netUnit, "K"); }
  // the 16 bars: the last 60 s in 16 slices
  float netTop = 0.01f;
  for (int i = 0; i < histLen; i++) if (hDown[i] > netTop) netTop = hDown[i];
  for (int i = 0; i < 16; i++) {
    int a = i * UI_HIST / 16, b = (i + 1) * UI_HIST / 16, off = UI_HIST - histLen;
    int sc = 0, sm = 0, sd = 0, sb = 0, cnt = 0; float sn = 0;
    for (int k = a; k < b; k++) {
      int j = k - off;
      if (j < 0) continue;
      sc += hCpu[j]; sm += hMem[j]; sd += hDisk[j]; sb += hBat[j]; sn += hDown[j]; cnt++;
    }
    v.hCpu[i] = cnt ? sc / cnt : 0; v.hMem[i] = cnt ? sm / cnt : 0; v.hDisk[i] = cnt ? sd / cnt : 0;
    v.hBat[i] = cnt ? sb / cnt : 0; v.hNet[i] = cnt ? (int)(sn / cnt / netTop * 100) : 0;
  }
  // CPU
  v.cores = mac.np + mac.ne; v.pCount = mac.np; v.eCount = mac.ne;
  for (int i = 0; i < mac.np; i++) v.pLoad[i] = mac.p[i];
  for (int i = 0; i < mac.ne; i++) v.eLoad[i] = mac.e[i];
  memcpy(v.curve, hCpu, histLen); v.curveLen = histLen;
  // the big number rolls when it changes
  static int shownBig = -1, rollFrom = -1; static uint32_t rollAt = 0;
  int big = page == UI_BATTERY ? mac.bp : mac.cpu;
  if (big != shownBig) { rollFrom = shownBig; shownBig = big; rollAt = now; }
  v.rollFrom = rollFrom; v.roll = min(1.0f, (now - rollAt) / 200.0f);
  // memory
  v.memPressure = mac.mpp >= 0 ? mac.mpp : mac.mpct;
  snprintf(v.memUsed, sizeof v.memUsed, "%.1f", mac.mu);
  snprintf(v.memTotal, sizeof v.memTotal, "/%dG", mac.mt);
  snprintf(v.swap, sizeof v.swap, "SWAP %.1fG", mac.sw);
  // disk
  strlcpy(v.diskName, mac.dn, sizeof v.diskName);
  v.diskUsedPct = mac.dt > 0 ? constrain((int)(100 * (1 - mac.df / mac.dt)), 0, 100) : 0;
  speed(v.readSpeed, sizeof v.readSpeed, mac.dr);
  speed(v.writeSpeed, sizeof v.writeSpeed, mac.dw);
  v.hasExt = mac.nx > 0;
  if (v.hasExt) {
    snprintf(v.extName, sizeof v.extName, "EXT %.13s", mac.x[0].n);
    gb(v.extFree, sizeof v.extFree, mac.x[0].f);
    v.extUsedPct = mac.x[0].t > 0 ? constrain((int)(100 * (1 - mac.x[0].f / mac.x[0].t)), 0, 100) : 0;
  }
  // network
  if (mac.nd >= 1) { snprintf(v.down, sizeof v.down, mac.nd >= 100 ? "%.0f" : "%.1f", mac.nd); strcpy(v.downUnit, "MB/s"); }
  else { snprintf(v.down, sizeof v.down, "%d", (int)lroundf(mac.nd * 1000)); strcpy(v.downUnit, "KB/s"); }
  char up[12];
  speed(up, sizeof up, mac.nu);
  strlcpy(v.up, up, sizeof v.up);
  for (int i = 0; i < histLen; i++) { v.downCurve[i] = hDown[i]; v.upCurve[i] = hUp[i]; }
  v.netLen = histLen;
  v.rssi = mac.rssi;
  if (mac.nb >= 1000) snprintf(v.total, sizeof v.total, "%.2fTB", mac.nb / 1000); else snprintf(v.total, sizeof v.total, "%.1fGB", mac.nb);
  // battery
  v.charging = mac.bc; v.onPower = mac.bac;
  if (mac.bm < 0) strcpy(v.batTime, mac.bac && !mac.bc ? "FULL" : "");
  else snprintf(v.batTime, sizeof v.batTime, mac.bc ? "%d:%02d TO FULL" : "%d:%02d LEFT", mac.bm / 60, mac.bm % 60);
  snprintf(v.health, sizeof v.health, "%d%%", mac.bh);
  snprintf(v.cycles, sizeof v.cycles, "%d", mac.bcy);
  if (mac.btc > -99) snprintf(v.temp, sizeof v.temp, "%d\xC2\xB0" "C", mac.btc); else v.temp[0] = 0;
  // controls
  v.action = action;
  for (int i = 0; i < A_COUNT; i++) { v.actOn[i] = actOn(i); v.allowed[i] = mac.allow & (1 << i); }
  v.focusReady = mac.foc >= 0;
  if (mac.tr < 0) strcpy(v.trashSize, "SIZE ?");
  else if (mac.tr < 0.1f) snprintf(v.trashSize, sizeof v.trashSize, "%dMB", (int)lroundf(mac.tr * 1000));
  else snprintf(v.trashSize, sizeof v.trashSize, "%.1fGB", mac.tr);
  if (mac.drives == 0) strcpy(v.drives, "NO DRIVES");
  else snprintf(v.drives, sizeof v.drives, mac.drives == 1 ? "1 DRIVE" : "%d DRIVES", mac.drives);
  if (note[0] && now - noteAt > 3000) note[0] = 0;
  strlcpy(v.note, note, sizeof v.note);
  v.done = doneAt && now - doneAt < 400 ? (int)((now - doneAt) / 40) : -1;
  if (pendingAction >= 0 && now - pendingAt > 6000) {      // the Mac did not answer
    pendingAction = -1; optimisticAt = 0;
    strlcpy(note, "NO ANSWER", sizeof note); noteAt = now;
  }
}

// ── the light on the back ────────────────────────────────────────────────────
static void backLight(uint32_t now) {
  static uint32_t last = 0xFFFFFFFF;
  uint8_t r = 0, g = 0, b = 0;
  if (alertCount && cfg.alerts) {
    float s = 0.2f + 0.8f * (sinf((now % 2400) / 2400.0f * 6.2831853f) * 0.5f + 0.5f);
    if (alerts[0].kind == AL_MEM) { r = 50 * s; g = 6 * s; b = 8 * s; } else { r = 50 * s; g = 28 * s; b = 4 * s; }
  } else if (mac.have && actOn(A_MIC) && linkConnected()) {
    r = 40;                             // microphone muted: steady red
  }
  uint32_t packed = (uint32_t)r << 16 | g << 8 | b;
  if (packed != last) { JogDeck.rgb(r, g, b); last = packed; }
}

// ── serial, for testing: s (status), forget, a (a fake alert), u d c h ───────
static bool forceDraw = false;
static uint32_t drawUs = 0, flushUs = 0;     // the last frame: drawing and sending it to the screen

static void serialCommands() {
  static char line[64];
  static size_t len = 0;
  while (Serial.available()) {
    char c = (char)Serial.read();
    if (c == '\r') continue;
    if (c != '\n') { if (len + 1 < sizeof line) line[len++] = c; continue; }
    line[len] = 0;
    len = 0;
    if (!strcmp(line, "s")) {
      Serial.printf("frame: draw %lu us (clear %lu, glow %lu, base %lu, blur %lu, top %lu), flush %lu us\n", (unsigned long)drawUs,
                    (unsigned long)uiTimes[0], (unsigned long)uiTimes[1], (unsigned long)uiTimes[2], (unsigned long)uiTimes[3],
                    (unsigned long)uiTimes[4], (unsigned long)flushUs);
      Serial.printf("MacDeck %s  wifi %s %s  paired %d (%s)  connected %d  heap %u  psram %u\n", APP_VERSION,
                    settings.online() ? "on" : "off", WiFi.localIP().toString().c_str(), linkPaired(), linkMacName(),
                    linkConnected(), (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getFreePsram());
    } else if (!strcmp(line, "forget")) {
      linkForget();
      Serial.println("forgot the Mac");
    } else if (!strcmp(line, "a")) {
      JsonDocument d;
      d["t"] = "alert"; d["k"] = "disk"; d["big"] = "DISK NEARLY FULL"; d["sub"] = "TEST \xC2\xB7 23 GB LEFT (7%)";
      onMessage(d);
    } else if (!strcmp(line, "u") || !strcmp(line, "d") || !strcmp(line, "c") || !strcmp(line, "h")) {
      wheel(line[0] == 'u' ? JOG_UP : line[0] == 'd' ? JOG_DOWN : line[0] == 'c' ? JOG_CENTER : JOG_HOLD);
      forceDraw = true;
      Serial.println("ok");
    } else if (!strcmp(line, "shot")) {           // the screen as raw RGB565, little-endian
      Serial.printf("SHOT %d %d\n", UI_W, UI_H);
      Serial.write((const uint8_t *)fb, UI_W * UI_H * 2);
      Serial.println();
    } else if (line[0]) {
      Serial.println("Commands: s, forget, a (test alert), shot, u d c h (the wheel)");
    }
  }
}

// ── setup and loop ───────────────────────────────────────────────────────────
void setup() {
  Serial.begin(115200);
  JogDeck.display.setSpiHz(40000000);
  JogDeck.begin();
  JogDeckApps.begin(settings);   // hold the wheel UP at power-on: update, or install another project
  fb = JogDeck.display.framebuffer();
  if (!fb || !uiBegin()) {
    Serial.println("MacDeck needs the screen buffer (PSRAM: OPI PSRAM).");
    while (true) delay(1000);
  }
  declareSettings();
  bool heldIn = JogDeck.held(JOG_CENTER);
  settings.begin(0);                   // join the saved Wi-Fi, don't wait (the screen says so)
  if (heldIn && !settings.setupOpen()) settings.openSetup();
  readSettings();
  makeSounds();
  linkBegin(cfg.name, APP_VERSION, onMessage);
  WiFi.setSleep(false);
  Serial.println("MacDeck ready. Commands: s, forget, a, shot");
}

void loop() {
  settings.loop();
  if (settings.changed()) readSettings();
  if (settings.online()) linkLoop();
  serialCommands();
  uint32_t now = millis();
  JogEvent e = JogDeck.jog();
  wheel(e);
  if (mode == M_MENU && now - lastInput > 20000) mode = M_PAGES;
  if (mode == M_DETAIL && now - lastInput > 30000) mode = M_PAGES;
  if (mode == M_CONFIRM && now - lastInput > 10000) mode = M_PAGES;
  if (phoneOpen && now - lastInput > 120000) phoneOpen = false;
  static uint32_t repairAt = 0;                 // PAIRING from the menu gives up after 2 minutes
  if (!repairing) repairAt = 0;
  else if (!repairAt) repairAt = now;
  else if (now - repairAt > 120000 && linkPairState() != PAIR_CODE) { repairing = false; linkAccept(false); }

  // the pairing result
  static LinkPair lastPair = PAIR_NONE;
  LinkPair ps = linkPairState();
  if (ps != lastPair) {
    if (ps == PAIR_DONE || (lastPair == PAIR_CODE && linkPaired() && !linkAccepting())) {
      play(SND_PAIRED); repairing = false; mac.have = false; histLen = 0;
    }
    if (ps == PAIR_CODE) { mode = M_PAGES; JogDeck.stayAwake(); }
    lastPair = ps;
  }

  bool online = settings.online();
  bool live = linkConnected() && mac.have && now - mac.at < 10000;
  if (live) JogDeck.stayAwake();

  // ── what to show ──
  bool setupScreen = false;
  if (phoneOpen || settings.setupOpen() || !online) {
    setupScreen = true;
  } else if (mode == M_MENU) {
    v.screen = UI_MENU;
    snprintf(valueText[I_BRIGHT], 16, "%d%%", cfg.bright);
    snprintf(valueText[I_SOUND], 16, cfg.sound ? "ON" : "OFF");
    snprintf(valueText[I_ALERTS], 16, cfg.alerts ? "ON" : "OFF");
    snprintf(valueText[I_PAIR], 16, linkPaired() ? "PAIRED" : "NONE");
    snprintf(valueText[I_PHONE], 16, ">");
    if (JogDeckApps.updateAvailable()) snprintf(valueText[I_APPS], 16, "NEW %s", JogDeckApps.latest());
    else snprintf(valueText[I_APPS], 16, ">");
    v.items = ITEMS; v.itemCount = I_COUNT; v.sel = menuSel; v.brightness = cfg.bright;
    for (int i = 0; i < I_COUNT; i++) v.values[i] = valueText[i];
  } else if (ps == PAIR_CODE || ps == PAIR_DONE || ps == PAIR_FAILED || repairing) {
    v.screen = UI_PAIR;
    v.repair = repairing;
    if (ps == PAIR_CODE) { strlcpy(v.code, linkCode(), sizeof v.code); v.pairPressed = linkPairPressed(); }
    else v.code[0] = 0, v.pairPressed = false;
    if (ps == PAIR_DONE) { v.screen = UI_MESSAGE; strcpy(v.msgTitle, "PAIRED"); snprintf(v.msgLine1, sizeof v.msgLine1, "WITH %.30s", linkMacName()); v.msgLine2[0] = 0; }
    if (ps == PAIR_FAILED) { v.screen = UI_MESSAGE; strcpy(v.msgTitle, "NOT PAIRED"); strcpy(v.msgLine1, "THE CODE WAS NOT CONFIRMED"); strcpy(v.msgLine2, "TRY AGAIN FROM THE HELPER"); }
  } else if (!linkPaired()) {
    v.screen = UI_FIRST;
  } else if (!live) {
    v.screen = UI_ASLEEP;
    strlcpy(v.mac, mac.name[0] ? mac.name : linkMacName(), sizeof v.mac);
    for (char *p = v.mac; *p; p++) *p = toupper(*p);
    v.haveTime = mac.now > 0;
    if (v.haveTime) {
      static const char *const WD[] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};
      static const char *const MO[] = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN", "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};
      time_t t = mac.now + mac.tz + (time_t)((now - mac.at) / 1000);
      struct tm tm;
      gmtime_r(&t, &tm);
      v.hh = tm.tm_hour; v.mm = tm.tm_min;
      strcpy(v.weekday, WD[tm.tm_wday % 7]);
      snprintf(v.date, sizeof v.date, "%d %s", tm.tm_mday, MO[tm.tm_mon % 12]);
    }
    if (mode == M_DETAIL || mode == M_CONFIRM) mode = M_PAGES;
  } else {
    fillPages(now);
    if (alertCount) {
      v.screen = UI_ALERT;
      v.alertKind = alerts[0].kind;
      strlcpy(v.alertBig, alerts[0].big, sizeof v.alertBig);
      strlcpy(v.alertSub, alerts[0].sub, sizeof v.alertSub);
    } else if (mode == M_CONFIRM) {
      v.screen = UI_CONFIRM;
      if (mac.tr < 0) strcpy(v.trashSize, "SIZE ?"); else snprintf(v.trashSize, sizeof v.trashSize, "%.1f GB", mac.tr);
    } else if (mode == M_DETAIL) {
      v.screen = page == UI_CPU ? UI_CPU_TOP : UI_MEM_TOP;
      const UiRow *rows = page == UI_CPU ? mac.tc : mac.tm;
      v.rowCount = page == UI_CPU ? mac.ntc : mac.ntm;
      for (int i = 0; i < v.rowCount; i++) v.rows[i] = rows[i];
    } else {
      if (page == UI_BATTERY && !hasBattery()) page = UI_OVERVIEW;
      v.screen = page;
    }
  }
  backLight(now);

  // ── draw: when something changed, or about 30 frames a second while moving ──
  static uint32_t lastFrame = 0, lastStats = 0;
  static int lastScreen = -1;
  static bool wasMoving = false;
  bool rolling = v.roll < 1 && (v.screen == UI_CPU || v.screen == UI_BATTERY);
  bool moving = v.done >= 0 || rolling;
  uint32_t gap = moving ? 33 : 1000;
  // the frame after an animation ends is drawn too, so it never stops half-way
  bool changed = e != JOG_NONE || v.screen != lastScreen || mac.at != lastStats || (wasMoving && !moving) || forceDraw;
  wasMoving = moving;
  forceDraw = false;
  if (!changed && now - lastFrame < gap) { delay(2); return; }
  lastFrame = now; lastScreen = v.screen; lastStats = mac.at;
  if (setupScreen) {
    if (phoneOpen) {
      settings.showAddress();           // until the wheel moves
      phoneOpen = false;
      lastScreen = -1;
      return;
    }
    if (settings.screenChanged() || changed) settings.drawScreen();
    return;
  }
  uint32_t t0 = micros();
  uiDraw(fb, v);
  uint32_t t1 = micros();
  JogDeck.display.flush();
  drawUs = t1 - t0; flushUs = micros() - t1;
}
