/*
  AgentLight - a status light for AI coding agents (Claude Code, Codex)

  A glance at the desk tells you what the agent on your computer is doing:
  THINKING, EDIT src/main.cpp, RUN npm test, DONE - and when it stops to ask
  for permission, NEEDS YOU: an orange lightbox, a two-note chime (again
  after a minute), and the light on the back breathing orange.

  The computer tells JogDeck through a small script hooked into the agent
  (tools/agentlight.py, see the README). JogDeck listens on the home Wi-Fi:

      POST http://<jogdeck>:8080/api/agent     one event, JSON (below)
      GET  http://<jogdeck>:8080/api/agent     what JogDeck shows now, JSON
      GET  http://<jogdeck>:8080/              the installer for the computer:
                                               curl <jogdeck>:8080 | sh
      GET  http://<jogdeck>:8080/agentlight.py the script itself

  An event (every field but "id" may be left out; unknown fields are ignored):
      {"id": "4f1c...",            the agent's session, any text up to 40 characters
       "agent": "claude",          "claude" or "codex"
       "project": "nebula-api",    the project folder's name
       "state": "working",         thinking | working | waiting | done | error | idle | end
       "verb": "EDIT",             working, waiting: EDIT RUN READ FIND WEB TASK ...
       "target": "src/main.cpp",   working, waiting: the file or the command
       "text": "Refactor ...",     thinking: the task; waiting: what it asks; error: why
       "paths": ["src/a.c"],       working EDIT: the files it changes (counted for DONE)
       "new": true,                a new prompt: the turn's clock starts again
       "ctx": 70,                  context used, percent (optional)
       "t": 1765843200123,         the computer's time in ms: older events are dropped
       "tz": 600}                  the computer's time zone, minutes east of UTC (for the clock)

  Controls:
    UP / DOWN   switch between sessions (in the list: move)
    press       quiet the alert (NEEDS YOU, ERROR); otherwise one session <-> the list
    hold        menu: PHONE SETTINGS, SOUNDS, QUIET HOURS, BRIGHTNESS, APPS

  Version 1 only shows: it cannot approve or deny from the wheel yet.

  Libraries: Lonely Binary JogDeck, Lonely Binary Display, Lonely Binary GFX,
  ArduinoJson 7. Board: ESP32S3 Dev Module, 16MB flash, OPI PSRAM,
  partitions 16M Flash (3MB APP/9.9MB FATFS), USB CDC On Boot Disabled.
*/
#define APP_VERSION "1.0.0"   // what changed: CHANGELOG.md
#include <LonelyBinaryJogDeck.h>
#include <JogDeckApps.h>
#include <JogDeckSettings.h>
#include <ArduinoJson.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>
#include <time.h>

#include "Companion.h"
#include "Ui.h"

JogDeckSettings settings("AgentLight", APP_VERSION);
static WebServer agentServer(8080);
static Preferences prefs;
static uint16_t *fb;

// ── Settings ─────────────────────────────────────────────────────────────────
struct Config {
  bool sound = true;
  int volume = 30;
  bool remind = true;            // NEEDS YOU chimes again after a minute
  bool quiet = false;            // quiet hours: light only, no sound
  int quietFrom = 22 * 60, quietTo = 8 * 60;   // minutes of the day
  int bright = 70;
  int glow = 2;                  // the light on the back: 0 off, 1 low, 2 high
  int forgetMin = 30;            // a session nobody hears from for this long goes
} cfg;

static const int BRIGHT_STEPS[4] = {30, 50, 70, 100};

static int minutesOf(const String &hhmm, int def) {
  int c = hhmm.indexOf(':');
  if (c < 1) return def;
  int h = hhmm.substring(0, c).toInt(), m = hhmm.substring(c + 1).toInt();
  if (h < 0 || h > 23 || m < 0 || m > 59) return def;
  return h * 60 + m;
}

static void declareSettings() {
  settings.group("Sound");
  settings.toggle("sound", "Sound", true, "The chime when an agent needs you, the ding when it is done.");
  settings.number("volume", "Volume", 30, 5, 80, "30 is plenty on a small speaker.");
  settings.toggle("remind", "Remind after a minute", true, "If nobody answers, NEEDS YOU chimes once more.");
  settings.group("Quiet hours");
  settings.toggle("quiet", "Quiet hours", false, "Between these times JogDeck only lights up, without sound.");
  settings.time("qfrom", "From", "22:00");
  settings.time("qto", "To", "08:00");
  settings.group("Screen and light");
  settings.number("bright", "Screen brightness (%)", 70, 5, 100);
  settings.choice("glow", "Light on the back", "Off|Low|High", 2, "Orange when an agent needs you, blue while it thinks.");
  settings.number("forget", "Forget a session after (minutes)", 30, 5, 240,
                  "A session the computer has not mentioned for this long leaves the screen.");
}

static void readSettings() {
  cfg.sound = settings.getBool("sound");
  cfg.volume = constrain((int)settings.getInt("volume"), 5, 80);
  cfg.remind = settings.getBool("remind");
  cfg.quiet = settings.getBool("quiet");
  cfg.quietFrom = minutesOf(settings.get("qfrom"), 22 * 60);
  cfg.quietTo = minutesOf(settings.get("qto"), 8 * 60);
  cfg.bright = constrain((int)settings.getInt("bright"), 5, 100);
  cfg.glow = constrain((int)settings.getInt("glow"), 0, 2);
  cfg.forgetMin = constrain((int)settings.getInt("forget"), 5, 240);
  JogDeck.brightness(cfg.bright);
  JogDeck.speaker.volume(cfg.volume);
}

// ── Time: NTP gives UTC, the computer tells its time zone ────────────────────
static int tzMin = 0;                 // minutes east of UTC, from the last event
static bool ntpStarted = false;

static bool localNow(struct tm &out) {
  time_t t = time(nullptr);
  if (t < 1700000000) return false;
  t += (time_t)tzMin * 60;
  gmtime_r(&t, &out);
  return true;
}
static bool quietNow() {
  if (!cfg.quiet) return false;
  struct tm tm;
  if (!localNow(tm)) return false;
  int m = tm.tm_hour * 60 + tm.tm_min;
  if (cfg.quietFrom == cfg.quietTo) return true;
  if (cfg.quietFrom < cfg.quietTo) return m >= cfg.quietFrom && m < cfg.quietTo;
  return m >= cfg.quietFrom || m < cfg.quietTo;
}

// ── Sessions ─────────────────────────────────────────────────────────────────
#define MAX_SESSIONS 4
#define MAX_FILES 48
struct Session {
  bool used = false;
  char id[41] = "";
  UiSession ui;
  uint32_t lastHeard = 0;         // millis() of the last event
  uint32_t turnStart = 0;         // millis() when this turn began
  bool turnRunning = false;
  uint64_t lastT = 0;             // the computer's time of the last event (ms)
  uint32_t files[MAX_FILES];      // hashes of the files edited this turn
  int fileCount = 0;
  uint32_t remindAt = 0;          // NEEDS YOU: when to chime again (0: no)
  void countFile(const char *path);   // a file changed this turn (each counted once)
};
static Session sessions[MAX_SESSIONS];
static int cur = -1;                  // the session shown big
static bool listView = false;         // the list, chosen with the wheel
static uint32_t pickUntil = 0;        // the wheel chose what to show; until then (0: JogDeck chooses)
static bool shownList = false, shownIdle = false;   // what the last frame showed
static int cursor = 0;
static int doneToday = 0, doneDay = -1;
static uint32_t agentSecToday = 0, longestSecToday = 0;   // turn times today

// The sessions heard from last (kept after they end), for the idle screen
struct Recent {
  bool used = false;
  char id[41] = "";
  char project[40] = "";
  AgState result = AG_IDLE;           // how the last turn ended: DONE, ERROR, else IDLE
  uint32_t at = 0;                    // millis() of that
};
static Recent recent[4];
static uint32_t lastEventAt = 0;      // millis() of the last good event (0: none yet)
static bool everSeen = false;         // an event ever arrived (kept in flash)
static char lastSeen[8] = "";         // "14:02"

// Milliseconds from `then` to `now`; 0 if `then` is later (an event stamped after `now` was read)
static uint32_t ageOf(uint32_t now, uint32_t then) {
  int32_t d = (int32_t)(now - then);
  return d > 0 ? (uint32_t)d : 0;
}

static int sessionCount() {
  int n = 0;
  for (auto &s : sessions) n += s.used;
  return n;
}
// the sessions in list order: waiting first, then error, working, thinking, done, idle
static int ordered(int *out) {
  int n = 0;
  for (int i = 0; i < MAX_SESSIONS; i++)
    if (sessions[i].used) out[n++] = i;
  for (int a = 1; a < n; a++)
    for (int b = a; b > 0; b--) {
      const UiSession &x = sessions[out[b - 1]].ui, &y = sessions[out[b]].ui;
      int px = x.state * 2 + (x.state == AG_WAITING && x.dismissed), py = y.state * 2 + (y.state == AG_WAITING && y.dismissed);
      if (px > py || (px == py && sessions[out[b - 1]].lastHeard < sessions[out[b]].lastHeard)) {
        int t = out[b]; out[b] = out[b - 1]; out[b - 1] = t;
      }
    }
  return n;
}
static uint32_t hashOf(const char *s) {
  uint32_t h = 2166136261u;
  while (*s) { h ^= (uint8_t)*s++; h *= 16777619u; }
  return h;
}
void Session::countFile(const char *path) {
  if (!path || !path[0]) return;
  uint32_t h = hashOf(path);
  for (int k = 0; k < fileCount; k++)
    if (files[k] == h) return;
  if (fileCount < MAX_FILES) files[fileCount++] = h;
}
static void copyText(char *dst, size_t n, const char *src) {   // printable ASCII only
  size_t j = 0;
  for (const char *p = src ? src : ""; *p && j + 1 < n; p++) {
    uint8_t c = (uint8_t)*p;
    if (c == '\t' || c == '\n' || c == '\r') c = ' ';
    if (c < 32 || c > 126) {               // UTF-8: one '?' per character
      if ((c & 0xC0) == 0x80) continue;
      c = '?';
    }
    if (c == ' ' && j > 0 && dst[j - 1] == ' ' && !(j >= 2 && dst[j - 2] != ' ')) continue;   // no runs of spaces
    dst[j++] = (char)c;
  }
  dst[j] = 0;
}

// A prompt or message for the screen: harness tags (<task-notification> ...) go,
// and text that is mostly not English letters (the fonts have only ASCII) is
// dropped rather than shown as "???????"
static void copyPrompt(char *dst, size_t n, const char *src) {
  char tmp[256];
  size_t j = 0;
  int ascii = 0, other = 0;
  const char *p = src ? src : "";
  while (*p == ' ' || *p == '\n' || *p == '\t' || *p == '\r') p++;
  if (*p == '<') { dst[0] = 0; return; }                    // a message from the tool, not typed
  for (; *p && j + 1 < sizeof tmp; p++) {
    uint8_t c = (uint8_t)*p;
    if (c == '<' && (isalpha((uint8_t)p[1]) || p[1] == '/')) {   // <tag ...>: skip it
      const char *e = strchr(p, '>');
      if (e) { p = e; tmp[j++] = ' '; continue; }
    }
    if (c >= 0x80) {
      if ((c & 0xC0) != 0x80) other++;                       // one per character
      continue;
    }
    if (c > ' ' && c < 127) ascii++;
    tmp[j++] = (char)c;
  }
  tmp[j] = 0;
  if (other > 0 && (ascii < 4 || other * 2 > ascii)) { dst[0] = 0; return; }
  copyText(dst, n, tmp);
  size_t k = strlen(dst);                                    // no space at either end
  while (k > 0 && dst[k - 1] == ' ') dst[--k] = 0;
  if (dst[0] == ' ') memmove(dst, dst + 1, k);
}

// ── Sound and the light on the back ──────────────────────────────────────────
static void chime(AgState st) {
  if (!cfg.sound || quietNow()) return;
  JogDeck.speaker.volume(cfg.volume);
  switch (st) {
    case AG_WAITING: JogDeck.speaker.tone(880, 120); JogDeck.speaker.tone(660, 200); break;
    case AG_DONE: JogDeck.speaker.tone(1568, 250); break;
    case AG_ERROR: JogDeck.speaker.tone(220, 350); break;
    default: break;
  }
}

static void showSession(int i) {
  cur = i;
  listView = false;
}
static void rollDay() {               // a new day: today's numbers start again
  struct tm tm;
  if (!localNow(tm) || tm.tm_yday == doneDay) return;
  if (doneDay >= 0) { doneToday = 0; agentSecToday = 0; longestSecToday = 0; }
  doneDay = tm.tm_yday;
}
static void noteRecent(const char *id, const char *project, AgState st, uint32_t now) {
  int k = -1, oldest = 0;
  for (int i = 0; i < 4; i++)
    if (recent[i].used && !strncmp(recent[i].id, id, 40)) k = i;
  if (k < 0) {
    for (int i = 0; i < 4; i++) {
      if (!recent[i].used) { k = i; break; }
      if (ageOf(now, recent[i].at) > ageOf(now, recent[oldest].at)) oldest = i;
    }
    if (k < 0) k = oldest;
    recent[k] = Recent();
    recent[k].used = true;
    snprintf(recent[k].id, sizeof recent[k].id, "%s", id);
    recent[k].at = now;
  }
  Recent &r = recent[k];
  if (project[0]) snprintf(r.project, sizeof r.project, "%s", project);
  if (st == AG_DONE || st == AG_ERROR) { r.result = st; r.at = now; }
  else if (st != AG_IDLE) { r.result = AG_IDLE; r.at = now; }     // working again: the last result is old
}

// One event from the computer. Returns an error, or nullptr.
static const char *applyEvent(JsonDocument &doc) {
  const char *id = doc["id"] | "";
  if (!id[0]) return "no id";
  uint32_t now = millis();
  int i = -1, freeSlot = -1;
  for (int k = 0; k < MAX_SESSIONS; k++) {
    if (sessions[k].used && !strncmp(sessions[k].id, id, 40)) i = k;
    if (!sessions[k].used && freeSlot < 0) freeSlot = k;
  }
  const char *stateStr = doc["state"] | "";
  if (!strcmp(stateStr, "end")) {
    if (i >= 0) { sessions[i].used = false; if (cur == i) cur = -1; }
    lastEventAt = now;
    return nullptr;
  }
  AgState st;
  if (!strcmp(stateStr, "thinking")) st = AG_THINKING;
  else if (!strcmp(stateStr, "working")) st = AG_WORKING;
  else if (!strcmp(stateStr, "waiting")) st = AG_WAITING;
  else if (!strcmp(stateStr, "done")) st = AG_DONE;
  else if (!strcmp(stateStr, "error")) st = AG_ERROR;
  else if (!strcmp(stateStr, "idle") || !stateStr[0]) st = AG_IDLE;
  else return "unknown state";

  if (i < 0) {                                   // a new session
    i = freeSlot;
    if (i < 0) {                                 // full: the one heard from least recently (not waiting)
      uint32_t oldest = 0;
      for (int k = 0; k < MAX_SESSIONS; k++) {
        if (sessions[k].ui.state == AG_WAITING) continue;
        uint32_t age = ageOf(now, sessions[k].lastHeard);
        if (i < 0 || age > oldest) { i = k; oldest = age; }
      }
      if (i < 0) return "full";
      if (cur == i) cur = -1;                    // its screen goes with it
    }
    sessions[i] = Session();
    sessions[i].used = true;
    snprintf(sessions[i].id, sizeof sessions[i].id, "%s", id);
    sessions[i].ui.since = now;
  }
  Session &s = sessions[i];
  uint64_t t = doc["t"] | (uint64_t)0;
  if (t && s.lastT && t < s.lastT) return nullptr;   // arrived late: a newer one is shown
  if (t) s.lastT = t;
  if (doc["tz"].is<int>()) {
    int tz = constrain((int)doc["tz"], -14 * 60, 14 * 60);
    if (tz != tzMin) { tzMin = tz; prefs.putInt("tz", tzMin); }
  }

  const char *agent = doc["agent"] | "";
  if (agent[0]) s.ui.codex = !strcasecmp(agent, "codex");
  const char *project = doc["project"] | "";
  if (project[0]) copyText(s.ui.project, sizeof s.ui.project, project);
  if (doc["ctx"].is<int>()) s.ui.ctx = constrain((int)doc["ctx"], 0, 100);

  AgState was = s.ui.state;
  bool active = st == AG_THINKING || st == AG_WORKING || st == AG_WAITING;
  if (active && (doc["new"] | false || !s.turnRunning)) {    // a turn begins
    s.turnStart = now;
    s.turnRunning = true;
    s.fileCount = 0;
    s.ui.files = -1;
  }
  const char *verb = doc["verb"] | "";
  const char *target = doc["target"] | "";
  const char *text = doc["text"] | "";
  if (st == AG_WORKING) {
    char v[8];
    copyText(v, sizeof v, verb[0] ? verb : "WORK");
    for (char *p = v; *p; p++) *p = (char)toupper(*p);
    strcpy(s.ui.verb, v);
    copyText(s.ui.target, sizeof s.ui.target, target);
    if (!strcmp(v, "EDIT") || !strcmp(v, "WRITE")) {   // count each changed file once
      JsonArrayConst paths = doc["paths"].as<JsonArrayConst>();
      if (paths.isNull()) s.countFile(target);
      else
        for (JsonVariantConst p : paths) s.countFile(p | "");
    }
  } else if (st == AG_WAITING) {
    char v[8], tg[80];
    copyText(v, sizeof v, verb);
    copyText(tg, sizeof tg, target);
    if (v[0] && tg[0]) snprintf(s.ui.text, sizeof s.ui.text, "%s  %s", v, tg);
    else copyText(s.ui.text, sizeof s.ui.text, tg[0] ? tg : text[0] ? text : "Permission needed");
  } else if (text[0]) {
    copyPrompt(s.ui.text, sizeof s.ui.text, text);
  } else if (st == AG_ERROR) {
    s.ui.text[0] = 0;
  }
  if (st == AG_THINKING && doc["new"] | false) copyPrompt(s.ui.text, sizeof s.ui.text, text);

  rollDay();
  if (st == AG_DONE || st == AG_ERROR || st == AG_IDLE) {    // the turn ends
    if (s.turnRunning) {
      s.ui.elapsed = ageOf(now, s.turnStart) / 1000;
      agentSecToday += s.ui.elapsed;
      if (s.ui.elapsed > longestSecToday) longestSecToday = s.ui.elapsed;
    }
    s.turnRunning = false;
  }
  if (st == AG_DONE) s.ui.files = s.fileCount > 0 ? s.fileCount : -1;

  // waiting -> waiting (another permission) keeps it dismissed only if it is the same request
  bool changed = st != was;
  s.ui.state = st;
  s.lastHeard = now;
  if (changed) { s.ui.since = now; s.ui.dismissed = false; }
  if (st != AG_WAITING) s.remindAt = 0;

  noteRecent(s.id, s.ui.project, st, now);
  if (changed && st == AG_WAITING) {           // it needs you: shown at once, whatever the wheel chose
    s.remindAt = cfg.remind ? now + 60000 : 0;
    chime(AG_WAITING);
    showSession(i);
    pickUntil = 0;
  } else if (changed && st == AG_DONE) {       // DONE and ERROR show by themselves unless the wheel chose
    doneToday++;
    chime(AG_DONE);
  } else if (changed && st == AG_ERROR) {
    chime(AG_ERROR);
  }

  lastEventAt = now;
  if (!everSeen) { everSeen = true; prefs.putBool("seen", true); }
  struct tm tm;
  if (localNow(tm)) snprintf(lastSeen, sizeof lastSeen, "%02d:%02d", tm.tm_hour, tm.tm_min);
  return nullptr;
}

// The quiet changes as time passes: DONE turns idle, old sessions go, reminders
static void tickSessions(uint32_t now) {
  for (int i = 0; i < MAX_SESSIONS; i++) {
    Session &s = sessions[i];
    if (!s.used) continue;
    if (s.turnRunning) s.ui.elapsed = ageOf(now, s.turnStart) / 1000;
    if (s.ui.state == AG_DONE && ageOf(now, s.ui.since) > 2800) { s.ui.state = AG_IDLE; s.ui.since = now; }
    if (s.remindAt && (int32_t)(now - s.remindAt) >= 0) {
      s.remindAt = 0;
      if (s.ui.state == AG_WAITING && !s.ui.dismissed) chime(AG_WAITING);
    }
    uint32_t limit = (uint32_t)cfg.forgetMin * 60000UL * (s.ui.state == AG_WAITING ? 4 : 1);
    if (ageOf(now, s.lastHeard) > limit) { s.used = false; if (cur == i) cur = -1; }
  }
  if (cur >= 0 && !sessions[cur].used) cur = -1;
}

// ── The little web server for the computer (port 8080) ───────────────────────
static String myAddress() { return WiFi.localIP().toString() + ":8080"; }

static void sendJson(int code, const char *body) {
  agentServer.sendHeader("Cache-Control", "no-store");
  agentServer.send(code, "application/json", body);
}

static void handleEvent() {
  if (!agentServer.hasArg("plain")) { sendJson(400, "{\"ok\":false,\"error\":\"no body\"}"); return; }
  const String &body = agentServer.arg("plain");
  if (body.length() > 4096) { sendJson(413, "{\"ok\":false,\"error\":\"too long\"}"); return; }
  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, body, DeserializationOption::NestingLimit(4));
  if (err || !doc.is<JsonObject>()) { sendJson(400, "{\"ok\":false,\"error\":\"not JSON\"}"); return; }
  const char *e = applyEvent(doc);
  if (e) {
    char out[64];
    snprintf(out, sizeof out, "{\"ok\":false,\"error\":\"%s\"}", e);
    sendJson(400, out);
    return;
  }
  sendJson(200, "{\"ok\":true}");
}

static const char *stateName(AgState s) {
  static const char *N[] = {"waiting", "error", "working", "thinking", "done", "idle"};
  return N[s];
}

static void handleStatus() {
  JsonDocument doc;
  doc["app"] = "AgentLight";
  doc["version"] = APP_VERSION;
  JsonArray arr = doc["sessions"].to<JsonArray>();
  int o[MAX_SESSIONS], n = ordered(o);
  for (int k = 0; k < n; k++) {
    const Session &s = sessions[o[k]];
    JsonObject j = arr.add<JsonObject>();
    j["id"] = s.id;
    j["agent"] = s.ui.codex ? "codex" : "claude";
    j["project"] = s.ui.project;
    j["state"] = stateName(s.ui.state);
    if (s.ui.state == AG_WORKING) { j["verb"] = s.ui.verb; j["target"] = s.ui.target; }
    if (s.ui.text[0]) j["text"] = s.ui.text;
    j["seconds"] = s.ui.elapsed;
  }
  String out;
  serializeJson(doc, out);
  sendJson(200, out.c_str());
}

// curl <jogdeck>:8080 | sh   - fetches the script and runs its installer
static void handleInstaller() {
  String a = myAddress();
  String sh;
  sh.reserve(900);
  sh += "#!/bin/sh\n";
  sh += "# JogDeck AgentLight: connects Claude Code and Codex on this computer to the JogDeck at " + a + "\n";
  sh += "set -e\n";
  sh += "command -v python3 >/dev/null 2>&1 || { echo 'AgentLight needs python3 (macOS: xcode-select --install).'; exit 1; }\n";
  sh += "mkdir -p \"$HOME/.agentlight\"\n";
  sh += "curl -fsS -m 10 -o \"$HOME/.agentlight/agentlight.py\" http://" + a + "/agentlight.py\n";
  sh += "python3 \"$HOME/.agentlight/agentlight.py\" install --host " + a + " </dev/null\n";
  agentServer.send(200, "text/plain; charset=utf-8", sh);
}

static void handleScript() {
  agentServer.send_P(200, "text/plain; charset=utf-8", (const char *)COMPANION_PY, COMPANION_PY_LEN);
}

static bool serverOn = false;
static void startServer() {
  if (serverOn) return;
  agentServer.on("/api/agent", HTTP_POST, handleEvent);
  agentServer.on("/api/agent", HTTP_GET, handleStatus);
  agentServer.on("/agentlight.py", HTTP_GET, handleScript);
  agentServer.on("/", HTTP_GET, handleInstaller);
  agentServer.onNotFound([] { sendJson(404, "{\"ok\":false,\"error\":\"not here\"}"); });
  agentServer.begin();
  serverOn = true;
  Serial.printf("AgentLight listening at http://%s/api/agent\n", myAddress().c_str());
}

// ── Menu ─────────────────────────────────────────────────────────────────────
enum { I_PHONE, I_SOUND, I_QUIET, I_BRIGHT, I_APPS, I_COUNT };
static const char *ITEMS[I_COUNT] = {"PHONE SETTINGS", "SOUNDS", "QUIET HOURS", "BRIGHTNESS", "APPS"};
static char valueText[I_COUNT][24];
static const char *values[I_COUNT];
static bool menuOpen = false;
static int menuSel = 0;
static uint32_t lastInput = 0;
static bool phoneOpen = false;        // PHONE SETTINGS: the SET UP screen until the wheel moves

static void menuValues() {
  for (int i = 0; i < I_COUNT; i++) { valueText[i][0] = 0; values[i] = valueText[i]; }
  snprintf(valueText[I_SOUND], 24, "%s", cfg.sound ? "ON" : "OFF");
  if (cfg.quiet) snprintf(valueText[I_QUIET], 24, "%02d-%02d", cfg.quietFrom / 60, cfg.quietTo / 60);
  else snprintf(valueText[I_QUIET], 24, "OFF");
  snprintf(valueText[I_BRIGHT], 24, "%d%%", cfg.bright);
  if (JogDeckApps.updateAvailable()) snprintf(valueText[I_APPS], 24, "NEW %s", JogDeckApps.latest());
}

static bool drawNow = false;
static void openApps() {
  JogDeckApps.open();                  // its own screen; comes back when left
  lastInput = millis();
  JogDeck.brightness(cfg.bright);
  menuOpen = false;
  drawNow = true;
}

static void menuPress() {
  switch (menuSel) {
    case I_PHONE: menuOpen = false; phoneOpen = true; break;
    case I_SOUND:
      cfg.sound = !cfg.sound;
      settings.set("sound", cfg.sound ? 1L : 0L);
      if (cfg.sound) { JogDeck.speaker.volume(cfg.volume); JogDeck.speaker.tone(1568, 120); }
      break;
    case I_QUIET: cfg.quiet = !cfg.quiet; settings.set("quiet", cfg.quiet ? 1L : 0L); break;
    case I_BRIGHT: {
      int k = 0;
      while (k < 4 && BRIGHT_STEPS[k] <= cfg.bright) k++;
      cfg.bright = BRIGHT_STEPS[k % 4];
      settings.set("bright", (long)cfg.bright);
      JogDeck.brightness(cfg.bright);
      break;
    }
    case I_APPS: openApps(); break;
  }
}

static void wheel(JogEvent e, uint32_t now) {
  if (e == JOG_NONE) return;
  lastInput = now;
  if (menuOpen) {
    if (e == JOG_UP) menuSel = (menuSel + I_COUNT - 1) % I_COUNT;
    else if (e == JOG_DOWN) menuSel = (menuSel + 1) % I_COUNT;
    else if (e == JOG_CENTER) menuPress();
    else if (e == JOG_HOLD) menuOpen = false;
    return;
  }
  if (phoneOpen) { phoneOpen = false; return; }
  if (e == JOG_HOLD) { menuOpen = true; menuSel = 0; return; }
  int o[MAX_SESSIONS], n = ordered(o);
  if (n == 0) return;
  pickUntil = now + 60000;                     // the wheel chooses for the next minute
  if (pickUntil == 0) pickUntil = 1;
  if (shownIdle) { listView = true; cursor = 0; return; }   // the idle screen: any move opens the list
  if (shownList) {
    listView = true;
    if (e == JOG_UP && cursor > 0) cursor--;
    else if (e == JOG_DOWN && cursor < n - 1) cursor++;
    else if (e == JOG_CENTER) showSession(o[constrain(cursor, 0, n - 1)]);
    return;
  }
  int pos = 0;
  for (int k = 0; k < n; k++) if (o[k] == cur) pos = k;
  if (e == JOG_UP) showSession(o[(pos + n - 1) % n]);
  else if (e == JOG_DOWN) showSession(o[(pos + 1) % n]);
  else if (e == JOG_CENTER) {
    int i = cur >= 0 ? cur : o[0];
    Session &s = sessions[i];
    if (s.ui.state == AG_WAITING && !s.ui.dismissed) { s.ui.dismissed = true; s.remindAt = 0; JogDeck.speaker.stop(); pickUntil = 0; }
    else if (s.ui.state == AG_ERROR) { s.ui.state = AG_IDLE; s.ui.since = now; pickUntil = 0; }
    else { listView = true; cursor = 0; }
  }
}

// What JogDeck shows by itself (the wheel has not chosen): one that needs you,
// then an error, then a fresh DONE; 2 or more at work: the list; 1: that one;
// none: the idle screen. Returns the session to show big, -1 for the list,
// -2 for the idle screen.
static int autoChoice(const int *o, int n) {
  int active = 0, one = -1;
  for (int k = 0; k < n; k++) {
    const UiSession &u = sessions[o[k]].ui;
    if (u.state == AG_WAITING && !u.dismissed) return o[k];
  }
  for (int k = 0; k < n; k++) if (sessions[o[k]].ui.state == AG_ERROR) return o[k];
  for (int k = 0; k < n; k++) if (sessions[o[k]].ui.state == AG_DONE) return o[k];
  for (int k = 0; k < n; k++) {
    AgState st = sessions[o[k]].ui.state;
    if (st == AG_WAITING || st == AG_WORKING || st == AG_THINKING) { active++; if (one < 0) one = o[k]; }
  }
  if (active >= 2) return -1;
  if (active == 1) return one;
  return -2;
}

// ── The light on the back ────────────────────────────────────────────────────
static void backLight(AgState st, bool dismissed, bool show, uint32_t now, uint32_t since) {
  static uint32_t lastRgb = 0xFFFFFFFF;
  float level = 0;
  uint32_t rgb = 0;
  if (show && cfg.glow) {
    switch (st) {
      case AG_WAITING:
        rgb = 0xFF8A1F;
        level = dismissed ? 1 : 0.15f + 0.85f * (sinf((now % 1000) / 1000.0f * 6.2831853f) * 0.5f + 0.5f);
        break;
      case AG_THINKING: rgb = 0x4C8DFF; level = 0.15f + 0.85f * (sinf((now % 3000) / 3000.0f * 6.2831853f) * 0.5f + 0.5f); break;
      case AG_WORKING: rgb = 0x2EE6D6; level = 1; break;
      case AG_DONE: rgb = 0x3DDC84; level = now - since < 3000 ? 1 : 0; break;
      case AG_ERROR: rgb = 0xFF4D4D; level = 1; break;
      default: break;
    }
  }
  float max = cfg.glow == 1 ? 18 : 60;      // it is bright: 60 of 255 at most
  uint8_t r = (uint8_t)(((rgb >> 16) & 255) * level * max / 255), g = (uint8_t)(((rgb >> 8) & 255) * level * max / 255),
          b = (uint8_t)((rgb & 255) * level * max / 255);
  uint32_t packed = (uint32_t)r << 16 | g << 8 | b;
  if (packed != lastRgb) { JogDeck.rgb(r, g, b); lastRgb = packed; }
}

// ── Serial, for testing without a computer: ev {"id":"a","state":"waiting",...} ──
static void serialCommands() {
  static char line[600];
  static size_t len = 0;
  while (Serial.available()) {
    char c = (char)Serial.read();
    if (c == '\r') continue;
    if (c != '\n') { if (len + 1 < sizeof line) line[len++] = c; continue; }
    line[len] = 0;
    len = 0;
    if (!strncmp(line, "ev ", 3)) {
      JsonDocument doc;
      if (deserializeJson(doc, line + 3) || !doc.is<JsonObject>()) { Serial.println("not JSON"); continue; }
      const char *e = applyEvent(doc);
      Serial.println(e ? e : "ok");
    } else if (!strcmp(line, "s")) {
      Serial.printf("AgentLight %s  wifi %s  %s  sessions %d  heap %u\n", APP_VERSION, settings.online() ? "on" : "off",
                    settings.online() ? myAddress().c_str() : "", sessionCount(), (unsigned)ESP.getFreeHeap());
      for (auto &s : sessions)
        if (s.used) Serial.printf("  %s %s %s %s %s\n", s.id, s.ui.project, stateName(s.ui.state), s.ui.verb, s.ui.target);
    } else if (line[0]) {
      Serial.println("Commands: s (status), ev {json} (an event as from the computer)");
    }
  }
}

// ── Setup and loop ───────────────────────────────────────────────────────────
static UiView v;

void setup() {
  Serial.begin(115200);
  JogDeck.display.setSpiHz(40000000);
  JogDeck.begin();
  JogDeckApps.begin(settings);   // hold the wheel UP at power-on: update, or install another project
  fb = JogDeck.display.framebuffer();
  if (!fb) {
    Serial.println("AgentLight needs the screen buffer (PSRAM: OPI PSRAM).");
    while (true) delay(1000);
  }
  declareSettings();
  bool heldIn = JogDeck.held(JOG_CENTER);
  settings.begin(0);                   // join the saved Wi-Fi, don't wait (the screen says so)
  if (heldIn && !settings.setupOpen()) settings.openSetup();
  readSettings();
  prefs.begin("agentlight", false);
  tzMin = prefs.getInt("tz", 0);
  everSeen = prefs.getBool("seen", false);
  Serial.println("AgentLight ready. Commands: s, ev {json}");
}

void loop() {
  uint32_t now = millis();
  settings.loop();
  if (settings.changed()) readSettings();
  if (settings.online()) {
    startServer();
    agentServer.handleClient();
    if (!ntpStarted) { configTime(0, 0, "pool.ntp.org", "time.google.com"); ntpStarted = true; }
  }
  serialCommands();
  now = millis();                     // events above may be stamped later than the top of loop()
  JogEvent e = JogDeck.jog();
  wheel(e, now);
  tickSessions(now);
  if (menuOpen && now - lastInput > 20000) menuOpen = false;
  if (phoneOpen && now - lastInput > 120000) phoneOpen = false;
  if (sessionCount() > 0 || listView || menuOpen) JogDeck.stayAwake();

  // ── what to show ──
  int o[MAX_SESSIONS], n = ordered(o);
  bool online = settings.online();
  bool setupAp = settings.setupOpen();
  bool qr = false;
  const Session *shown = nullptr;
  if (menuOpen) {
    menuValues();
    v.screen = UI_MENU;
    v.items = ITEMS; v.values = values; v.itemCount = I_COUNT; v.sel = menuSel;
  } else if (setupAp || phoneOpen || (online && !everSeen && n == 0)) {
    v.screen = UI_SETUP;
    qr = true;
    if (setupAp && !online) {
      snprintf(v.title, sizeof v.title, "SET UP");
      snprintf(v.line1, sizeof v.line1, "1  Scan to join %s", settings.apName());
      snprintf(v.line2, sizeof v.line2, "2  Choose your home Wi-Fi");
      snprintf(v.command, sizeof v.command, "%s", "");
    } else if (!online) {
      snprintf(v.title, sizeof v.title, "SET UP");
      snprintf(v.line1, sizeof v.line1, "Joining %.24s ...", settings.wifiName());
      v.line2[0] = 0; v.command[0] = 0;
      qr = false;
    } else {
      snprintf(v.title, sizeof v.title, "SET UP");
      snprintf(v.line1, sizeof v.line1, "1  Scan with your phone");
      snprintf(v.line2, sizeof v.line2, "2  On your computer run:");
      snprintf(v.command, sizeof v.command, "curl %s|sh", myAddress().c_str());
    }
  } else if (!online) {
    v.screen = UI_OFFLINE;
    snprintf(v.headline, sizeof v.headline, "NO WI-FI");
    snprintf(v.message, sizeof v.message, "Joining %.24s", settings.wifiName());
    snprintf(v.lastSeen, sizeof v.lastSeen, "%s%s", lastSeen[0] ? "last seen " : "", lastSeen);
    snprintf(v.wifi, sizeof v.wifi, "HOLD = MENU");
  } else if (n == 0) {
    bool heard = lastEventAt && ageOf(now, lastEventAt) < (uint32_t)cfg.forgetMin * 60000UL;
    if (heard) {
      v.screen = UI_IDLE;
    } else {
      v.screen = UI_OFFLINE;
      snprintf(v.headline, sizeof v.headline, "OFFLINE");
      snprintf(v.message, sizeof v.message, "Waiting for your computer");
      snprintf(v.lastSeen, sizeof v.lastSeen, "%s%s", lastSeen[0] ? "last seen " : "", lastSeen);
      snprintf(v.wifi, sizeof v.wifi, "WI-FI OK");
    }
  } else {
    bool picked = pickUntil && (int32_t)(pickUntil - now) > 0;
    if (!picked) { pickUntil = 0; listView = false; }
    int show = autoChoice(o, n);
    bool urgent = show >= 0 && sessions[show].ui.state == AG_WAITING;   // needs you: beats the wheel
    if (picked && !urgent) show = listView ? -1 : (cur >= 0 ? cur : o[0]);
    if (show == -1) {
      v.screen = UI_LIST;
      v.rowCount = n;
      for (int k = 0; k < n; k++) v.rows[k] = &sessions[o[k]].ui;
      if (!picked) cursor = 0;
      if (cursor >= n) cursor = n - 1;
      v.cursor = cursor;
      shown = &sessions[o[0]];
    } else if (show == -2) {
      v.screen = UI_IDLE;
    } else {
      cur = show;
      shown = &sessions[cur];
      v.screen = UI_SESSION;
      v.s = &shown->ui;
    }
  }
  shownList = v.screen == UI_LIST;
  shownIdle = v.screen == UI_IDLE;
  if (v.screen == UI_IDLE) {
    static const char *const WD[] = {"SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"};
    static const char *const MO[] = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN", "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};
    struct tm tm;
    v.haveTime = localNow(tm);
    v.hh = tm.tm_hour; v.mm = tm.tm_min;
    if (v.haveTime) snprintf(v.date, sizeof v.date, "%s %d %s", WD[tm.tm_wday % 7], tm.tm_mday, MO[tm.tm_mon % 12]);
    else v.date[0] = 0;
    rollDay();
    v.doneToday = doneToday;
    v.agentSecToday = agentSecToday;
    v.longestSecToday = longestSecToday;
    v.quiet = quietNow();
    int idx[4], m = 0;                         // newest first
    for (int k = 0; k < 4; k++) if (recent[k].used) idx[m++] = k;
    for (int a = 1; a < m; a++)
      for (int b = a; b > 0 && ageOf(now, recent[idx[b]].at) < ageOf(now, recent[idx[b - 1]].at); b--) {
        int t = idx[b]; idx[b] = idx[b - 1]; idx[b - 1] = t;
      }
    v.recentCount = m > 3 ? 3 : m;
    for (int k = 0; k < v.recentCount; k++) {
      const Recent &r = recent[idx[k]];
      snprintf(v.recent[k].project, sizeof v.recent[k].project, "%s", r.project[0] ? r.project : "session");
      v.recent[k].result = r.result;
      v.recent[k].ageSec = ageOf(now, r.at) / 1000;
    }
  }

  // the light: an agent that needs you wins, else what is on the screen
  const Session *lit = shown;
  for (int k = 0; k < n; k++)
    if (sessions[o[k]].ui.state == AG_WAITING && !sessions[o[k]].ui.dismissed) lit = &sessions[o[k]];
  bool showLight = lit && !menuOpen && (v.screen == UI_SESSION || v.screen == UI_LIST);
  backLight(lit ? lit->ui.state : AG_IDLE, lit && lit->ui.dismissed, showLight, now, lit ? lit->ui.since : 0);

  // ── draw, about 30 frames a second (20 while the lightbox breathes) ──
  static uint32_t lastFrame = 0;
  uint32_t gap = (v.screen == UI_SESSION && v.s->state == AG_WAITING && !v.s->dismissed) ? 50 : 33;
  if (now - lastFrame < gap && e == JOG_NONE && !drawNow) { delay(1); return; }
  drawNow = false;
  lastFrame = now;
  uiDraw(fb, v, now);
  if (qr) settings.drawQr(209, 1, 74, LB_BLACK, LB_WHITE);
  JogDeck.display.flush();
}
