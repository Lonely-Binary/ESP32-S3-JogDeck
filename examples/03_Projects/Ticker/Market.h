// Market.h - fetches prices in the background, so the ticker never stops.
//
//   Crypto: Binance's public market data (data-api.binance.vision), or
//           CoinGecko when Binance can't be reached. No key. One request for
//           every coin, each minute. Charts on request.
//   Stocks: Twelve Data, with your own free key (twelvedata.com). The free
//           plan allows 800 credits a day and 8 a minute, one credit per
//           symbol. Stocks are fetched as often as the daily budget allows
//           over a trading day, and not at all while the market is closed
//           (once just after it opens again).
//
// Everything runs in its own task on core 0. The sketch takes a copy with
// snapshot() whenever it likes.
#pragma once
#include <Arduino.h>
#include "Model.h"

struct MarketStatus {
  bool     updating = false;     // a request is going on now
  bool     failed = false;       // the last request of some kind failed
  int64_t  lastOk = 0;           // unix seconds of the last good update
  uint32_t retryAt = 0;          // millis() of the next try, after a failure
  uint32_t version = 0;          // goes up whenever prices change
};

namespace Market {
  void begin();
  // A new watchlist ("BTC|crypto" lines already split), currency and key.
  // Items whose symbol stays keep their prices.
  // budget: stock data calls a day (Twelve Data's free plan: 800)
  void configure(const char syms[][8], const bool *stock, int count, const char *currency, const char *apiKey,
                 long budget);
  // Minutes between stock updates while the market is open, for this many
  // stocks and this budget (0 with no stocks)
  int planMinutes(int stocks, long budget);
  void refreshNow();
  // Ask for the chart of item i over range r (fetched if missing or old)
  void wantChart(int i, Range r);
  // Copy the items and the status. Returns how many items.
  int snapshot(Item *out, MarketStatus &status);
  // Network log lines, for the serial port
  void setLog(bool on);
  // Prices saved before (no Wi-Fi now): items with the same code and no price
  // yet take them, shown as of `when` (unix seconds)
  void seed(const Item *saved, int n, int64_t when);
  // Testing: act as if there were no Wi-Fi
  void pause(bool on);
}
