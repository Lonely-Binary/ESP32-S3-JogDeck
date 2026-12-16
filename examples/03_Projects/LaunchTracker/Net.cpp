// Net.cpp - HTTPS requests to ll.thespacedevs.com in a FreeRTOS task.
#include "Net.h"

#include <HTTPClient.h>
#include <NetworkClientSecure.h>
#include <WiFi.h>

static const char *BASE = "https://ll.thespacedevs.com/2.3.0/launches/";
static const size_t CAP = 256 * 1024;      // the biggest answer (100 launches, list mode) is about 120 KB

static TaskHandle_t task;
static volatile bool busy = false, ready = false;
static uint8_t reqJob, reqFilter;
static int reqYear;
static char reqId[37];
static NetAnswer *answer;                  // in PSRAM: about 3 KB
static char *buf;                          // the answer's text, in PSRAM
static size_t bufLen;

// GET url into buf. Returns the HTTP status (< 0: no connection).
static int get(const char *url) {
  bufLen = 0;
  NetworkClientSecure client;
  client.setInsecure();                    // a public, read-only API: no secrets go over it
  HTTPClient http;
  http.useHTTP10(true);                    // no chunks: the body comes as it is
  http.setConnectTimeout(8000);
  http.setTimeout(15000);
  http.setUserAgent("JogDeck-LaunchTracker");
  if (!http.begin(client, url)) return -1;
  int code = http.GET();
  if (code > 0) {
    WiFiClient *s = http.getStreamPtr();
    int want = http.getSize();             // -1 if not given
    uint32_t last = millis();
    while (bufLen < CAP - 1 && (want < 0 || (int)bufLen < want)) {
      int a = s->available();
      if (a > 0) {
        size_t n = s->read((uint8_t *)buf + bufLen, min((size_t)a, CAP - 1 - bufLen));
        bufLen += n;
        last = millis();
      } else if (!s->connected()) {
        break;
      } else if (millis() - last > 15000) {
        code = -11;                        // stalled
        break;
      } else {
        delay(5);
      }
    }
    buf[bufLen] = 0;
  }
  http.end();
  log_i("GET %s -> %d, %u bytes", url, code, (unsigned)bufLen);
  return code;
}

// One request; fills code/retryIn. True on 200.
static bool fetch(const char *url, NetAnswer &a) {
  a.requests++;
  a.code = get(url);
  if (a.code == 429) a.retryIn = parseThrottle(buf, bufLen);
  return a.code == 200;
}

static void run() {
  NetAnswer &a = *answer;
  a = NetAnswer();
  a.job = reqJob;
  a.filter = reqFilter;
  char url[240];
  const char *ss = reqFilter == 1 ? "&rocket__configuration__name=Starship" : "";
  int limit = reqFilter == 2 ? 14 : MAX_LAUNCHES;   // Falcon only: room for Starships to drop out
  switch (reqJob) {
    case JOB_UPCOMING:
      snprintf(url, sizeof url, "%supcoming/?lsp__name=SpaceX&limit=%d&mode=normal%s", BASE, limit, ss);
      a.ok = fetch(url, a) && parseLaunches(buf, bufLen, a.list, reqFilter, false);
      break;
    case JOB_PAST:
      snprintf(url, sizeof url, "%sprevious/?lsp__name=SpaceX&limit=%d&mode=list%s", BASE, limit, ss);
      a.ok = fetch(url, a) && parseLaunches(buf, bufLen, a.list, reqFilter, true);
      break;
    case JOB_YEAR:
      for (int offset = 0; offset < 400; offset += 100) {
        snprintf(url, sizeof url,
                 "%sprevious/?lsp__name=SpaceX&net__gte=%d-01-01T00:00:00Z&limit=100&offset=%d&mode=list", BASE,
                 reqYear, offset);
        a.ok = fetch(url, a) && parseYear(buf, bufLen, a.year);
        if (!a.ok || a.year.seen >= a.year.total) break;
      }
      break;
    case JOB_SSCOUNT:
      snprintf(url, sizeof url, "%sprevious/?lsp__name=SpaceX&rocket__configuration__name=Starship&limit=1&mode=list",
               BASE);
      a.ok = fetch(url, a) && parseCount(buf, bufLen, a.count);
      break;
    case JOB_DETAIL:
      snprintf(url, sizeof url, "%s%s/?mode=detailed", BASE, reqId);
      a.ok = fetch(url, a) && parseDetail(buf, bufLen, a.detail);
      break;
  }
  if (a.code == 200 && !a.ok) log_w("could not read the answer (%u bytes)", (unsigned)bufLen);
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
  xTaskCreatePinnedToCore(loopTask, "launchnet", 12288, nullptr, 1, &task, 0);
}

bool netAsk(uint8_t job, uint8_t filter, int year, const char *id) {
  if (busy || !buf || !answer) return false;
  reqJob = job;
  reqFilter = filter;
  reqYear = year;
  snprintf(reqId, sizeof reqId, "%s", id ? id : "");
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
