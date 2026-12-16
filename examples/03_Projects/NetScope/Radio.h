// NetScope: the air around you. Wi-Fi networks (2.4 GHz only: the ESP32-S3 has
// no 5 GHz radio) and Bluetooth LE advertisers. Listening only: nothing is sent
// to other devices except the normal scan requests every phone makes.
#pragma once
#include <stdint.h>

// ── Wi-Fi ───────────────────────────────────────────────────────────────────
enum WEnc : uint8_t { WE_OPEN, WE_WEP, WE_WPA, WE_WPA2, WE_WPA3, WE_OWE };
struct WNet {
  char ssid[33];        // "" = hidden
  uint8_t bssid[6];
  int8_t rssi;
  uint8_t ch;
  uint8_t enc;          // WEnc
};
static const int WIFI_MAX = 64;

void wifiLoop();                                  // every loop: takes finished scans
void wifiScanStart();                             // all channels (about 2 to 4 s)
bool wifiScanning();
uint32_t wifiScans();                             // finished scans so far
uint32_t wifiScanBegan();                         // millis() the running/last scan started
int wifiNets(WNet *out, int max);                 // the last scan, strongest first
int wifiHidden();                                 // hidden networks in the last scan
// Follow one network (SIGNAL HUNT, details): its channel only, again and again.
// The network JogDeck is joined to is read without scanning.
void wifiFollow(const uint8_t *bssid, uint8_t ch);
void wifiFollowStop();
int wifiFollowRssi(uint32_t *age = nullptr);      // -128 = not heard yet
const char *wifiEncName(uint8_t enc);

// ── Bluetooth LE ────────────────────────────────────────────────────────────
enum BType : uint8_t { BT_T_HEAD, BT_T_WATCH, BT_T_PHONE, BT_T_TAG, BT_T_BEACON, BT_T_UNKNOWN };
// What kind of tracker an advertiser is (TRACKER CHECK): only separated ones count.
enum BTrack : uint8_t { TR_NONE, TR_FINDMY, TR_TILE, TR_SMARTTAG, TR_CHIPOLO, TR_GOOGLE };
struct BDev {
  uint8_t addr[6];
  char name[24];
  uint8_t type;         // BType
  uint8_t track;        // BTrack
  int8_t rssi;          // last
  int8_t avg;           // smoothed
  uint32_t first, last; // millis()
};
static const int BLE_MAX = 160;

void bleStart(bool fast);          // listen (fast: more of the time, for FIND IT)
void bleStop();
bool bleOn();
int bleDevices(BDev *out, int max, uint32_t withinMs);    // heard in the last withinMs, strongest first
void bleForget();                  // start a fresh list
bool bleGet(const uint8_t *addr, BDev &d);
const char *bleTypeName(uint8_t t);
const char *bleTrackName(uint8_t t);
