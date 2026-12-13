// net.cpp - Open-Meteo forecast and geocoding, in a background task.
#include "net.h"
#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <time.h>

static QueueHandle_t jobs, results;
static volatile bool busy = false, failNext = false;

struct Job { int8_t city; Place place; };

// ── Names: the fonts have ASCII only ─────────────────────────────────────────
// Upper case, accents dropped ("Zürich" -> "ZURICH"), at most n-1 characters.
static void screenName(const char *in, char *out, size_t n) {
  // Latin-1 letters U+00C0..U+00FF without their accents
  static const char *plain = "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYTsaaaaaaaceeeeiiiidnooooo/ouuuuyty";
  size_t o = 0;
  for (const uint8_t *s = (const uint8_t *)in; *s && o + 1 < n;) {
    uint32_t cp = *s++;
    if (cp >= 0xC0) {                       // UTF-8: read the rest of it
      int more = cp >= 0xF0 ? 3 : cp >= 0xE0 ? 2 : 1;
      cp &= 0x3F >> more;
      while (more-- && (*s & 0xC0) == 0x80) cp = (cp << 6) | (*s++ & 0x3F);
    }
    char c;
    if (cp < 0x80) c = (char)cp;
    else if (cp >= 0xC0 && cp <= 0xFF) c = plain[cp - 0xC0];
    else if (cp == 0x2019 || cp == 0x2018) c = '\'';
    else continue;
    if (c >= 'a' && c <= 'z') c -= 32;
    out[o++] = c;
  }
  out[o] = 0;
}

static String urlEncode(const String &s) {
  String o;
  for (uint8_t c : s) {
    if (isalnum(c) || c == '-' || c == '.' || c == '_') o += (char)c;
    else if (c == ' ') o += "%20";
    else { char b[4]; snprintf(b, sizeof b, "%%%02X", c); o += b; }
  }
  return o;
}

static bool getJson(const String &url, JsonDocument &doc, char *err, size_t errLen) {
  WiFiClient client;
  HTTPClient http;
  http.useHTTP10(true);                     // no chunks: parse straight from the stream
  http.setTimeout(8000);
  http.setConnectTimeout(6000);
  if (!http.begin(client, url)) { strlcpy(err, "NO CONNECTION", errLen); return false; }
  int code = http.GET();
  if (code != 200) {
    log_w("GET %s -> %d", url.c_str(), code);
    snprintf(err, errLen, code < 0 ? "SERVER NOT REACHED" : "SERVER ERROR %d", code);
    http.end();
    return false;
  }
  DeserializationError e = deserializeJson(doc, http.getStream());
  http.end();
  if (e) { log_w("JSON: %s", e.c_str()); strlcpy(err, "BAD ANSWER", errLen); return false; }
  return true;
}

// "Melbourne, AU" or "Springfield, Illinois": a name, and optionally which one
static bool lookUp(Place &p, char *err, size_t errLen) {
  String q = p.query, want;
  int comma = q.indexOf(',');
  if (comma >= 0) { want = q.substring(comma + 1); want.trim(); q = q.substring(0, comma); }
  q.trim();
  if (!q.length()) { strlcpy(err, "NO CITY SET", errLen); return false; }
  JsonDocument doc;
  String url = "http://geocoding-api.open-meteo.com/v1/search?count=10&language=en&format=json&name=" + urlEncode(q);
  if (!getJson(url, doc, err, errLen)) return false;
  JsonArray res = doc["results"].as<JsonArray>();
  if (res.isNull() || res.size() == 0) { strlcpy(err, "CITY NOT FOUND", errLen); return false; }
  JsonObject pick = res[0];
  if (want.length()) {
    for (JsonObject r : res) {
      String cc = r["country_code"] | "", a1 = r["admin1"] | "", co = r["country"] | "";
      if (cc.equalsIgnoreCase(want) || a1.equalsIgnoreCase(want) || co.equalsIgnoreCase(want) ||
          (want.length() >= 3 && (a1.substring(0, want.length()).equalsIgnoreCase(want) ||
                                  co.substring(0, want.length()).equalsIgnoreCase(want)))) {
        pick = r;
        break;
      }
    }
  }
  p.lat = pick["latitude"] | 0.0f;
  p.lon = pick["longitude"] | 0.0f;
  screenName(pick["name"] | p.query, p.name, 17);   // 16 characters fit the screen
  p.known = true;
  log_i("%s -> %s %.3f %.3f", p.query, p.name, p.lat, p.lon);
  return true;
}

static bool forecast(const Place &p, Weather &w, char *err, size_t errLen) {
  char url[512];
  snprintf(url, sizeof url,
           "http://api.open-meteo.com/v1/forecast?latitude=%.4f&longitude=%.4f"
           "&current=temperature_2m,apparent_temperature,relative_humidity_2m,is_day,weather_code,"
           "wind_speed_10m,wind_direction_10m"
           "&hourly=temperature_2m,precipitation_probability"
           "&daily=weather_code,temperature_2m_max,temperature_2m_min,precipitation_probability_max,"
           "sunrise,sunset,uv_index_max"
           "&timezone=auto&forecast_days=7&forecast_hours=24&timeformat=unixtime",
           p.lat, p.lon);
  JsonDocument doc;
  if (!getJson(url, doc, err, errLen)) return false;
  JsonObject cur = doc["current"], hr = doc["hourly"], dy = doc["daily"];
  if (cur.isNull() || hr.isNull() || dy.isNull()) { strlcpy(err, "BAD ANSWER", errLen); return false; }

  w.utcOffset = doc["utc_offset_seconds"] | 0;
  w.temp = cur["temperature_2m"] | 0.0f;
  w.feels = cur["apparent_temperature"] | w.temp;
  w.humidity = cur["relative_humidity_2m"] | 0;
  w.day = (cur["is_day"] | 1) != 0;
  w.code = cur["weather_code"] | 0;
  w.cond = uiCondOf(w.code);
  w.wind = cur["wind_speed_10m"] | 0.0f;
  w.windDir = cur["wind_direction_10m"] | 0;

  JsonArray ht = hr["time"], tt = hr["temperature_2m"], pp = hr["precipitation_probability"];
  int n = tt.size();
  for (int i = 0; i < 24; i++) {
    int k = i < n ? i : n - 1;
    w.hT[i] = k >= 0 ? (float)(tt[k] | 0.0f) : 0;
    w.hP[i] = k >= 0 ? (uint8_t)(pp[k] | 0) : 0;
  }
  uint32_t h0 = ht[0] | 0;
  w.startHour = ((h0 + w.utcOffset) / 3600) % 24;

  JsonArray dt = dy["time"];
  for (int i = 0; i < 7; i++) {
    uint32_t t = dt[i] | 0;
    w.days[i].wday = (((int64_t)t + w.utcOffset) / 86400 + 4) % 7;    // 1 Jan 1970 was a Thursday
    w.days[i].hi = dy["temperature_2m_max"][i] | 0.0f;
    w.days[i].lo = dy["temperature_2m_min"][i] | 0.0f;
    w.days[i].cond = uiCondOf(dy["weather_code"][i] | 0);
    w.days[i].pop = dy["precipitation_probability_max"][i] | 0;
  }
  auto minutes = [&](uint32_t t) -> int16_t { return t ? (int16_t)((((int64_t)t + w.utcOffset) % 86400) / 60) : -1; };
  w.sunrise = minutes(dy["sunrise"][0] | 0);
  w.sunset = minutes(dy["sunset"][0] | 0);
  w.uv = dy["uv_index_max"][0] | 0.0f;

  time_t now = time(nullptr);
  if (now < 1700000000) now = cur["time"] | 0;    // the clock is not set yet
  w.fetchedAt = now;
  w.updated = (int16_t)((((int64_t)now + w.utcOffset) % 86400) / 60);
  w.valid = true;
  return true;
}

static void task(void *) {
  Job job;
  for (;;) {
    if (xQueueReceive(jobs, &job, portMAX_DELAY) != pdTRUE) continue;
    static NetResult r;
    r = NetResult();
    r.city = job.city;
    r.place = job.place;
    uint32_t t0 = millis();
    if (failNext) {
      failNext = false;
      strlcpy(r.error, "SERVER NOT REACHED", sizeof r.error);
    } else if (WiFi.status() != WL_CONNECTED) {
      strlcpy(r.error, "NO WI-FI", sizeof r.error);
    } else if (!r.place.known && !(r.placeFound = lookUp(r.place, r.error, sizeof r.error))) {
      // r.error says why
    } else {
      r.ok = forecast(r.place, r.wx, r.error, sizeof r.error);
    }
    log_i("city %d: %s in %lu ms", r.city, r.ok ? "ok" : r.error, (unsigned long)(millis() - t0));
    xQueueOverwrite(results, &r);
    busy = false;
  }
}

void netBegin() {
  jobs = xQueueCreate(1, sizeof(Job));
  results = xQueueCreate(1, sizeof(NetResult));
  xTaskCreatePinnedToCore(task, "weather", 12288, nullptr, 1, nullptr, 0);
}

bool netRequest(int8_t city, const Place &place) {
  if (busy) return false;
  Job j{city, place};
  busy = true;
  if (xQueueSend(jobs, &j, 0) != pdTRUE) { busy = false; return false; }
  return true;
}

bool netBusy() { return busy; }
bool netResult(NetResult &out) { return xQueueReceive(results, &out, 0) == pdTRUE; }
void netFailNext() { failNext = true; }
