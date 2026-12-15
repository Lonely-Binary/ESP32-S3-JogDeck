// Market.cpp - see Market.h
#include "Market.h"
#include <WiFi.h>
#include <HTTPClient.h>
#include <NetworkClientSecure.h>
#include <ArduinoJson.h>
#include <time.h>

static SemaphoreHandle_t lock;
static Item items[MAX_ITEMS];
static int count = 0;
static MarketStatus st;
static char currency[4] = "USD";
static char apiKey[80] = {0};
static bool logOn = true;

// requests from the sketch
static volatile bool refreshWanted = false;
static volatile bool paused = false;   // testing: as if there were no Wi-Fi
static volatile int chartItem = -1;
static volatile Range chartRange = R_DAY;
static volatile bool configChanged = false;

// timing (only the task touches these)
static uint32_t cryptoDue = 0, stockDue = 0, stockBatchDue = 0;
static int stockBatchFrom = 0;
static bool cryptoFailed = false, stockFailed = false;
static uint32_t chartRetry[MAX_ITEMS][3];

static const uint32_t CRYPTO_EVERY = 60 * 1000UL;
static const uint32_t RETRY_AFTER = 30 * 1000UL;

#define LOG(...) do { if (logOn) Serial.printf(__VA_ARGS__); } while (0)

// ── Time ──────────────────────────────────────────────────────────────────────
static int64_t nowUnix() {
  time_t t = time(nullptr);
  return t > 1700000000 ? (int64_t)t : 0;
}
// days since 1970-01-01 of a civil date (Howard Hinnant's algorithm)
static int64_t daysFromCivil(int y, int m, int d) {
  y -= m <= 2;
  int era = (y >= 0 ? y : y - 399) / 400;
  int yoe = y - era * 400;
  int doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  int doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return (int64_t)era * 146097 + doe - 719468;
}
static int yearOf(int64_t unix) {
  time_t t = (time_t)unix;
  struct tm tm;
  gmtime_r(&t, &tm);
  return tm.tm_year + 1900;
}
// The day of the month of the n-th Sunday (n = 1, 2) of a month
static int nthSunday(int y, int m, int n) {
  int64_t d1 = daysFromCivil(y, m, 1);
  int wd = (int)((d1 % 7 + 7 + 4) % 7);  // 0 = Sunday; 1970-01-01 was a Thursday
  return 1 + (7 - wd) % 7 + 7 * (n - 1);
}
// New York's offset from UTC at this moment, in seconds
static int nyOffset(int64_t unix) {
  int y = yearOf(unix);
  int64_t start = daysFromCivil(y, 3, nthSunday(y, 3, 2)) * 86400 + 7 * 3600;  // 02:00 EST
  int64_t end = daysFromCivil(y, 11, nthSunday(y, 11, 1)) * 86400 + 6 * 3600;  // 02:00 EDT
  return unix >= start && unix < end ? -4 * 3600 : -5 * 3600;
}
// The next 09:30 New York time on a weekday (holidays are not known)
static int64_t usNextOpen(int64_t now) {
  if (!now) return 0;
  for (int d = 0; d < 9; d++) {
    int64_t t = now + (int64_t)d * 86400;
    int64_t local = t + nyOffset(t);
    int64_t day = local / 86400;
    int wd = (int)((day % 7 + 7 + 4) % 7);
    if (wd == 0 || wd == 6) continue;
    int64_t openLocal = day * 86400 + 9 * 3600 + 30 * 60;
    int64_t open = openLocal - nyOffset(openLocal + 5 * 3600);
    if (open > now) return open;
  }
  return 0;
}
static bool usExchange(const char *ex) {
  return !strncmp(ex, "NASDAQ", 6) || !strncmp(ex, "NYSE", 4) || !strcmp(ex, "AMEX") || !strcmp(ex, "BATS") ||
         !strcmp(ex, "ARCA") || !strcmp(ex, "OTC");
}

// ── HTTP ──────────────────────────────────────────────────────────────────────
// GET url and parse the JSON answer through filter. code: the HTTP status.
static bool getJson(const String &url, JsonDocument &doc, JsonDocument &filter, int &code) {
  NetworkClientSecure client;
  client.useBuiltinCACertBundle();
  HTTPClient http;
  http.setTimeout(12000);
  http.setConnectTimeout(8000);
  if (!http.begin(client, url)) { code = -1; return false; }
  http.setUserAgent("JogDeck-Ticker/1.0");
  http.addHeader("Accept", "application/json");
  code = http.GET();
  bool ok = false;
  if (code > 0) {
    // the whole answer first (at most some tens of kB), then parse it. Error
    // answers are JSON too ({"code":401,...}), so they are parsed as well.
    String body = http.getString();
    DeserializationError e = deserializeJson(doc, body, DeserializationOption::Filter(filter));
    ok = !e && code == 200;
    if (e && code == 200) LOG("json: %s (%u bytes)\n", e.c_str(), (unsigned)body.length());
  }
  http.end();
  return ok;
}
// Hide the key in logged URLs
static String safe(const String &url) {
  int k = url.indexOf("apikey=");
  return k < 0 ? url : url.substring(0, k) + "apikey=***";
}

static void setUpdating(bool on) {
  xSemaphoreTake(lock, portMAX_DELAY);
  st.updating = on;
  xSemaphoreGive(lock);
}
static void setFailedFlags() {
  xSemaphoreTake(lock, portMAX_DELAY);
  st.failed = cryptoFailed || stockFailed;
  xSemaphoreGive(lock);
}
static void markOk() {
  xSemaphoreTake(lock, portMAX_DELAY);
  st.lastOk = nowUnix();
  st.version++;
  xSemaphoreGive(lock);
}

// Spread a series over CHART_PTS points
static void resample(const float *src, int n, Chart &c) {
  if (n < 2) { c.n = 0; c.failed = true; return; }
  for (int i = 0; i < CHART_PTS; i++) {
    float pos = i * (float)(n - 1) / (CHART_PTS - 1);
    int a = (int)pos;
    int b = a + 1 < n ? a + 1 : a;
    float f = pos - a;
    c.pts[i] = src[a] * (1 - f) + src[b] * f;
  }
  c.hi = c.lo = c.pts[0];
  for (int i = 0; i < CHART_PTS; i++) {
    if (c.pts[i] > c.hi) c.hi = c.pts[i];
    if (c.pts[i] < c.lo) c.lo = c.pts[i];
  }
  c.n = CHART_PTS;
  c.failed = false;
  c.at = millis();
}

// ── Crypto ────────────────────────────────────────────────────────────────────
// Two sources: Binance's public market data (data-api.binance.vision, prices in
// USDT, turned into the chosen currency) and CoinGecko. Each reaches places the
// other cannot, so Ticker uses the one that works and tries the other when it
// stops working.
static bool useBinance = true;
static bool binanceBad[MAX_ITEMS];     // no SYMBOLUSDT market on Binance
static double fxRate = 1;              // 1 USD in the chosen currency
static char fxFor[4] = "USD";
static uint32_t fxAt = 0;

// CoinGecko: one request for all coins, already in the chosen currency
static bool fetchGecko() {
  String syms;
  xSemaphoreTake(lock, portMAX_DELAY);
  for (int i = 0; i < count; i++)
    if (!items[i].stock) {
      if (syms.length()) syms += ',';
      String s = items[i].sym;
      s.toLowerCase();
      syms += s;
    }
  String cur = currency;
  xSemaphoreGive(lock);
  if (!syms.length()) return true;
  cur.toLowerCase();
  String url = "https://api.coingecko.com/api/v3/coins/markets?vs_currency=" + cur + "&symbols=" + syms +
               "&include_tokens=top&per_page=50";
  JsonDocument filter, doc;
  JsonObject f = filter[0].to<JsonObject>();
  f["id"] = true;
  f["symbol"] = true;
  f["current_price"] = true;
  f["price_change_24h"] = true;
  f["price_change_percentage_24h"] = true;
  int code;
  uint32_t t0 = millis();
  bool ok = getJson(url, doc, filter, code);
  LOG("crypto (coingecko) %d %s in %lu ms\n", code, ok ? "ok" : "FAILED", (unsigned long)(millis() - t0));
  if (!ok) return false;
  JsonArray arr = doc.as<JsonArray>();
  int64_t now = nowUnix();
  xSemaphoreTake(lock, portMAX_DELAY);
  for (int i = 0; i < count; i++) {
    Item &it = items[i];
    if (it.stock) continue;
    bool found = false;
    for (JsonObject o : arr) {
      const char *s = o["symbol"] | "";
      if (strcasecmp(s, it.sym) || o["current_price"].isNull()) continue;
      found = true;
      const char *id = o["id"] | "";
      if (strcmp(id, it.cgId)) {           // another coin, or the first time
        strlcpy(it.cgId, id, sizeof it.cgId);
        for (Chart &c : it.chart) c = Chart();
      }
      it.price = o["current_price"].as<double>();
      it.change = o["price_change_24h"] | 0.0;
      it.pct = o["price_change_percentage_24h"] | 0.0;
      it.has = true;
      it.closed = false;
      it.asOf = now;
      it.err[0] = 0;
      break;
    }
    if (!found && !it.has) strlcpy(it.err, "UNKNOWN", sizeof it.err);
  }
  xSemaphoreGive(lock);
  return true;
}

// The USD rate of the chosen currency: ECB rates from Frankfurter, or
// ExchangeRate-API's open rates. Kept for 30 minutes.
static bool fetchFx(const String &cur) {
  if (cur == "USD") { fxRate = 1; strcpy(fxFor, "USD"); return true; }
  if (cur == fxFor && fxAt && millis() - fxAt < 30 * 60000UL) return true;
  JsonDocument filter, doc;
  int code;
  filter["rates"][cur] = true;
  bool ok = getJson("https://api.frankfurter.dev/v1/latest?base=USD&symbols=" + cur, doc, filter, code) &&
            doc["rates"][cur].is<double>();
  if (!ok) ok = getJson("https://open.er-api.com/v6/latest/USD", doc, filter, code) && doc["rates"][cur].is<double>();
  LOG("fx %s %s\n", cur.c_str(), ok ? "ok" : "FAILED");
  if (!ok) return cur == fxFor && fxAt;   // an older rate is fine for a while
  fxRate = doc["rates"][cur].as<double>();
  strlcpy(fxFor, cur.c_str(), sizeof fxFor);
  fxAt = millis();
  return true;
}

// Binance: 24 hour tickers of SYMBOLUSDT. A symbol Binance does not list makes
// the whole request fail, so those are found once, one by one, and left out.
static bool binanceTickers(const String &list, JsonDocument &doc, int &code) {
  JsonDocument filter;
  JsonObject f = filter[0].to<JsonObject>();
  for (const char *k : {"symbol", "lastPrice", "priceChange", "priceChangePercent"}) f[k] = true;
  filter["code"] = true;
  return getJson("https://data-api.binance.vision/api/v3/ticker/24hr?symbols=%5B" + list + "%5D", doc, filter, code);
}
static String quoted(const char *sym) { return String("%22") + sym + "USDT%22"; }

static bool fetchBinance() {
  String list, cur;
  int idx[MAX_ITEMS], n = 0;
  xSemaphoreTake(lock, portMAX_DELAY);
  for (int i = 0; i < count; i++)
    if (!items[i].stock && !binanceBad[i]) {
      if (list.length()) list += ',';
      list += quoted(items[i].sym);
      idx[n++] = i;
    }
  cur = currency;
  xSemaphoreGive(lock);
  if (!n) return true;
  if (!fetchFx(cur)) return false;
  JsonDocument doc;
  int code;
  uint32_t t0 = millis();
  bool ok = binanceTickers(list, doc, code);
  LOG("crypto (binance) %d %s in %lu ms\n", code, ok ? "ok" : "FAILED", (unsigned long)(millis() - t0));
  if (code == 400) {                     // one of them is not listed: find which
    for (int k = 0; k < n; k++) {
      JsonDocument one;
      int c1;
      binanceTickers(quoted(items[idx[k]].sym), one, c1);
      if (c1 == 400) {
        binanceBad[idx[k]] = true;
        xSemaphoreTake(lock, portMAX_DELAY);
        strlcpy(items[idx[k]].err, "UNKNOWN", sizeof items[idx[k]].err);
        xSemaphoreGive(lock);
        LOG("crypto %s: not on binance\n", items[idx[k]].sym);
      }
    }
    cryptoDue = millis();                // again at once, without them
    return true;
  }
  if (!ok) return false;
  int64_t now = nowUnix();
  xSemaphoreTake(lock, portMAX_DELAY);
  for (JsonObject o : doc.as<JsonArray>()) {
    String s = o["symbol"] | "";
    for (int k = 0; k < n; k++) {
      Item &it = items[idx[k]];
      if (s != String(it.sym) + "USDT") continue;
      if (it.cgId[0]) {                   // its charts were from the other source
        it.cgId[0] = 0;
        for (Chart &c : it.chart) c = Chart();
      }
      it.price = atof(o["lastPrice"] | "0") * fxRate;
      it.change = atof(o["priceChange"] | "0") * fxRate;
      it.pct = atof(o["priceChangePercent"] | "0");
      it.has = true;
      it.closed = false;
      it.asOf = now;
      it.err[0] = 0;
    }
  }
  xSemaphoreGive(lock);
  return true;
}

static void fetchCrypto() {
  bool any = false;
  xSemaphoreTake(lock, portMAX_DELAY);
  for (int i = 0; i < count; i++) any |= !items[i].stock;
  xSemaphoreGive(lock);
  if (!any) { cryptoFailed = false; cryptoDue = millis() + CRYPTO_EVERY; setFailedFlags(); return; }
  setUpdating(true);
  cryptoDue = millis() + CRYPTO_EVERY;
  bool ok = useBinance ? fetchBinance() : fetchGecko();
  if (!ok) {                             // try the other source at once
    useBinance = !useBinance;
    LOG("crypto: trying %s\n", useBinance ? "binance" : "coingecko");
    ok = useBinance ? fetchBinance() : fetchGecko();
  }
  setUpdating(false);
  cryptoFailed = !ok;
  if (!ok) cryptoDue = millis() + RETRY_AFTER;
  setFailedFlags();
  if (ok) markOk();
}

// ── Stocks ────────────────────────────────────────────────────────────────────
// Twelve Data's free plan: 8 credits a minute, one per symbol per request.
static uint32_t creditAt[8];           // when each of the last 8 credits was spent
static int creditsFree() {
  int n = 0;
  for (uint32_t t : creditAt) if (!t || millis() - t > 61000) n++;
  return n;
}
// ... and so many a day (the free plan: 800). The day is counted in UTC.
static long dailyBudget = 800;
static long usedToday = 0;
static int64_t usedDay = -1;
static long todayUsed() {
  int64_t now = nowUnix();
  int64_t day = now ? now / 86400 : 0;
  if (day != usedDay) { usedDay = day; usedToday = 0; }
  return usedToday;
}
static bool dailyLeft(int n) { return todayUsed() + n <= dailyBudget; }
static void spendCredits(int n) {
  todayUsed();
  usedToday += n;
  for (uint32_t &t : creditAt)
    if (n > 0 && (!t || millis() - t > 61000)) { t = millis() | 1; n--; }
}
// How often stocks are fetched while their market is open, so a day of
// trading (6.5 hours) fits the daily budget. A tenth of the budget is kept
// for charts, and two calls a stock for the checks before and after the open.
static int stockEvery = 5;             // minutes
static int planEvery(int stocks, long budget) {
  if (stocks <= 0) return 0;
  long forQuotes = budget - budget / 10 - stocks * 2;
  if (forQuotes < stocks) forQuotes = stocks;
  long every = (stocks * 390L + forQuotes - 1) / forQuotes;   // minutes, rounded up
  long perMinute = (stocks + 7) / 8;                         // 8 credits a minute at most
  if (every < perMinute) every = perMinute;
  if (every < 1) every = 1;
  return (int)every;
}
// The words for a Twelve Data error, short enough for the screen
static const char *tdReason(int code, const String &key, bool forChart) {
  if (code == 401 || code == 403) {
    if (!key.length() || key == "demo") return forChart ? "NEEDS API KEY" : "NEED KEY";
    return "BAD KEY";
  }
  if (code == 429) return forChart ? "RATE LIMIT" : "LIMIT";
  return forChart ? "NO CHART" : "UNKNOWN";
}
static void readQuote(Item &it, JsonObject o, int64_t now) {
  if (o["status"] == "error" || o["close"].isNull()) {
    int code = o["code"] | 0;
    if (!it.has) strlcpy(it.err, tdReason(code, apiKey, false), sizeof it.err);
    LOG("stock %s: %d %s\n", it.sym, code, (const char *)(o["message"] | ""));
    return;
  }
  it.price = atof(o["close"] | "0");
  it.change = atof(o["change"] | "0");
  it.pct = atof(o["percent_change"] | "0");
  it.closed = !(o["is_market_open"] | false);
  int64_t q = o["last_quote_at"] | (int64_t)0;
  it.asOf = q ? q : (o["timestamp"] | (int64_t)0);
  const char *ex = o["exchange"] | "";
  it.nextOpen = it.closed && usExchange(ex) ? usNextOpen(now) : 0;
  it.has = true;
  it.err[0] = 0;
}

static void fetchStocks() {
  // which symbols, from where the last batch stopped (8 a minute at most)
  String syms;
  int idx[MAX_ITEMS], n = 0, stocks = 0, open = 0;
  int64_t soonest = 0;
  xSemaphoreTake(lock, portMAX_DELAY);
  for (int i = 0; i < count; i++)
    if (items[i].stock) {
      stocks++;
      if (!items[i].closed || !items[i].has) open++;
      if (items[i].nextOpen && (!soonest || items[i].nextOpen < soonest)) soonest = items[i].nextOpen;
    }
  int seen = 0;
  for (int i = 0; i < count && n < 8; i++)
    if (items[i].stock && seen++ >= stockBatchFrom) {
      if (syms.length()) syms += ',';
      syms += items[i].sym;
      idx[n++] = i;
    }
  String key = apiKey;
  xSemaphoreGive(lock);
  if (!stocks) { stockFailed = false; stockDue = millis() + 60000; return; }
  if (!key.length()) {                     // no key: say so on every stock
    xSemaphoreTake(lock, portMAX_DELAY);
    for (int i = 0; i < count; i++)
      if (items[i].stock && !items[i].has) strlcpy(items[i].err, "NO KEY", sizeof items[i].err);
    xSemaphoreGive(lock);
    stockFailed = false;
    stockDue = millis() + 60000;
    markOk();
    return;
  }
  if (!dailyLeft(n)) {                     // the day's credits are used up
    xSemaphoreTake(lock, portMAX_DELAY);
    for (int k = 0; k < n; k++)
      if (!items[idx[k]].has) strlcpy(items[idx[k]].err, "LIMIT", sizeof items[idx[k]].err);
    xSemaphoreGive(lock);
    LOG("stocks: daily budget of %ld used\n", dailyBudget);
    stockDue = millis() + 30 * 60000UL;
    return;
  }
  if (creditsFree() < n) { stockDue = millis() + 5000; return; }   // wait for credits
  spendCredits(n);
  String url = "https://api.twelvedata.com/quote?symbol=" + syms + "&apikey=" + key;
  JsonDocument filter, doc;
  for (const char *k : {"close", "change", "percent_change", "is_market_open", "last_quote_at", "timestamp",
                        "exchange", "status", "code", "message", "symbol"}) {
    filter[k] = true;           // one symbol: a flat object
    filter["*"][k] = true;      // more: one object per symbol
  }
  int code;
  setUpdating(true);
  uint32_t t0 = millis();
  bool ok = getJson(url, doc, filter, code);
  setUpdating(false);
  LOG("stocks %d %s in %lu ms (%s)\n", code, ok ? "ok" : "FAILED", (unsigned long)(millis() - t0), syms.c_str());
  JsonObject root = doc.as<JsonObject>();
  bool single = !root["status"].isNull() || !root["close"].isNull();
  int topCode = single && root["status"] == "error" ? (root["code"] | 0) : 0;
  if (!ok && code > 0 && topCode) ok = true;   // an error answer is still an answer
  if (!ok || topCode == 429) {             // no answer, or out of credits for now
    stockFailed = true;
    stockDue = millis() + (topCode == 429 ? 65000UL : RETRY_AFTER);
    setFailedFlags();
    return;
  }
  int64_t now = nowUnix();
  xSemaphoreTake(lock, portMAX_DELAY);
  for (int k = 0; k < n; k++) {
    Item &it = items[idx[k]];
    JsonObject o = single ? root : root[it.sym].as<JsonObject>();
    if (o.isNull()) continue;
    readQuote(it, o, now);
  }
  xSemaphoreGive(lock);
  stockFailed = false;
  setFailedFlags();
  markOk();

  // the next batch, or the next round
  stockBatchFrom += n;
  if (stockBatchFrom < stocks) {
    stockDue = millis() + 65000;           // the rest after a minute
    return;
  }
  stockBatchFrom = 0;
  // open now? (from the answers just read)
  open = 0;
  soonest = 0;
  bool unknownHours = false;
  xSemaphoreTake(lock, portMAX_DELAY);
  for (int i = 0; i < count; i++)
    if (items[i].stock && items[i].has) {
      if (!items[i].closed) open++;
      else if (items[i].nextOpen) { if (!soonest || items[i].nextOpen < soonest) soonest = items[i].nextOpen; }
      else unknownHours = true;
    }
  xSemaphoreGive(lock);
  uint32_t every;
  if (open) every = stockEvery * 60000UL;  // spread over the day's budget
  else if (soonest && now) {
    // closed: nothing until a minute after the next open
    int64_t wait = soonest - now + 60;
    every = wait > 60 ? (uint32_t)(wait < 4 * 86400 ? wait * 1000 : 4 * 86400000LL) : 60000;
    if (unknownHours && every > 3 * 3600000UL) every = 3 * 3600000UL;   // a market whose hours we don't know
  } else every = 3 * 3600000UL;
  LOG("stocks: %s, next in %lu min (%ld of %ld calls used today)\n", open ? "open" : "closed",
      (unsigned long)(every / 60000), todayUsed(), dailyBudget);
  stockDue = millis() + every;
}

// ── Charts ────────────────────────────────────────────────────────────────────
static uint32_t chartMaxAge(bool stock, Range r, bool closed) {
  if (stock && closed) return 12 * 3600000UL;   // nothing moves while it is closed
  if (stock) return r == R_DAY ? 30 * 60000UL : 120 * 60000UL;
  return r == R_DAY ? 10 * 60000UL : 60 * 60000UL;
}

static void chartFailed(int i, Range r, const char *sym, const char *why, uint32_t retryMs) {
  xSemaphoreTake(lock, portMAX_DELAY);
  if (i < count && !strcmp(items[i].sym, sym)) {
    Chart &c = items[i].chart[r];
    c.failed = true;
    strlcpy(c.why, why, sizeof c.why);
    chartRetry[i][r] = millis() + retryMs;
    st.version++;
  }
  xSemaphoreGive(lock);
  LOG("chart %s %d: %s\n", sym, r, why);
}

static void fetchChart(int i, Range r) {
  xSemaphoreTake(lock, portMAX_DELAY);
  if (i >= count) { xSemaphoreGive(lock); return; }
  Item it = items[i];
  String cur = currency, key = apiKey;
  bool bad = binanceBad[i];
  xSemaphoreGive(lock);
  cur.toLowerCase();
  String url;
  JsonDocument filter, doc;
  bool binance = false;
  if (it.stock) {
    if (!key.length()) { chartFailed(i, r, it.sym, "NEEDS API KEY", 60000); return; }
    if (!dailyLeft(1)) { chartFailed(i, r, it.sym, "DAILY LIMIT", 30 * 60000UL); return; }
    if (creditsFree() < 1) return;       // asked again when a credit is free
    spendCredits(1);
    static const char *iv[] = {"5min&outputsize=78", "1h&outputsize=35", "1day&outputsize=22"};
    url = String("https://api.twelvedata.com/time_series?symbol=") + it.sym + "&interval=" + iv[r] + "&apikey=" + key;
    filter["values"][0]["close"] = true;
    filter["status"] = true;
    filter["code"] = true;
  } else if (!bad && !it.cgId[0]) {      // Binance candles (whichever source gave the price)
    binance = true;
    static const char *iv[] = {"30m&limit=48", "4h&limit=42", "1d&limit=30"};
    url = String("https://data-api.binance.vision/api/v3/klines?symbol=") + it.sym + "USDT&interval=" + iv[r];
    filter[0][0] = true;                 // every value of every candle
  } else if (it.cgId[0]) {
    static const char *days[] = {"1", "7", "30"};
    url = String("https://api.coingecko.com/api/v3/coins/") + it.cgId + "/market_chart?vs_currency=" + cur + "&days=" + days[r];
    filter["prices"] = true;
  } else {
    chartFailed(i, r, it.sym, "NO CHART", 120000);
    return;
  }
  int code;
  setUpdating(true);
  uint32_t t0 = millis();
  bool ok = getJson(url, doc, filter, code);
  setUpdating(false);
  static float series[800];
  int n = 0;
  if (ok) {
    if (it.stock) {
      JsonArray v = doc["values"].as<JsonArray>();
      int total = v.size();
      for (int k = total - 1; k >= 0 && n < 800; k--) series[n++] = atof(v[k]["close"] | "0");  // oldest first
    } else if (binance) {                // [open time, open, high, low, close, ...]
      for (JsonArray k : doc.as<JsonArray>()) if (n < 800) series[n++] = atof(k[4] | "0") * fxRate;
    } else {
      for (JsonArray p : doc["prices"].as<JsonArray>()) if (n < 800) series[n++] = p[1].as<float>();
    }
  }
  LOG("chart %s %d: %d, %d points in %lu ms\n", it.sym, r, code, n, (unsigned long)(millis() - t0));
  if (n < 2) {
    int c = doc["code"] | code;
    if (it.stock) chartFailed(i, r, it.sym, tdReason(c, key, true), c == 429 ? 65000 : 120000);
    else chartFailed(i, r, it.sym, code <= 0 ? "NO CONNECTION" : "NO CHART", 60000);
    return;
  }
  xSemaphoreTake(lock, portMAX_DELAY);
  if (i < count && !strcmp(items[i].sym, it.sym)) {
    resample(series, n, items[i].chart[r]);
    items[i].chart[r].why[0] = 0;
    st.version++;
  }
  xSemaphoreGive(lock);
}

// ── The task ──────────────────────────────────────────────────────────────────
static void task(void *) {
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(100));
    if (WiFi.status() != WL_CONNECTED || paused) continue;
    uint32_t now = millis();
    if (refreshWanted) {
      refreshWanted = false;
      cryptoDue = stockDue = now;
    }
    if (configChanged) {
      configChanged = false;
      cryptoDue = stockDue = now;
      stockBatchFrom = 0;
    }
    // the countdown shown on the STALE block
    xSemaphoreTake(lock, portMAX_DELAY);
    st.retryAt = cryptoFailed ? cryptoDue : (stockFailed ? stockDue : 0);
    xSemaphoreGive(lock);
    if ((int32_t)(now - cryptoDue) >= 0) { fetchCrypto(); continue; }
    if ((int32_t)(now - stockDue) >= 0) { fetchStocks(); continue; }
    int ci = chartItem;
    Range cr = chartRange;
    if (ci >= 0 && ci < count) {
      xSemaphoreTake(lock, portMAX_DELAY);
      const Chart &c = items[ci].chart[cr];
      bool stock = items[ci].stock, has = items[ci].has, closed = items[ci].closed;
      bool need = has && (c.n == 0 || millis() - c.at > chartMaxAge(stock, cr, closed)) &&
                  (int32_t)(millis() - chartRetry[ci][cr]) >= 0;
      xSemaphoreGive(lock);
      if (need) fetchChart(ci, cr);
    }
  }
}

namespace Market {

void begin() {
  lock = xSemaphoreCreateMutex();
  xTaskCreatePinnedToCore(task, "market", 16384, nullptr, 1, nullptr, 0);
}

int planMinutes(int stocks, long budget) { return planEvery(stocks, budget); }

void configure(const char syms[][8], const bool *stock, int n, const char *cur, const char *key, long budget) {
  static Item fresh[MAX_ITEMS];
  if (n > MAX_ITEMS) n = MAX_ITEMS;
  xSemaphoreTake(lock, portMAX_DELAY);
  bool curChanged = strcmp(cur, currency) != 0;
  bool keyChanged = strcmp(key, apiKey) != 0;
  for (int i = 0; i < n; i++) {
    fresh[i] = Item();
    for (int j = 0; j < count; j++)
      if (!strcmp(items[j].sym, syms[i]) && items[j].stock == stock[i] &&
          !(curChanged && !stock[i]) && !(keyChanged && stock[i])) {
        fresh[i] = items[j];
        break;
      }
    strlcpy(fresh[i].sym, syms[i], sizeof fresh[i].sym);
    fresh[i].stock = stock[i];
  }
  for (int i = 0; i < n; i++) items[i] = fresh[i];
  count = n;
  strlcpy(currency, cur, sizeof currency);
  strlcpy(apiKey, key, sizeof apiKey);
  int stocks = 0;
  for (int i = 0; i < n; i++) stocks += stock[i];
  dailyBudget = budget;
  stockEvery = planEvery(stocks, budget);
  memset(chartRetry, 0, sizeof chartRetry);
  memset(binanceBad, 0, sizeof binanceBad);
  cryptoFailed = stockFailed = false;
  st.failed = false;
  st.version++;
  xSemaphoreGive(lock);
  configChanged = true;
}

void refreshNow() { refreshWanted = true; }

void wantChart(int i, Range r) {
  chartItem = i;
  chartRange = r;
}

int snapshot(Item *out, MarketStatus &status) {
  xSemaphoreTake(lock, portMAX_DELAY);
  int n = count;
  for (int i = 0; i < n; i++) out[i] = items[i];
  status = st;
  xSemaphoreGive(lock);
  return n;
}

void setLog(bool on) { logOn = on; }

void seed(const Item *saved, int n, int64_t when) {
  xSemaphoreTake(lock, portMAX_DELAY);
  bool any = false;
  for (int i = 0; i < count; i++) {
    if (items[i].has) continue;
    for (int j = 0; j < n; j++)
      if (!strcmp(items[i].sym, saved[j].sym) && items[i].stock == saved[j].stock && saved[j].has) {
        Item &it = items[i];
        it.has = true;
        it.err[0] = 0;
        it.price = saved[j].price;
        it.change = saved[j].change;
        it.pct = saved[j].pct;
        it.closed = saved[j].closed;
        it.asOf = saved[j].asOf;
        it.nextOpen = saved[j].nextOpen;
        any = true;
        break;
      }
  }
  if (any) {
    if (!st.lastOk) st.lastOk = when;
    st.version++;
  }
  xSemaphoreGive(lock);
}

void pause(bool on) { paused = on; }

}  // namespace Market
