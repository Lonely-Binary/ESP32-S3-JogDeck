// Net.cpp - HTTPS requests in a FreeRTOS task. Nothing here prints where you
// are: the coordinates only go into the request itself, rounded by the sketch.
#include "Net.h"

#include <HTTPClient.h>
#include <NetworkClientSecure.h>
#include <WiFi.h>

static const size_t CAP = 192 * 1024;      // a busy sky (150 planes) is about 70 KB

static TaskHandle_t task;
static volatile bool busy = false, ready = false;
static uint8_t reqJob;
static char reqText[48], reqKey[80];
static double reqLat, reqLon;
static int reqRadius;
static NetAnswer *answer;                  // in PSRAM (the plane list is about 6 KB)
static char *buf;                          // the answer's text, in PSRAM
static size_t bufLen;

// GET url into buf. Returns the HTTP status (< 0: no connection).
static int get(const char *url, NetAnswer &a, bool limits) {
  bufLen = 0;
  NetworkClientSecure client;
  client.setInsecure();                    // public, read-only APIs: no secrets go over them
  HTTPClient http;
  http.useHTTP10(true);                    // no chunks: the body comes as it is
  http.setConnectTimeout(8000);
  http.setTimeout(12000);
  http.setUserAgent("JogDeck-SkySpotter/1.0 (github.com/Lonely-Binary/ESP32-S3-JogDeck)");
  if (!http.begin(client, url)) return -1;
  static const char *keys[] = {"x-ratelimit-remaining", "x-ratelimit-reset", "retry-after"};
  http.collectHeaders(keys, 3);
  if (limits && reqKey[0]) http.addHeader("x-api-key", reqKey);
  int code = http.GET();
  if (code > 0) {
    if (http.hasHeader("x-ratelimit-remaining")) a.remaining = http.header("x-ratelimit-remaining").toInt();
    if (http.hasHeader("x-ratelimit-reset")) a.resetIn = http.header("x-ratelimit-reset").toInt();
    if (http.hasHeader("retry-after")) a.retryAfter = http.header("retry-after").toInt();
    WiFiClient *s = http.getStreamPtr();
    int want = http.getSize();             // -1 if not given
    uint32_t last = millis();
    while (bufLen < CAP - 1 && (want < 0 || (int)bufLen < want)) {
      int n = s->available();
      if (n > 0) {
        bufLen += s->read((uint8_t *)buf + bufLen, min((size_t)n, CAP - 1 - bufLen));
        last = millis();
      } else if (!s->connected()) {
        break;
      } else if (millis() - last > 12000) {
        code = -11;                        // stalled
        break;
      } else {
        delay(5);
      }
    }
    buf[bufLen] = 0;
  }
  http.end();
  return code;
}

static void urlEncode(const char *in, char *out, size_t n) {
  static const char *hex = "0123456789ABCDEF";
  size_t k = 0;
  for (; *in && k + 4 < n; in++) {
    uint8_t c = (uint8_t)*in;
    if (isalnum(c) || c == '-' || c == '.' || c == '_') out[k++] = (char)c;
    else { out[k++] = '%'; out[k++] = hex[c >> 4]; out[k++] = hex[c & 15]; }
  }
  out[k] = 0;
}

static void run() {
  NetAnswer &a = *answer;
  a.job = reqJob;
  a.ok = false;
  a.remaining = a.resetIn = a.retryAfter = -1;
  char url[200];
  switch (reqJob) {
    case JOB_PLANES:
      snprintf(url, sizeof url, "https://api.adsb.lol/v2/point/%.2f/%.2f/%d", reqLat, reqLon, reqRadius);
      a.code = get(url, a, true);
      a.ok = a.code == 200 && parsePlanes(buf, bufLen, a.planes);
      log_i("planes: HTTP %d, %u bytes, %d planes, %ld left", a.code, (unsigned)bufLen, a.ok ? a.planes.n : -1,
            a.remaining);
      break;
    case JOB_ROUTE: {
      char cs[32];
      urlEncode(reqText, cs, sizeof cs);
      snprintf(url, sizeof url, "https://api.adsbdb.com/v0/callsign/%s", cs);
      a.code = get(url, a, false);
      a.route = Route();
      strlcpy(a.route.cs, reqText, sizeof a.route.cs);
      // 404 "unknown callsign" and 400 "invalid callsign" are answers too: no route
      a.ok = (a.code == 200 || a.code == 404 || a.code == 400) && parseRoute(buf, bufLen, a.route);
      log_i("route %s: HTTP %d, known %d", reqText, a.code, a.route.known);
      break;
    }
    case JOB_PLACE: {
      char q[100];
      urlEncode(reqText, q, sizeof q);
      snprintf(url, sizeof url, "https://geocoding-api.open-meteo.com/v1/search?name=%s&count=1&format=json", q);
      a.code = get(url, a, false);
      a.ok = a.code == 200 && parseGeo(buf, bufLen, a.lat, a.lon, a.place, sizeof a.place);
      log_i("place: HTTP %d, found %d", a.code, a.ok);
      break;
    }
  }
}

static void loopTask(void *) {
  for (;;) {
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
    run();
    ready = true;
  }
}

void netBegin() {
  buf = (char *)ps_malloc(CAP);
  answer = (NetAnswer *)ps_malloc(sizeof(NetAnswer));
  new (answer) NetAnswer();
  xTaskCreatePinnedToCore(loopTask, "skynet", 12288, nullptr, 1, &task, 0);
}

bool netAsk(uint8_t job, const char *text, double lat, double lon, int radiusNm, const char *key) {
  if (busy || !buf || !answer) return false;
  reqJob = job;
  snprintf(reqText, sizeof reqText, "%s", text ? text : "");
  snprintf(reqKey, sizeof reqKey, "%s", key ? key : "");
  reqLat = lat;
  reqLon = lon;
  reqRadius = radiusNm;
  busy = true;
  ready = false;
  xTaskNotifyGive(task);
  return true;
}

bool netBusy() { return busy; }
uint8_t netCurrentJob() { return reqJob; }

bool netTake(NetAnswer &out) {
  if (!busy || !ready) return false;
  out = *answer;
  ready = false;
  busy = false;
  return true;
}
