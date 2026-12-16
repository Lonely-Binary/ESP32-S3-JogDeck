// Net.cpp - HTTPS requests and the pass search in a FreeRTOS task.
#include "Net.h"

#include <HTTPClient.h>
#include <NetworkClientSecure.h>
#include <WiFi.h>

static const size_t CAP = 160 * 1024;      // the biggest answer (expeditions, detailed) is about 60 KB

static TaskHandle_t task;
static volatile bool busy = false, ready = false;
static uint8_t reqJob;
static char reqKey[48];
static Tle *reqTle;                        // [2], in PSRAM
static Observer reqObs;
static double reqFrom;
static NetAnswer *answer;                  // in PSRAM
static char *buf;                          // the answer's text, in PSRAM
static size_t bufLen;

// GET url into buf. Returns the HTTP status (< 0: no connection).
static int get(const char *url) {
  bufLen = 0;
  buf[0] = 0;
  NetworkClientSecure client;
  client.setInsecure();                    // public, read-only data: no secrets go back
  HTTPClient http;
  http.useHTTP10(true);                    // no chunks: the body comes as it is
  http.setConnectTimeout(8000);
  http.setTimeout(15000);
  http.setUserAgent("JogDeck-SpaceNow");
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
  // the address without its query (the NASA key stays out of the log)
  char shown[96];
  snprintf(shown, sizeof shown, "%s", url);
  char *q = strchr(shown, '?');
  if (q && strstr(url, "api.nasa.gov")) *q = 0;
  log_i("GET %s -> %d, %u bytes", shown, code, (unsigned)bufLen);
  return code;
}

static bool fetch(const char *url, NetAnswer &a) {
  a.requests++;
  a.code = get(url);
  return a.code == 200;
}

static void passYield() { vTaskDelay(1); }

static void run() {
  NetAnswer &a = *answer;
  a.job = reqJob;
  a.ok = false;
  a.code = 0;
  a.requests = 0;
  switch (reqJob) {
    case JOB_ORBIT: {
      static const char *ID[2] = {"25544", "48274"};
      for (int k = 0; k < 2; k++) {
        char url[96];
        snprintf(url, sizeof url, "https://celestrak.org/NORAD/elements/gp.php?CATNR=%s&FORMAT=TLE", ID[k]);
        Tle t;
        bool ok = fetch(url, a) && tleParseText(t, buf);
        snprintf(a.tle[k], sizeof a.tle[k], "%s", ok ? buf : "");
        a.ok |= ok;
      }
      break;
    }
    case JOB_CREW:
      a.crew = Crew();
      if (fetch("https://ll.thespacedevs.com/2.3.0/astronauts/?in_space=true&mode=list&limit=30", a) &&
          parseAstronauts(buf, bufLen, a.crew)) {
        a.ok = true;
        // which station: the active expeditions (if this fails, the agency's guess stays)
        if (fetch("https://ll.thespacedevs.com/2.3.0/expeditions/?is_active=true&mode=detailed&limit=10", a))
          parseExpeditions(buf, bufLen, a.crew);
        a.code = 200;
      }
      break;
    case JOB_WEATHER:
      a.kp = KpHistory();
      a.kpOk = fetch("https://services.swpc.noaa.gov/products/noaa-planetary-k-index.json", a) &&
               parseKp3(buf, bufLen, a.kp);
      if (fetch("https://services.swpc.noaa.gov/json/planetary_k_index_1m.json", a)) parseKpNow(buf, bufLen, a.kp);
      a.flaresOk = fetch("https://services.swpc.noaa.gov/json/goes/primary/xray-flares-7-day.json", a) &&
                   parseFlares(buf, bufLen, a.flares);
      a.ok = a.kpOk || a.flaresOk;
      break;
    case JOB_ROCKS: {
      char url[128];
      snprintf(url, sizeof url, "https://api.nasa.gov/neo/rest/v1/feed/today?api_key=%s",
               reqKey[0] ? reqKey : "DEMO_KEY");
      a.ok = fetch(url, a) && parseNeo(buf, bufLen, a.rocks);
      break;
    }
    case JOB_PASSES:
      a.passFrom = reqFrom;
      for (int k = 0; k < 2; k++)
        a.passN[k] = reqTle[k].ok
                         ? findPasses(reqTle[k], reqObs, reqFrom, reqFrom + 5 * 86400.0, a.pass[k], MAX_PASSES, 10,
                                      passYield)
                         : 0;
      a.ok = true;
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
  reqTle = (Tle *)ps_malloc(2 * sizeof(Tle));
  if (!buf || !answer || !reqTle) return;
  new (answer) NetAnswer();
  new (&reqTle[0]) Tle();
  new (&reqTle[1]) Tle();
  xTaskCreatePinnedToCore(loopTask, "spacenet", 16384, nullptr, 1, &task, 0);
}

static bool start(uint8_t job) {
  reqJob = job;
  busy = true;
  ready = false;
  xTaskNotifyGive(task);
  return true;
}

bool netAsk(uint8_t job, const char *key) {
  if (busy || !buf || !answer || job == JOB_PASSES) return false;
  snprintf(reqKey, sizeof reqKey, "%s", key ? key : "");
  return start(job);
}

bool netAskPasses(const Tle &iss, const Tle &css, const Observer &o, double from) {
  if (busy || !buf || !answer) return false;
  reqTle[0] = iss;
  reqTle[1] = css;
  reqObs = o;
  reqFrom = from;
  return start(JOB_PASSES);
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
