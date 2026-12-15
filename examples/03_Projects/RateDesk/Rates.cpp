// RateDesk rates: see Rates.h
#include "Rates.h"

#include <HTTPClient.h>
#include <LittleFS.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <esp_heap_caps.h>
#include <time.h>

namespace Rates {

struct Pair {
  char base[4] = "";
  Day *days = nullptr;   // in PSRAM, RATES_MAX of them
  int count = 0;
  uint32_t ver = 1;
};
static Pair pair[RATES_PAIRS];
static int pairCount = 0;
static char quote[4] = "CNY";
static SemaphoreHandle_t lock;
static volatile bool wanted = false, working = false;
static volatile int firstPair = 0, donePairs = 0;
static volatile int result = 0;
static char error[48] = "";
static volatile uint32_t attemptAt = 0;

// ── Dates (days from civil, H. Hinnant) ─────────────────────────────────────
static int32_t civil(int y, int m, int d) {          // days since 1970-01-01
  y -= m <= 2;
  int32_t era = (y >= 0 ? y : y - 399) / 400;
  int32_t yoe = y - era * 400;
  int32_t doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  int32_t doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + doe - 719468;
}
static const int32_t EPOCH = 10592;                  // 1999-01-01
uint16_t dayOf(int y, int m, int d) { return (uint16_t)(civil(y, m, d) - EPOCH); }
void dateOf(uint16_t day, int &y, int &m, int &d) {
  int32_t z = day + EPOCH + 719468;
  int32_t era = (z >= 0 ? z : z - 146096) / 146097;
  int32_t doe = z - era * 146097;
  int32_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  int32_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  int32_t mp = (5 * doy + 2) / 153;
  d = doy - (153 * mp + 2) / 5 + 1;
  m = mp < 10 ? mp + 3 : mp - 9;
  y = yoe + era * 400 + (m <= 2);
}
int weekday(uint16_t day) { return (int)((day + EPOCH + 4) % 7); }   // 1970-01-01 was a Thursday

// ── Flash ───────────────────────────────────────────────────────────────────
static String path(const Pair &p) { return String("/ratedesk/") + p.base + quote + ".bin"; }
static const uint32_t MAGIC = 0x52443031;           // "RD01"

// LittleFS is started by the sketch (settings.files()), on the "ffat" partition
static bool mount() { return LittleFS.totalBytes() > 0; }

static void load(Pair &p) {
  p.count = 0;
  if (!mount()) return;
  File f = LittleFS.open(path(p), "r");
  if (!f) return;
  uint32_t m = 0, n = 0;
  f.read((uint8_t *)&m, 4);
  f.read((uint8_t *)&n, 4);
  if (m == MAGIC && n <= RATES_MAX && f.read((uint8_t *)p.days, n * sizeof(Day)) == n * sizeof(Day)) p.count = n;
  f.close();
  Serial.printf("rates: %d days of %s/%s in flash\n", p.count, p.base, quote);
}

static void save(const Pair &p) {
  if (!mount()) return;
  if (!LittleFS.exists("/ratedesk")) LittleFS.mkdir("/ratedesk");
  File f = LittleFS.open(path(p), "w");
  if (!f) return;
  uint32_t m = MAGIC, n = p.count;
  f.write((uint8_t *)&m, 4);
  f.write((uint8_t *)&n, 4);
  f.write((uint8_t *)p.days, n * sizeof(Day));
  f.close();
}

// ── Fetching ────────────────────────────────────────────────────────────────
class BufStream : public Stream {          // HTTPClient writes the body here (chunks undone)
 public:
  char *buf;
  size_t len = 0, cap;
  BufStream(char *b, size_t c) : buf(b), cap(c) {}
  size_t write(uint8_t c) override { if (len + 1 < cap) { buf[len++] = c; return 1; } return 0; }
  size_t write(const uint8_t *p, size_t n) override {
    size_t k = n < cap - 1 - len ? n : cap - 1 - len;
    memcpy(buf + len, p, k);
    len += k;
    return k;
  }
  int available() override { return 0; }
  int read() override { return -1; }
  int peek() override { return -1; }
  void flush() override {}
};

static bool get(const String &url, BufStream &out) {
  WiFiClientSecure tls;
  tls.setInsecure();                        // public data, nothing secret is sent
  HTTPClient http;
  http.setTimeout(15000);
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  if (!http.begin(tls, url)) { snprintf(error, sizeof error, "bad address"); return false; }
  int code = http.GET();
  if (code != 200) {
    snprintf(error, sizeof error, code < 0 ? "no answer (%d)" : "server said %d", code);
    http.end();
    return false;
  }
  out.len = 0;
  http.writeToStream(&out);
  out.buf[out.len] = 0;
  http.end();
  return out.len > 0;
}

// {"amount":1.0,"base":"AUD",...,"rates":{"2016-12-01":{"CNY":5.0894},...}}
// Adds the days into pair i if it is still base/q (sorted, replacing the same
// day). Returns how many new days, -1 for an odd answer.
static int parse(const char *s, int i, const char *b, const char *q) {
  const char *p = strstr(s, "\"rates\"");
  if (!p) return -1;
  int got = 0;
  char key[8];
  snprintf(key, sizeof key, "\"%s\":", q);
  static Day *tmp = (Day *)heap_caps_malloc(RATES_MAX * sizeof(Day), MALLOC_CAP_SPIRAM);
  if (!tmp) return -1;
  int n = 0;
  while ((p = strchr(p, '"')) && n < RATES_MAX) {
    int y, m, d;
    if (sscanf(p, "\"%4d-%2d-%2d\"", &y, &m, &d) != 3) { p++; continue; }
    const char *v = strstr(p, key);
    const char *end = strchr(p, '}');
    if (!v || !end || v > end) { p++; continue; }
    tmp[n].day = dayOf(y, m, d);
    tmp[n].rate = strtof(v + strlen(key), nullptr);
    if (tmp[n].rate > 0) n++;
    p = end + 1;
  }
  // merge (both are oldest first)
  xSemaphoreTake(lock, portMAX_DELAY);
  Pair &P = pair[i];
  if (i >= pairCount || strcmp(P.base, b) || strcmp(quote, q)) {   // the pairs changed meanwhile
    xSemaphoreGive(lock);
    return 0;
  }
  for (int k = 0; k < n; k++) {
    Day nd = tmp[k];
    if (P.count && nd.day <= P.days[P.count - 1].day) {
      for (int j = P.count - 1; j >= 0 && P.days[j].day >= nd.day; j--)
        if (P.days[j].day == nd.day) { P.days[j].rate = nd.rate; break; }
      continue;
    }
    if (P.count == RATES_MAX) { memmove(P.days, P.days + 1, (RATES_MAX - 1) * sizeof(Day)); P.count--; }
    P.days[P.count++] = nd;
    got++;
  }
  // keep about ten years
  if (P.count) {
    int drop = 0;
    while (drop < P.count && P.days[P.count - 1].day - P.days[drop].day > RATES_KEEP_DAYS) drop++;
    if (drop) { memmove(P.days, P.days + drop, (P.count - drop) * sizeof(Day)); P.count -= drop; }
  }
  if (n) P.ver++;
  if (got) save(P);
  int total = P.count;
  xSemaphoreGive(lock);
  if (n) Serial.printf("rates: %s/%s %d new days, %d in all\n", b, q, got, total);
  return n ? got : -1;
}

// One pair: true if it worked
static bool fetchPair(int i) {
  static char *buf = nullptr;
  const size_t CAP = 256 * 1024;
  if (!buf) buf = (char *)heap_caps_malloc(CAP, MALLOC_CAP_SPIRAM);
  if (!buf) { snprintf(error, sizeof error, "out of memory"); return false; }
  BufStream out(buf, CAP);
  char b[4], q[4];
  xSemaphoreTake(lock, portMAX_DELAY);
  if (i >= pairCount) { xSemaphoreGive(lock); return true; }
  memcpy(b, pair[i].base, 4);
  memcpy(q, quote, 4);
  int have = pair[i].count;
  uint16_t last = have ? pair[i].days[have - 1].day : 0;
  xSemaphoreGive(lock);
  uint16_t from;
  if (have) from = last;              // from the last day we have (it may have been corrected)
  else {
    // the first time: ask for the newest date, then ten years before it
    String url = String("https://api.frankfurter.dev/v1/latest?base=") + b + "&symbols=" + q;
    if (!get(url, out)) return false;
    const char *d = strstr(buf, "\"date\":\"");
    int y, m, dd;
    if (!d || sscanf(d + 8, "%4d-%2d-%2d", &y, &m, &dd) != 3) { snprintf(error, sizeof error, "odd answer"); return false; }
    from = dayOf(y - 10, m, dd > 28 ? 28 : dd) - 7;
  }
  int y, m, d;
  dateOf(from, y, m, d);
  char url[128];
  snprintf(url, sizeof url, "https://api.frankfurter.dev/v1/%04d-%02d-%02d..?base=%s&symbols=%s", y, m, d, b, q);
  uint32_t t0 = millis();
  if (!get(url, out)) return false;
  Serial.printf("rates: %s/%s %u bytes in %lu ms\n", b, q, (unsigned)out.len, (unsigned long)(millis() - t0));
  if (parse(buf, i, b, q) < 0) { snprintf(error, sizeof error, "odd answer"); return false; }
  return true;
}

static void task(void *) {
  for (;;) {
    if (wanted && WiFi.status() == WL_CONNECTED) {
      wanted = false;
      working = true;
      attemptAt = millis();
      donePairs = 0;
      int n = pairCount, first = firstPair < n ? firstPair : 0, ok = 0;
      error[0] = 0;
      for (int k = 0; k < n; k++) {
        int i = (first + k) % n;
        if (fetchPair(i)) ok++;
        else Serial.printf("rates: %s failed, %s\n", pair[i].base, error);
        donePairs = k + 1;
      }
      result = ok ? 1 : -1;
      working = false;
    }
    vTaskDelay(pdMS_TO_TICKS(100));
  }
}

void begin() {
  lock = xSemaphoreCreateMutex();
  for (auto &p : pair) {
    p.days = (Day *)heap_caps_malloc(RATES_MAX * sizeof(Day), MALLOC_CAP_SPIRAM);
    if (!p.days) p.days = (Day *)malloc(RATES_MAX * sizeof(Day));
  }
  // Priority 0, like the idle task: HTTPClient waits for slow data in a busy
  // loop, and above idle it would starve it (the task watchdog resets JogDeck).
  xTaskCreatePinnedToCore(task, "rates", 12288, nullptr, 0, nullptr, 0);
}

void configure(const char *q, const char (*bases)[4], int n) {
  if (n > RATES_PAIRS) n = RATES_PAIRS;
  xSemaphoreTake(lock, portMAX_DELAY);
  bool sameQuote = !strcmp(q, quote);
  strlcpy(quote, q, sizeof quote);
  // Every slot keeps its own buffer; the slots are only put in a new order.
  // A pair already loaded keeps its days, the others load from flash.
  Pair old[RATES_PAIRS];
  for (int i = 0; i < RATES_PAIRS; i++) old[i] = pair[i];
  bool used[RATES_PAIRS] = {}, kept[RATES_PAIRS] = {};
  int from[RATES_PAIRS];
  for (int i = 0; i < n; i++) {
    from[i] = -1;
    for (int j = 0; j < pairCount && sameQuote; j++)
      if (!used[j] && !strcmp(old[j].base, bases[i])) { from[i] = j; used[j] = kept[i] = true; break; }
  }
  for (int i = 0; i < n; i++)
    if (from[i] < 0)
      for (int j = 0; j < RATES_PAIRS; j++) if (!used[j]) { from[i] = j; used[j] = true; break; }
  int k = n;
  for (int j = 0; j < RATES_PAIRS; j++) if (!used[j]) { pair[k] = old[j]; pair[k].base[0] = 0; pair[k].count = 0; k++; }
  for (int i = 0; i < n; i++) {
    pair[i] = old[from[i]];
    pair[i].ver++;
    if (!kept[i]) { strlcpy(pair[i].base, bases[i], 4); load(pair[i]); }
  }
  pairCount = n;
  xSemaphoreGive(lock);
}

int pairs() { return pairCount; }
void update(int first) { firstPair = first; wanted = true; }
bool busy() { return wanted || working; }
int fetchedPairs() { return donePairs; }
uint32_t version(int i) { return i < pairCount ? pair[i].ver : 0; }
int lastResult() { return result; }
const char *lastError() { return error; }
uint32_t lastAttemptMs() { return attemptAt; }

int copy(int i, Day *out, int max, uint32_t *v) {
  xSemaphoreTake(lock, portMAX_DELAY);
  int n = 0;
  if (i < pairCount) {
    n = pair[i].count < max ? pair[i].count : max;
    memcpy(out, pair[i].days + (pair[i].count - n), n * sizeof(Day));
  }
  if (v) *v = version(i);
  xSemaphoreGive(lock);
  return n;
}

void fakeDay(int i, float rate) {
  xSemaphoreTake(lock, portMAX_DELAY);
  if (i < pairCount && pair[i].count < RATES_MAX) {
    Pair &P = pair[i];
    uint16_t next = P.count ? P.days[P.count - 1].day + 1 : dayOf(2026, 1, 1);
    while (weekday(next) == 0 || weekday(next) == 6) next++;
    P.days[P.count++] = {next, rate};
    P.ver++;
  }
  xSemaphoreGive(lock);
}

}  // namespace Rates
