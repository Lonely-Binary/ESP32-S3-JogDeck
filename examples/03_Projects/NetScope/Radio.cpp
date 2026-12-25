// NetScope: Wi-Fi networks and Bluetooth LE advertisers around you (see Radio.h).
#include "Radio.h"
#include "Lan.h"
#include <Arduino.h>
#include <WiFi.h>
#if ESP_ARDUINO_VERSION_MAJOR >= 4      // core 4.x has a new BLE library
#include <BLE.h>
#else
#include <BLEDevice.h>
#include <BLEScan.h>
#include <BLEAdvertisedDevice.h>
#endif

// ── Wi-Fi ───────────────────────────────────────────────────────────────────
static WNet nets[WIFI_MAX];
static int netN = 0, hiddenN = 0;
static uint32_t scans = 0, scanBegan = 0;
static bool scanWanted = false, scanRunning = false;
// following one network
static uint8_t folBssid[6];
static uint8_t folCh = 0;
static bool following = false, folRunning = false;
static int folRssi = -128;
static uint32_t folAt = 0, folNext = 0;

static uint8_t encOf(wifi_auth_mode_t a) {
  switch (a) {
    case WIFI_AUTH_OPEN: return WE_OPEN;
    case WIFI_AUTH_WEP: return WE_WEP;
    case WIFI_AUTH_WPA_PSK: return WE_WPA;
    case WIFI_AUTH_WPA3_PSK:
    case WIFI_AUTH_WPA2_WPA3_PSK:
    case WIFI_AUTH_WPA3_ENT_192: return WE_WPA3;
#ifdef WIFI_AUTH_OWE
    case WIFI_AUTH_OWE: return WE_OWE;
#endif
    default: return WE_WPA2;
  }
}
const char *wifiEncName(uint8_t e) {
  static const char *N[6] = {"OPEN", "WEP", "WPA", "WPA2", "WPA3", "OWE"};
  return e < 6 ? N[e] : "?";
}
void wifiScanStart() { scanWanted = true; }
bool wifiScanning() { return scanWanted || scanRunning; }
uint32_t wifiScans() { return scans; }
uint32_t wifiScanBegan() { return scanBegan; }
int wifiHidden() { return hiddenN; }
int wifiNets(WNet *out, int max) {
  int n = netN < max ? netN : max;
  memcpy(out, nets, n * sizeof(WNet));
  return n;
}
void wifiFollow(const uint8_t *bssid, uint8_t ch) {
  if (!following || memcmp(folBssid, bssid, 6)) { folRssi = -128; folAt = 0; }
  memcpy(folBssid, bssid, 6);
  folCh = ch;
  following = true;
}
void wifiFollowStop() { following = false; }
int wifiFollowRssi(uint32_t *age) {
  if (age) *age = folAt ? millis() - folAt : 0xFFFFFFFF;
  return folRssi;
}

static bool joinedTo(const uint8_t *bssid) {
  if (WiFi.status() != WL_CONNECTED) return false;
  uint8_t b[6];
  WiFi.BSSID(b);
  return !memcmp(b, bssid, 6);
}

static void takeScan(int n) {
  netN = hiddenN = 0;
  for (int i = 0; i < n && netN < WIFI_MAX; i++) {
    WNet &w = nets[netN];
    String s = WiFi.SSID(i);
    // the fonts are ASCII: one "?" for each other letter (a UTF-8 letter is 2 to 4 bytes)
    int k = 0;
    for (const uint8_t *p = (const uint8_t *)s.c_str(); *p && k < 32; p++) {
      if (*p >= 32 && *p < 127) w.ssid[k++] = *p;
      else if (*p >= 0xC0 || *p < 0x80) w.ssid[k++] = '?';
    }
    w.ssid[k] = 0;
    uint8_t *b = WiFi.BSSID(i);
    if (b) memcpy(w.bssid, b, 6);
    w.rssi = (int8_t)constrain(WiFi.RSSI(i), -127, 0);
    w.ch = (uint8_t)WiFi.channel(i);
    w.enc = encOf(WiFi.encryptionType(i));
    if (!w.ssid[0]) hiddenN++;
    netN++;
  }
  // strongest first
  for (int i = 1; i < netN; i++)
    for (int j = i; j > 0 && nets[j].rssi > nets[j - 1].rssi; j--) {
      WNet t = nets[j];
      nets[j] = nets[j - 1];
      nets[j - 1] = t;
    }
}

void wifiLoop() {
  uint32_t now = millis();
  int r = WiFi.scanComplete();
  if (scanRunning || folRunning) {
    lanRadioBusyAt = now;                       // the link may miss a ping now: not an outage
    if (r == WIFI_SCAN_RUNNING) return;
    if (scanRunning) {
      if (r >= 0) { takeScan(r); scans++; }
      scanRunning = false;
    } else {
      if (r > 0) {
        for (int i = 0; i < r; i++) {
          uint8_t *b = WiFi.BSSID(i);
          if (b && !memcmp(b, folBssid, 6)) { folRssi = WiFi.RSSI(i); folAt = now; break; }
        }
      }
      folRunning = false;
      folNext = now + 150;
    }
    return;
  }
  if (r == WIFI_SCAN_RUNNING) return;              // the settings page is looking
  if (scanWanted) {
    scanWanted = false;
    WiFi.scanDelete();
    // active, hidden ones too, about 120 ms a channel
    if (WiFi.scanNetworks(true, true, false, 120) == WIFI_SCAN_FAILED) return;
    scanRunning = true;
    scanBegan = now;
    lanRadioBusyAt = now;
    return;
  }
  if (following) {
    if (joinedTo(folBssid)) {                      // our own router: no scan needed
      if ((int32_t)(now - folNext) >= 0) {
        folRssi = WiFi.RSSI();
        folAt = now;
        folNext = now + 200;
      }
      return;
    }
    if ((int32_t)(now - folNext) < 0) return;
    WiFi.scanDelete();
    if (WiFi.scanNetworks(true, true, false, 110, folCh, nullptr, folBssid) == WIFI_SCAN_FAILED) {
      folNext = now + 500;
      return;
    }
    folRunning = true;
    lanRadioBusyAt = now;
  }
}

// ── Bluetooth LE ────────────────────────────────────────────────────────────
static BDev *devs = nullptr;
static int devN = 0;
static portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
static volatile bool bleInit = false, bleWanted = false, bleFast = false;

const char *bleTypeName(uint8_t t) {
  static const char *N[6] = {"HEADPHONES", "WATCH", "PHONE", "TRACKER", "BEACON", "UNKNOWN"};
  return t < 6 ? N[t] : "UNKNOWN";
}
const char *bleTrackName(uint8_t t) {
  static const char *N[6] = {"", "FIND MY", "TILE", "SMARTTAG", "CHIPOLO", "FIND HUB"};
  return t < 6 ? N[t] : "";
}

static bool has(const char *s, const char *w) {   // case-insensitive "contains"
  size_t n = strlen(w);
  for (; *s; s++)
    if (!strncasecmp(s, w, n)) return true;
  return false;
}
static int typeFromName(const char *n) {
  static const char *HEAD[] = {"bud", "pods", "headphone", "earphone", "wh-", "wf-", "jbl", "bose", "beats", "soundcore",
                               "sony", "audio", "speaker", "ear"};
  static const char *WATCH[] = {"watch", "band", "fit", "garmin", "amazfit", "polar", "whoop", "ring"};
  static const char *PHONE[] = {"iphone", "galaxy", "pixel", "phone", "ipad", "macbook", "laptop"};
  static const char *TAG[] = {"tile", "tag", "chipolo", "tracker"};
  for (const char *w : HEAD) if (has(n, w)) return BT_T_HEAD;
  for (const char *w : WATCH) if (has(n, w)) return BT_T_WATCH;
  for (const char *w : PHONE) if (has(n, w)) return BT_T_PHONE;
  for (const char *w : TAG) if (has(n, w)) return BT_T_TAG;
  if (has(n, "beacon")) return BT_T_BEACON;
  return -1;
}

// Read the advertisement (and scan answer): name, type, tracker kind
static void classify(const uint8_t *p, size_t len, char *name, uint8_t &type, uint8_t &track) {
  int byUuid = -1, byMaker = -1, byLook = -1;
  track = TR_NONE;
  name[0] = 0;
  for (size_t i = 0; i + 1 < len;) {
    uint8_t l = p[i];
    if (!l || i + 1 + l > len) break;
    uint8_t t = p[i + 1];
    const uint8_t *d = p + i + 2;
    int dl = l - 1;
    if ((t == 0x08 || t == 0x09) && (t == 0x09 || !name[0])) {
      int n = dl < 23 ? dl : 23;
      for (int k = 0; k < n; k++) name[k] = (d[k] >= 32 && d[k] < 127) ? d[k] : '?';
      name[n] = 0;
    } else if (t == 0x02 || t == 0x03 || t == 0x16) {
      for (int k = 0; k + 1 < dl; k += (t == 0x16 ? dl : 2)) {
        uint16_t u = d[k] | d[k + 1] << 8;
        if (u == 0xFEED || u == 0xFEEC) { byUuid = BT_T_TAG; track = TR_TILE; }
        else if (u == 0xFD5A) { byUuid = BT_T_TAG; track = TR_SMARTTAG; }
        else if (u == 0xFE33) { byUuid = BT_T_TAG; track = TR_CHIPOLO; }
        else if (u == 0xFEAA) {
          if (t == 0x16 && dl >= 3 && (d[2] == 0x40 || d[2] == 0x41)) { byUuid = BT_T_TAG; track = TR_GOOGLE; }
          else if (byUuid < 0) byUuid = BT_T_BEACON;
        } else if (u == 0xFE2C && byUuid < 0) byUuid = BT_T_HEAD;
        else if (u == 0x180D && byUuid < 0) byUuid = BT_T_WATCH;
        else if ((u == 0xFD6F || u == 0xFE9F) && byUuid < 0) byUuid = BT_T_PHONE;
      }
    } else if (t == 0x19 && dl >= 2) {
      uint16_t cat = (d[0] | d[1] << 8) >> 6;
      if (cat == 1 || cat == 2) byLook = BT_T_PHONE;
      else if (cat == 3 || cat == 13 || cat == 49) byLook = BT_T_WATCH;
      else if (cat == 37 || cat == 38) byLook = BT_T_HEAD;
      else if (cat == 31) byLook = BT_T_TAG;
    } else if (t == 0xFF && dl >= 4) {
      uint16_t co = d[0] | d[1] << 8;
      if (co == 0x004C) {                         // Apple: the first message type
        uint8_t at = d[2], al = d[3];
        if (at == 0x12 && al == 0x19) { byMaker = BT_T_TAG; track = TR_FINDMY; }   // away from its owner
        else if (at == 0x07) byMaker = BT_T_HEAD;
        else if (at == 0x10 || at == 0x0C || at == 0x0F || at == 0x05 || at == 0x0D) byMaker = BT_T_PHONE;
        else if (at == 0x02 && al == 0x15) byMaker = BT_T_BEACON;
      } else if (co == 0x0006) {
        byMaker = BT_T_PHONE;                     // Microsoft: a PC or phone
      }
    }
    i += 1 + l;
  }
  int byName = name[0] ? typeFromName(name) : -1;
  if (track != TR_NONE) type = BT_T_TAG;
  else if (byName >= 0) type = byName;
  else if (byLook >= 0) type = byLook;
  else if (byMaker >= 0) type = byMaker;
  else if (byUuid >= 0) type = byUuid;
  else type = BT_T_UNKNOWN;
}

static void parseAddr(const String &s, uint8_t *a) {
  for (int k = 0; k < 6; k++) a[k] = (uint8_t)strtoul(s.c_str() + k * 3, nullptr, 16);
}

static void heard(const BLEAdvertisedDevice &dev) {
  BLEAdvertisedDevice d = dev;                  // core 3.x reads it through calls that are not const
  uint8_t a[6];
  parseAddr(d.getAddress().toString(), a);
  char name[24];
  uint8_t type, track;
  classify(d.getPayload(), d.getPayloadLength(), name, type, track);
  int rssi = d.getRSSI();
  uint32_t now = millis();
  portENTER_CRITICAL(&mux);
  int at = -1;
  for (int i = 0; i < devN; i++)
    if (!memcmp(devs[i].addr, a, 6)) { at = i; break; }
  if (at < 0) {
    if (devN < BLE_MAX) at = devN++;
    else {                                      // full: the one heard least recently goes
      at = 0;
      for (int i = 1; i < devN; i++)
        if (devs[i].last < devs[at].last) at = i;
    }
    memset(&devs[at], 0, sizeof(BDev));
    memcpy(devs[at].addr, a, 6);
    devs[at].first = now;
    devs[at].avg = rssi;
    devs[at].type = BT_T_UNKNOWN;
  }
  BDev &b = devs[at];
  if (name[0]) strlcpy(b.name, name, sizeof b.name);
  if (type != BT_T_UNKNOWN || b.type == BT_T_UNKNOWN) b.type = type;
  if (track != TR_NONE) b.track = track;
  b.rssi = rssi;
  b.avg = (int8_t)((b.avg * 3 + rssi) / 4);
  b.last = now;
  portEXIT_CRITICAL(&mux);
}

// The few calls that differ between the BLE library of core 4.x and 3.x
#if ESP_ARDUINO_VERSION_MAJOR >= 4
static BLEScan scan;
static bool scanOpen() {
  if (!BLE.begin()) return false;
  scan = BLE.getScan();
  scan.onResult(heard);
  scan.setFilterDuplicates(false);               // every advertisement
  scan.setActiveScan(true);                      // ask for names
  return true;
}
static void scanClose() { scan = BLEScan(); BLE.end(false); }
static bool scanOn() { return scan.isScanning(); }
static void scanStop() { scan.stop(); }
static void scanStart(int window, int seconds) {
  scan.setInterval(100);
  scan.setWindow(window);
  scan.start(seconds * 1000);
}
#else
class Listener : public BLEAdvertisedDeviceCallbacks {
  void onResult(BLEAdvertisedDevice d) override { heard(d); }
};
static Listener listener;
static BLEScan *scan = nullptr;
static void scanDone(BLEScanResults) {}
static bool scanOpen() {
  BLEDevice::init("");
  scan = BLEDevice::getScan();
  scan->setAdvertisedDeviceCallbacks(&listener, true, false);   // every advertisement, raw
  scan->setActiveScan(true);                                     // ask for names
  return true;
}
static void scanClose() { BLEDevice::deinit(false); scan = nullptr; }
static bool scanOn() { return scan->isScanning(); }
static void scanStop() { scan->stop(); }
static void scanStart(int window, int seconds) {
  scan->setInterval(100);
  scan->setWindow(window);
  scan->start(seconds, scanDone, false);
}
#endif

// Bluetooth takes about 70 KB of the ESP32's own memory, which HTTPS also needs:
// it is switched on only while a Bluetooth tool is open, all from this one task.
static void bleTask(void *) {
  bool fastNow = false;
  uint32_t idleSince = 0;
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(200));
    if (bleWanted) {
      idleSince = 0;
      if (!bleInit) {
        if (!scanOpen()) continue;                // try again in a moment
        bleInit = true;
      }
      if (fastNow != bleFast && scanOn()) scanStop();
      if (!scanOn()) {
        fastNow = bleFast;
        // leave the radio to Wi-Fi part of the time; 8 s at a time: the library's list starts fresh each time
        scanStart(fastNow ? 90 : 60, 8);
      }
    } else if (bleInit) {
      if (!idleSince) {
        idleSince = millis();
        if (scanOn()) scanStop();
      } else if (millis() - idleSince > 1500) {
        scanClose();                              // give the memory back (it can start again later)
        bleInit = false;
      }
    }
  }
}

void bleStart(bool fast) {
  if (!devs) {
    devs = (BDev *)ps_calloc(BLE_MAX, sizeof(BDev));
    xTaskCreatePinnedToCore(bleTask, "ble", 4096, nullptr, 1, nullptr, 1);
  }
  bleFast = fast;
  bleWanted = true;
}
void bleStop() { bleWanted = false; }
bool bleOn() { return bleWanted; }
void bleForget() {
  portENTER_CRITICAL(&mux);
  devN = 0;
  portEXIT_CRITICAL(&mux);
}
int bleDevices(BDev *out, int max, uint32_t within) {
  if (!devs) return 0;
  uint32_t now = millis();
  int n = 0;
  portENTER_CRITICAL(&mux);
  for (int i = 0; i < devN && n < max; i++)
    if (now - devs[i].last <= within) out[n++] = devs[i];
  portEXIT_CRITICAL(&mux);
  for (int i = 1; i < n; i++)
    for (int j = i; j > 0 && out[j].avg > out[j - 1].avg; j--) {
      BDev t = out[j];
      out[j] = out[j - 1];
      out[j - 1] = t;
    }
  return n;
}
bool bleGet(const uint8_t *addr, BDev &d) {
  if (!devs) return false;
  bool ok = false;
  portENTER_CRITICAL(&mux);
  for (int i = 0; i < devN; i++)
    if (!memcmp(devs[i].addr, addr, 6)) { d = devs[i]; ok = true; break; }
  portEXIT_CRITICAL(&mux);
  return ok;
}
