// Debug.h - test Ticker from a computer over the USB serial port (115200).
//
// Type a command and Enter:
//   u  d  c  h   push UP, DOWN, press in, press and hold
//   U  D         keep pushing UP / DOWN (repeats) until you type it again
//   shot         send the screen: "SHOT 284 76" + 43168 bytes RGB565 + "END"
//   info         screen, items, frame time, free heap and PSRAM
//   log          network log on / off
//   net          which price servers can be reached from here (DNS, TCP, TLS)
//   off / on     act as if the Wi-Fi were gone / back (prices stop / go on)
//   night        night light now / by the clock again
// None of this changes anything when nothing is typed.
#pragma once

static JogEvent dbgQueued = JOG_NONE;
static bool dbgRepeat[2];             // up, down
static uint32_t dbgRepeatAt = 0;
static uint32_t dbgFrameUs = 0, dbgFrames = 0, dbgFrameMax = 0;
static bool dbgLog = true;

static void dbgShot() {
  Serial.printf("SHOT %d %d\n", SW, SH);
  Serial.write((const uint8_t *)fb, SW * SH * 2);
  Serial.print("\nEND\n");
}

static void dbgInfo() {
  Serial.printf("up %lus light %d%% night %d mode %d start %d/%d ", (unsigned long)(millis() / 1000), lightNow,
                isNight(), v.mode, v.startStep, v.startFailed);
  Serial.printf("screen %d sel %d range %d scroll %.0f online %d updating %d failed %d retry %d frame %lu us (max %lu)"
                " heap %u psram %u\n",
                v.screen, v.sel, v.range, v.scroll, v.online, v.updating, v.failed, v.retryIn,
                (unsigned long)(dbgFrames ? dbgFrameUs / dbgFrames : 0), (unsigned long)dbgFrameMax,
                (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getFreePsram());
  for (int i = 0; i < count; i++) {
    const Item &it = items[i];
    Serial.printf("  %-7s %s has %d price %.6g chg %.6g pct %.3f closed %d err '%s' charts %d/%d/%d\n", it.sym,
                  it.stock ? "stock " : "crypto", it.has, it.price, it.change, it.pct, it.closed, it.err,
                  it.chart[0].n, it.chart[1].n, it.chart[2].n);
  }
  dbgFrameUs = dbgFrames = dbgFrameMax = 0;
}

#include <NetworkClientSecure.h>
static void dbgNet() {
  static const char *hosts[] = {"api.coingecko.com", "api.twelvedata.com", "api.exchange.coinbase.com",
                                "api.kraken.com", "data-api.binance.vision", "api.binance.com", "www.okx.com",
                                "api.gateio.ws", "api.huobi.pro", "api.bitget.com", "api.mexc.com",
                                "api.frankfurter.dev", "open.er-api.com", "api.open-meteo.com"};
  for (const char *h : hosts) {
    IPAddress ip;
    uint32_t t0 = millis();
    bool dns = WiFi.hostByName(h, ip);
    uint32_t t1 = millis();
    NetworkClientSecure c;
    c.useBuiltinCACertBundle();
    bool tls = dns && c.connect(h, 443, 6000);
    char err[100] = "";
    if (dns && !tls) c.lastError(err, sizeof err);
    Serial.printf("net %-28s dns %d %s %lums  tls %d %lums %s\n", h, dns, ip.toString().c_str(),
                  (unsigned long)(t1 - t0), tls, (unsigned long)(millis() - t1), err);
    c.stop();
  }
}

static void dbgCommand(const String &c) {
  if (c == "u") dbgQueued = JOG_UP;
  else if (c == "d") dbgQueued = JOG_DOWN;
  else if (c == "c") dbgQueued = JOG_CENTER;
  else if (c == "h") dbgQueued = JOG_HOLD;
  else if (c == "U") dbgRepeat[0] = !dbgRepeat[0];
  else if (c == "D") dbgRepeat[1] = !dbgRepeat[1];
  else if (c == "shot") { dbgShot(); return; }
  else if (c == "info") dbgInfo();
  else if (c == "net") dbgNet();
  else if (c == "log") { dbgLog = !dbgLog; Market::setLog(dbgLog); }
  else if (c == "off") { simOffline = true; Market::pause(true); }
  else if (c == "on") { simOffline = false; Market::pause(false); }
  else if (c == "night") forceNight = !forceNight;
  else return;
  Serial.printf("ok %s\n", c.c_str());
}

static void dbgPoll() {
  static String line;
  while (Serial.available()) {
    char ch = Serial.read();
    if (ch == '\n' || ch == '\r') {
      if (line.length()) dbgCommand(line);
      line = "";
    } else if (line.length() < 16) {
      line += ch;
    }
  }
}

// The event typed on the serial port, if any
static JogEvent dbgEvent() {
  JogEvent e = dbgQueued;
  dbgQueued = JOG_NONE;
  if (e == JOG_NONE && (dbgRepeat[0] || dbgRepeat[1]) && millis() - dbgRepeatAt > 120) {
    dbgRepeatAt = millis();
    e = dbgRepeat[0] ? JOG_UP : JOG_DOWN;
  }
  return e;
}

static void dbgFrame(uint32_t us) {
  dbgFrameUs += us;
  dbgFrames++;
  if (us > dbgFrameMax) dbgFrameMax = us;
}
