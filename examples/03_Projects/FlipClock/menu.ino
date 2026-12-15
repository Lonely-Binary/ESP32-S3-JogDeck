// FlipClock's settings menu on JogDeck itself: everything the phone page sets,
// with the wheel. Hold the wheel on the clock to open it.
//
//   UP / DOWN   move through the list; while changing a value: up or down
//   press       open, switch, or change a value (press again for its next part,
//               e.g. hours -> minutes, and to keep it)
//   hold        back: cancel a change, leave a list, leave the menu
// The menu closes by itself after 30 s without a touch, and when the alarm rings.

enum Page { P_MAIN, P_CITIES, P_CITY };
enum MainItem {
  MI_ALARM, MI_ALARMTIME, MI_ALARMDAYS, MI_ALARMVOL, MI_CITIES, MI_SOURCE, MI_SYNC, MI_DATE, MI_TIME,
  MI_CLOCK, MI_SECONDS, MI_CARDS, MI_FLIPSOUND, MI_FLIPVOL, MI_BRIGHT, MI_NIGHT, MI_NFROM, MI_NTO, MI_NBRIGHT, MI_PHONE, MI_APPS, MI_EXIT, MI_COUNT
};
enum CityItem { CI_ZONE, CI_FIRST, CI_REMOVE, CI_BACK, CI_COUNT };

static Page     mPage = P_MAIN;
static int      mSel[3] = {0, 0, 0};
static float    mPos = 0;
static bool     mEditing = false;
static int      mPart = 0;           // which part of the value is being changed
static int      mVal[3];             // the value while it is being changed
static int      mCity = 0;           // the city P_CITY is about
static bool     mDirty = true;
static uint32_t mTouched = 0, mFrameAt = 0;

static const char *const DAYS_TEXT[] = {"EVERY DAY", "MON - FRI", "SAT, SUN", "ONCE"};

static int mCount() {
  if (mPage == P_MAIN) return MI_COUNT;
  if (mPage == P_CITIES) return cfg.cities + (cfg.cities < MAX_CITIES ? 2 : 1);   // cities, Add, Back
  return CI_COUNT;
}

void menuOpen(uint32_t now) {
  mode = M_MENU;
  mPage = P_MAIN;
  mSel[P_MAIN] = 0;
  mPos = 0;
  mEditing = false;
  mTouched = now;
  mDirty = true;
}

void menuOpenAt(int item, uint32_t now) {
  menuOpen(now);
  mSel[P_MAIN] = item;
  mPos = item;
}

void menuOpenDate(uint32_t now) { menuOpenAt(MI_DATE, now); }

void menuClose(uint32_t now) {
  mode = M_CLOCK;
  mEditing = false;
  brightNow = -1;                               // back to the brightness of the hour
  lastCity = -1;
  updateClock(now, true);
}

// The time now in the city on screen (for Date and Time), or 1 Jan 2026 if the clock is not set
static struct tm nowHere() {
  struct tm tm;
  if (clockValid()) localIn(cur, time(nullptr), tm);
  else { memset(&tm, 0, sizeof tm); tm.tm_year = 126; tm.tm_mday = 1; }
  return tm;
}

static int daysIn(int month0, int year) {
  static const int d[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  bool leap = (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
  return month0 == 1 && leap ? 29 : d[month0];
}

// ── Starting and keeping a change ───────────────────────────────────────────
static void startEdit(int item) {
  mEditing = true;
  mPart = 0;
  if (mPage == P_CITY) { mVal[0] = cfg.zone[mCity] >= 0 ? cfg.zone[mCity] : 0; return; }
  struct tm tm = nowHere();
  switch (item) {
    case MI_ALARMTIME: mVal[0] = cfg.alarmH; mVal[1] = cfg.alarmM; break;
    case MI_ALARMDAYS: mVal[0] = cfg.alarmDays; break;
    case MI_ALARMVOL:  mVal[0] = cfg.alarmVolume; break;
    case MI_DATE:      mVal[0] = tm.tm_mday; mVal[1] = tm.tm_mon; mVal[2] = tm.tm_year + 1900; break;
    case MI_TIME:      mVal[0] = tm.tm_hour; mVal[1] = tm.tm_min; break;
    case MI_FLIPSOUND: mVal[0] = cfg.flipSound; break;
    case MI_FLIPVOL:   mVal[0] = cfg.flipVolume; break;
    case MI_BRIGHT:    mVal[0] = cfg.bright; break;
    case MI_NFROM:     mVal[0] = cfg.nightFrom / 60; mVal[1] = cfg.nightFrom % 60; break;
    case MI_NTO:       mVal[0] = cfg.nightTo / 60; mVal[1] = cfg.nightTo % 60; break;
    case MI_NBRIGHT:   mVal[0] = cfg.nightBright; break;
  }
}

static int partsOf(int item) {
  if (mPage == P_CITY) return 1;
  if (item == MI_DATE) return 3;
  if (item == MI_ALARMTIME || item == MI_TIME || item == MI_NFROM || item == MI_NTO) return 2;
  return 1;
}

// Set the clock to mVal (date or time changed) in the city on screen; the time now comes from the hand
static void setClockFrom(int item) {
  struct tm tm = nowHere();
  if (item == MI_DATE) { tm.tm_mday = mVal[0]; tm.tm_mon = mVal[1]; tm.tm_year = mVal[2] - 1900; }
  else { tm.tm_hour = mVal[0]; tm.tm_min = mVal[1]; tm.tm_sec = 0; }
  tm.tm_isdst = -1;
  setenv("TZ", cfg.tz[cur], 1);
  tzset();
  struct timeval tv = {mktime(&tm), 0};
  if (!cfg.manual) { cfg.manual = true; settings.set("source", 1L); startNtp(); }   // stops the internet time
  settimeofday(&tv, nullptr);
  lastSec = -1;
}

static void keepEdit(int item) {
  char buf[8];
  if (mPage == P_CITY) {
    int z = mVal[0], old = cfg.zone[mCity];
    // a city still called after its old zone takes the new zone's name
    if (old < 0 || !strcasecmp(cfg.label[mCity], ZONES[old].name)) {
      strncpy(cfg.label[mCity], ZONES[z].name, sizeof cfg.label[0] - 1);
      cfg.label[mCity][sizeof cfg.label[0] - 1] = 0;
    }
    cfg.zone[mCity] = z;
    saveCities();
  } else switch (item) {
    case MI_ALARMTIME:
      snprintf(buf, sizeof buf, "%02d:%02d", mVal[0], mVal[1]);
      settings.set("alarmat", String(buf));
      settings.set("alarm", 1L);                        // setting a time means: wake me
      lastAlarmMinute = -1;
      break;
    case MI_ALARMDAYS: settings.set("alarmdays", (long)mVal[0]); break;
    case MI_ALARMVOL:  settings.set("alarmvol", (long)mVal[0]); break;
    case MI_DATE:
    case MI_TIME:      setClockFrom(item); break;
    case MI_FLIPSOUND: settings.set("flipsound", (long)mVal[0]); break;
    case MI_FLIPVOL:   settings.set("flipvol", (long)mVal[0]); break;
    case MI_BRIGHT:    settings.set("bright", (long)mVal[0]); break;
    case MI_NFROM:
    case MI_NTO:
      snprintf(buf, sizeof buf, "%02d:%02d", mVal[0], mVal[1]);
      settings.set(item == MI_NFROM ? "nfrom" : "nto", String(buf));
      break;
    case MI_NBRIGHT:   settings.set("nbright", (long)mVal[0]); break;
  }
  int keep = cur;
  readSettings();
  if (keep < cfg.cities) cur = keep;
  mEditing = false;
  brightNow = -1;
  JogDeck.brightness(cfg.bright);
}

// UP / DOWN while changing a value
static void stepEdit(int item, int dir) {
  int &v = mVal[mPart];
  if (mPage == P_CITY) { v = (v + dir + ZONE_COUNT) % ZONE_COUNT; return; }
  switch (item) {
    case MI_ALARMTIME:
    case MI_TIME:
    case MI_NFROM:
    case MI_NTO:
      if (mPart == 0) v = (v + dir + 24) % 24;
      else v = (v + dir + 60) % 60;
      break;
    case MI_ALARMDAYS: v = (v + dir + 4) % 4; break;
    case MI_ALARMVOL:
      v = constrain(v + dir * 5, 5, 100);
      JogDeck.speaker.stop();
      JogDeck.speaker.volume(v);
      JogDeck.speaker.tone(2300, 70);                  // hear it
      break;
    case MI_DATE:
      if (mPart == 0) v = (v - 1 + dir + daysIn(mVal[1], mVal[2])) % daysIn(mVal[1], mVal[2]) + 1;
      else if (mPart == 1) v = (v + dir + 12) % 12;
      else v = constrain(v + dir, 2024, 2099);
      if (mVal[0] > daysIn(mVal[1], mVal[2])) mVal[0] = daysIn(mVal[1], mVal[2]);
      break;
    case MI_FLIPSOUND:
      v = (v + dir + SOUND_COUNT + 1) % (SOUND_COUNT + 1);
      JogDeck.speaker.stop();
      playFlipSound(v, cfg.flipVolume);                 // hear it
      break;
    case MI_FLIPVOL:
      v = constrain(v + dir * 5, 5, 100);
      JogDeck.speaker.stop();
      playFlipSound(cfg.flipSound ? cfg.flipSound : 2, v);
      break;
    case MI_BRIGHT:
    case MI_NBRIGHT:
      v = constrain(v + dir * 5, 5, 100);
      JogDeck.brightness(v);                           // see it
      break;
  }
}

static void cancelEdit() {
  mEditing = false;
  JogDeck.brightness(cfg.bright);
  JogDeck.speaker.volume(cfg.alarmVolume);
  brightNow = -1;
}

// ── The rows ────────────────────────────────────────────────────────────────
static MenuRow mRows[MAX_CITIES + 2 > MI_COUNT ? MAX_CITIES + 2 : MI_COUNT];
static char    mText[MAX_CITIES + 2 > MI_COUNT ? MAX_CITIES + 2 : MI_COUNT][32];

static void mainRows() {
  struct tm tm = nowHere();
  bool ed = mEditing;
  int s = mSel[P_MAIN];
  for (int i = 0; i < MI_COUNT; i++) {
    MenuRow &r = mRows[i];
    char *t = mText[i];
    r = MenuRow();
    r.value = t;
    t[0] = 0;
    bool e = ed && i == s;
    switch (i) {
      case MI_ALARM: r.label = "Alarm"; strcpy(t, cfg.alarm ? "ON" : "OFF"); break;
      case MI_ALARMTIME: {
        r.label = "Alarm time";
        int h = e ? mVal[0] : cfg.alarmH, m = e ? mVal[1] : cfg.alarmM;
        if (cfg.h12) snprintf(t, 32, "%d:%02d %s", h % 12 == 0 ? 12 : h % 12, m, h < 12 ? "AM" : "PM");
        else snprintf(t, 32, "%02d:%02d", h, m);
        if (e) {
          int colon = strchr(t, ':') - t;
          r.editStart = mPart == 0 ? 0 : colon + 1;
          r.editLen = mPart == 0 ? colon : 2;
        }
        break;
      }
      case MI_ALARMDAYS:
        r.label = "Alarm days"; strcpy(t, DAYS_TEXT[e ? mVal[0] : cfg.alarmDays]);
        if (e) { r.editStart = 0; r.editLen = strlen(t); }
        break;
      case MI_ALARMVOL:
        r.label = "Alarm volume"; snprintf(t, 32, "%d%%", e ? mVal[0] : cfg.alarmVolume);
        if (e) { r.editStart = 0; r.editLen = strlen(t); }
        break;
      case MI_CITIES:
        r.label = "Cities"; snprintf(t, 32, "%d", cfg.cities); r.more = true; break;
      case MI_SOURCE: r.label = "Time from"; strcpy(t, cfg.manual ? "BY HAND" : "INTERNET"); break;
      case MI_SYNC: {
        r.label = "Sync now"; r.more = true;
        if (!lastSync) { strcpy(t, "NOT YET"); break; }
        struct tm a, b;
        localIn(cur, lastSync, a);
        localIn(cur, time(nullptr), b);
        if (a.tm_yday == b.tm_yday && a.tm_year == b.tm_year) snprintf(t, 32, "TODAY %02d:%02d", a.tm_hour, a.tm_min);
        else snprintf(t, 32, "%d %s %02d:%02d", a.tm_mday, MON[a.tm_mon], a.tm_hour, a.tm_min);
        break;
      }
      case MI_DATE: {
        r.label = "Date";
        int d = e ? mVal[0] : tm.tm_mday, mo = e ? mVal[1] : tm.tm_mon, y = e ? mVal[2] : tm.tm_year + 1900;
        snprintf(t, 32, "%d %s %d", d, MON[mo], y);
        if (!clockValid() && !e) strcpy(t, "NOT SET");
        if (e) {
          int a = strchr(t, ' ') - t;
          if (mPart == 0) { r.editStart = 0; r.editLen = a; }
          else if (mPart == 1) { r.editStart = a + 1; r.editLen = 3; }
          else { r.editStart = a + 5; r.editLen = 4; }
        }
        break;
      }
      case MI_TIME: {
        r.label = "Time";
        int h = e ? mVal[0] : tm.tm_hour, m = e ? mVal[1] : tm.tm_min;
        if (cfg.h12) snprintf(t, 32, "%d:%02d %s", h % 12 == 0 ? 12 : h % 12, m, h < 12 ? "AM" : "PM");
        else snprintf(t, 32, "%02d:%02d", h, m);
        if (!clockValid() && !e) strcpy(t, "NOT SET");
        if (e) {
          int colon = strchr(t, ':') - t;
          r.editStart = mPart == 0 ? 0 : colon + 1;
          r.editLen = mPart == 0 ? colon : 2;
        }
        break;
      }
      case MI_CLOCK: r.label = "Clock"; strcpy(t, cfg.h12 ? "12 HOUR" : "24 HOUR"); break;
      case MI_SECONDS: r.label = "Seconds"; strcpy(t, cfg.seconds ? "ON" : "OFF"); break;
      case MI_CARDS: r.label = "Cards"; strcpy(t, cfg.cards ? "BLACK" : "WHITE"); break;
      case MI_FLIPSOUND:
        r.label = "Flip sound"; strcpy(t, SOUND_NAME[e ? mVal[0] : cfg.flipSound]);
        if (e) { r.editStart = 0; r.editLen = strlen(t); }
        break;
      case MI_FLIPVOL:
        r.label = "Flip volume"; snprintf(t, 32, "%d%%", e ? mVal[0] : cfg.flipVolume);
        if (e) { r.editStart = 0; r.editLen = strlen(t); }
        break;
      case MI_BRIGHT:
        r.label = "Brightness"; snprintf(t, 32, "%d%%", e ? mVal[0] : cfg.bright);
        if (e) { r.editStart = 0; r.editLen = strlen(t); }
        break;
      case MI_NIGHT: r.label = "Dim at night"; strcpy(t, cfg.night ? "ON" : "OFF"); break;
      case MI_NFROM:
      case MI_NTO: {
        r.label = i == MI_NFROM ? "Night from" : "Night until";
        int mins = i == MI_NFROM ? cfg.nightFrom : cfg.nightTo;
        int h = e ? mVal[0] : mins / 60, m = e ? mVal[1] : mins % 60;
        if (cfg.h12) snprintf(t, 32, "%d:%02d %s", h % 12 == 0 ? 12 : h % 12, m, h < 12 ? "AM" : "PM");
        else snprintf(t, 32, "%02d:%02d", h, m);
        if (e) {
          int colon = strchr(t, ':') - t;
          r.editStart = mPart == 0 ? 0 : colon + 1;
          r.editLen = mPart == 0 ? colon : 2;
        }
        break;
      }
      case MI_NBRIGHT:
        r.label = "Night brightness"; snprintf(t, 32, "%d%%", e ? mVal[0] : cfg.nightBright);
        if (e) { r.editStart = 0; r.editLen = strlen(t); }
        break;
      case MI_PHONE: r.label = "Phone settings"; strcpy(t, "CODE"); r.more = true; break;
      case MI_APPS:
        r.label = "Apps"; r.more = true;
        if (JogDeckApps.updateAvailable()) snprintf(t, 32, "NEW %s", JogDeckApps.latest());
        break;
      case MI_EXIT: r.label = "Back to the clock"; break;
    }
  }
}

static void cityRows() {
  time_t now = time(nullptr);
  for (int i = 0; i < cfg.cities; i++) {
    MenuRow &r = mRows[i];
    r = MenuRow();
    r.label = cfg.name[i];
    struct tm tm;
    localIn(i, now, tm);
    offsetText(tm, mText[i], 32);
    r.value = mText[i];
    r.more = true;
  }
  int n = cfg.cities;
  if (cfg.cities < MAX_CITIES) { mRows[n] = MenuRow(); mRows[n].label = "Add a city"; mRows[n].value = ""; mRows[n].more = true; n++; }
  mRows[n] = MenuRow(); mRows[n].label = "Back"; mRows[n].value = "";
}

static void oneCityRows() {
  for (int i = 0; i < CI_COUNT; i++) { mRows[i] = MenuRow(); mRows[i].value = mText[i]; mText[i][0] = 0; }
  mRows[CI_ZONE].label = "Time zone";
  int z = mEditing ? mVal[0] : cfg.zone[mCity];
  if (z >= 0) {
    // the offset in force today (summer time included)
    char off[12];
    struct tm tm;
    time_t t = clockValid() ? time(nullptr) : 1767225600;
    setenv("TZ", ZONES[z].tz, 1);
    tzset();
    localtime_r(&t, &tm);
    offsetText(tm, off, sizeof off);
    snprintf(mText[CI_ZONE], 32, "%s  %s", ZONES[z].name, off);
    for (char *p = mText[CI_ZONE]; *p; p++) *p = toupper((unsigned char)*p);
  } else strcpy(mText[CI_ZONE], "OWN RULE");
  if (mEditing) { mRows[CI_ZONE].editStart = 0; mRows[CI_ZONE].editLen = strlen(mText[CI_ZONE]); }
  mRows[CI_FIRST].label = mCity == 0 ? "First city" : "Make it the first";
  strcpy(mText[CI_FIRST], mCity == 0 ? "YES" : "");
  mRows[CI_REMOVE].label = "Remove";
  strcpy(mText[CI_REMOVE], cfg.cities > 1 ? "" : "LAST ONE");
  mRows[CI_BACK].label = "Back";
}

// ── Wi-Fi from the menu: the phone page, or the time now ────────────────────
// Joins the Wi-Fi (showing it, like the start screen), then shows the page's
// code and address, or gets the time. Wi-Fi goes off again on the way out.
enum NetJob { NJ_PHONE, NJ_SYNC };
static NetJob   njJob = NJ_PHONE;
static uint32_t njAt = 0, njDoneAt = 0, njFrameAt = 0;
static bool     njQr = false;          // the library's code screen is up

static void netStart(int job, uint32_t now) {
  mode = M_NET;
  njJob = (NetJob)job;
  njAt = now;
  njDoneAt = 0;
  njQr = false;
  wifiUp();
  if (job == NJ_SYNC) {
    if (cfg.manual) { cfg.manual = false; settings.set("source", 0L); }   // syncing means: the internet's time
    restartNtp();
  }
  if (!wifiSaved()) settings.openSetup();      // nothing to join: a phone gives JogDeck the Wi-Fi
}

static void netEnd(uint32_t now) {
  if (settings.setupOpen()) settings.closeSetup();
  wifiDown();
  menuOpenAt(njJob == NJ_PHONE ? MI_PHONE : MI_SYNC, now);
}

void netLoop(JogEvent e, uint32_t now) {
  if (ringing) { wifiDown(); menuClose(now); return; }
  bool online = settings.online(), setup = settings.setupOpen();
  // the page's code and address (on the home Wi-Fi, or the setup network)
  if ((njJob == NJ_PHONE && online) || setup) {
    if (!njQr || settings.screenChanged()) { settings.drawScreen(); njQr = true; }
    if (e == JOG_HOLD) settings.openSetup();                 // change the Wi-Fi
    else if (e != JOG_NONE) netEnd(now);
    else delay(5);
    return;
  }
  njQr = false;
  static const char *const PHONE_STEPS[2] = {"WI-FI", "PHONE PAGE"};
  static const char *const SYNC_STEPS[2] = {"WI-FI", "TIME"};
  uint32_t on = now - njAt;
  if (njJob == NJ_SYNC && online && !njDoneAt && ntpSynced) njDoneAt = now;
  if (njDoneAt && now - njDoneAt > 2000) { netEnd(now); return; }
  bool timeStep = njJob == NJ_SYNC && online;
  static uint32_t timeAt = 0;
  static bool wasTime = false;
  if (timeStep && !wasTime) timeAt = now;
  wasTime = timeStep;
  bool failed = timeStep ? (!njDoneAt && now - timeAt > TIME_MS) : on > JOIN_MS;
  if (e == JOG_HOLD && !timeStep) { settings.openSetup(); return; }
  if (e == JOG_CENTER || e == JOG_UP || e == JOG_DOWN) { netEnd(now); return; }

  if (now - njFrameAt < 33) { delay(2); return; }
  njFrameAt = now;
  char main[48], detail[64];
  StartView v = {0, failed, main, detail, nullptr, -1, now};
  v.names = njJob == NJ_PHONE ? PHONE_STEPS : SYNC_STEPS;
  v.steps = 2;
  const char *net = settings.wifiName();
  if (njDoneAt) {
    struct tm tm;
    localIn(cur, time(nullptr), tm);
    v.step = 2;
    snprintf(main, sizeof main, "Clock set");
    snprintf(detail, sizeof detail, "%02d:%02d:%02d in %s", tm.tm_hour, tm.tm_min, tm.tm_sec, cfg.name[cur]);
  } else if (timeStep && !failed) {
    v.step = 1;
    snprintf(main, sizeof main, "Getting the time");
    snprintf(detail, sizeof detail, "on %s", net);
    v.progress = (float)(now - timeAt) / TIME_MS;
    v.keys = "PRESS cancel";
  } else if (timeStep) {
    v.step = 1;
    snprintf(main, sizeof main, "No answer from the time server");
    snprintf(detail, sizeof detail, "The Wi-Fi works; is the internet on?");
    v.keys = "PRESS back";
  } else if (!failed) {
    snprintf(main, sizeof main, "Joining %s", net);
    snprintf(detail, sizeof detail, "%lu s", (unsigned long)(on / 1000));
    v.progress = (float)on / JOIN_MS;
    v.keys = "PRESS cancel  HOLD change Wi-Fi";
  } else {
    bool seen = WiFi.status() != WL_NO_SSID_AVAIL;
    snprintf(main, sizeof main, seen ? "Can't join %s" : "Can't find %s", net);
    snprintf(detail, sizeof detail, seen ? "Is the password right? Still trying." : "Is it on and in range? Still trying.");
    v.keys = "PRESS back  HOLD new Wi-Fi";
  }
  uiStart(fb, v);
  JogDeck.display.flush();
}

// ── Apps: update FlipClock, or install another project ──────────────────────
// The library's own screen; it joins Wi-Fi if needed and turns it off again.
// Installing restarts JogDeck; otherwise it comes back here, wheel let go.
static void openApps() {
  JogDeckApps.open();
  uint32_t now = millis();
  mTouched = now;                    // the 30 s close counts from now, not from before
  mFrameAt = now;
  mPos = mSel[P_MAIN];
  mEditing = false;
  mDirty = true;                     // the Apps screen drew over everything
  brightNow = -1;
  lastCity = -1;
  lastSec = -1;                      // the clock went on meanwhile
  simCount = 0;                      // drop serial-debug wheel moves queued meanwhile
  simHeld = 0;
}

// ── The wheel ───────────────────────────────────────────────────────────────
static void back(uint32_t now) {
  if (mEditing) { cancelEdit(); return; }
  if (mPage == P_MAIN) { menuClose(now); return; }
  if (mPage == P_CITY) { mPage = P_CITIES; mSel[P_CITIES] = mCity; }
  else { mPage = P_MAIN; mSel[P_MAIN] = MI_CITIES; }
  mPos = mSel[mPage];
}

static void press(uint32_t now) {
  int s = mSel[mPage];
  if (mEditing) {
    if (++mPart < partsOf(s)) return;                  // next part: minutes, month, year
    keepEdit(s);
    return;
  }
  if (mPage == P_MAIN) {
    switch (s) {
      case MI_ALARM:   settings.set("alarm", cfg.alarm ? 0L : 1L); lastAlarmMinute = -1; break;
      case MI_SOURCE:  settings.set("source", cfg.manual ? 0L : 1L); break;
      case MI_CLOCK:   settings.set("clock", cfg.h12 ? 0L : 1L); break;
      case MI_SECONDS: settings.set("seconds", cfg.seconds ? 0L : 1L); break;
      case MI_CARDS:   settings.set("cards", cfg.cards ? 0L : 1L); break;
      case MI_NIGHT:   settings.set("night", cfg.night ? 0L : 1L); break;
      case MI_CITIES:  mPage = P_CITIES; mSel[P_CITIES] = cur; mPos = cur; return;
      case MI_PHONE:   netStart(NJ_PHONE, now); return;
      case MI_APPS:    openApps(); return;
      case MI_SYNC:    netStart(NJ_SYNC, now); return;
      case MI_EXIT:    menuClose(now); return;
      default:         startEdit(s); return;
    }
    int keep = cur;
    readSettings();
    if (keep < cfg.cities) cur = keep;
    startNtp();
    lastSec = -1;
    return;
  }
  if (mPage == P_CITIES) {
    if (s < cfg.cities) { mCity = s; mPage = P_CITY; mSel[P_CITY] = CI_ZONE; mPos = 0; return; }
    if (s == cfg.cities && cfg.cities < MAX_CITIES) {          // add: a new city, then pick its zone
      int c = cfg.cities;
      int z = cfg.zone[cur] >= 0 ? cfg.zone[cur] : 0;
      strcpy(cfg.label[c], ZONES[z].name);
      cfg.zone[c] = z;
      cfg.rule[c][0] = 0;
      cfg.cities++;
      saveCities();
      readSettings();
      mCity = c; mPage = P_CITY; mSel[P_CITY] = CI_ZONE; mPos = 0;
      startEdit(CI_ZONE);
      return;
    }
    back(now);
    return;
  }
  // one city
  switch (s) {
    case CI_ZONE: startEdit(CI_ZONE); return;
    case CI_FIRST:
      if (mCity > 0) {
        char l[20], r[48];
        int z = cfg.zone[mCity];
        strcpy(l, cfg.label[mCity]); strcpy(r, cfg.rule[mCity]);
        for (int i = mCity; i > 0; i--) {
          strcpy(cfg.label[i], cfg.label[i - 1]); strcpy(cfg.rule[i], cfg.rule[i - 1]); cfg.zone[i] = cfg.zone[i - 1];
        }
        strcpy(cfg.label[0], l); strcpy(cfg.rule[0], r); cfg.zone[0] = z;
        saveCities(); readSettings();
        mCity = 0; cur = 0; settings.set("cur", 0L);
      }
      return;
    case CI_REMOVE:
      if (cfg.cities > 1) {
        for (int i = mCity; i < cfg.cities - 1; i++) {
          strcpy(cfg.label[i], cfg.label[i + 1]); strcpy(cfg.rule[i], cfg.rule[i + 1]); cfg.zone[i] = cfg.zone[i + 1];
        }
        cfg.cities--;
        saveCities(); readSettings();
        if (cur >= cfg.cities) cur = 0;
        mPage = P_CITIES; mSel[P_CITIES] = mCity < cfg.cities ? mCity : cfg.cities - 1; mPos = mSel[P_CITIES];
      }
      return;
    default: back(now); return;
  }
}

void menuLoop(JogEvent e, uint32_t now) {
  if (e != JOG_NONE) { mTouched = now; mDirty = true; }
  if (now - mTouched > 30000) { cancelEdit(); menuClose(now); return; }
  int s = mSel[mPage], n = mCount();
  if (e == JOG_UP || e == JOG_DOWN) {
    int dir = e == JOG_UP ? 1 : -1;
    if (mEditing) stepEdit(mPage == P_CITY ? CI_ZONE : s, mPage == P_CITY ? dir : dir);
    else mSel[mPage] = constrain(s - dir, 0, n - 1);   // UP: towards the top of the list
  } else if (e == JOG_CENTER) press(now);
  else if (e == JOG_HOLD) back(now);
  if (mode != M_MENU) return;

  // draw: when something changed, while the list slides, and once a second (the date and time rows)
  s = mSel[mPage];
  n = mCount();
  float dt = (now - mFrameAt) / 1000.0f;
  bool sliding = fabsf(mPos - s) > 0.01f;
  if (!mDirty && !sliding && now - mFrameAt < 1000) { delay(2); return; }
  mPos += (s - mPos) * fminf(1, dt * 14);
  if (fabsf(mPos - s) < 0.02f) mPos = s;
  mFrameAt = now;
  mDirty = false;
  const char *title = "SETTINGS";
  if (mPage == P_MAIN) mainRows();
  else if (mPage == P_CITIES) { cityRows(); title = "CITIES"; }
  else { oneCityRows(); title = cfg.name[mCity]; }
  MenuView v;
  v.title = title;
  v.rows = mRows;
  v.count = n;
  v.sel = s;
  v.pos = mPos;
  v.editing = mEditing;
  bool more = mEditing && mPart + 1 < partsOf(s);
  v.hint = more ? "UP / DOWN  CHANGE     PRESS  NEXT" : "UP / DOWN  CHANGE     PRESS  KEEP";
  uiMenu(fb, v);
  JogDeck.display.flush();
}
