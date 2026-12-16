// See Link.h and PROTOCOL.md
#include "Link.h"

#include <ESPmDNS.h>
#include <Preferences.h>
#include <WiFi.h>
#include <esp_random.h>
#include <mdns.h>

#include "Crypto.h"

static WiFiServer server(LINK_PORT);
static bool serverOn = false, mdnsOn = false;
static LinkHandler handler;
static char devName[33] = "JogDeck", devVersion[12] = "", devId[13] = "";

// ── the pairing, kept in flash ──
static Preferences prefs;
static bool paired = false;
static uint8_t key[32];
static char helperId[17] = "", macName[24] = "";
static bool accepting = false;

static void loadPairing() {
  prefs.begin("macdeck-link", true);
  paired = prefs.getBytes("k", key, 32) == 32;
  prefs.getString("hid", helperId, sizeof helperId);
  prefs.getString("hname", macName, sizeof macName);
  prefs.end();
  if (!paired) helperId[0] = macName[0] = 0;
}
static void savePairing() {
  prefs.begin("macdeck-link", false);
  prefs.putBytes("k", key, 32);
  prefs.putString("hid", helperId);
  prefs.putString("hname", macName);
  prefs.end();
}

// ── one connection ──
struct Conn {
  WiFiClient c;
  bool used = false;
  bool authed = false;
  char line[1600];
  size_t len = 0;
  bool overflow = false;
  char dnonce[33] = "";
  uint8_t sk[32];
  uint32_t seqIn = 0, seqOut = 0;
  uint32_t openedAt = 0, heardAt = 0;
  // pairing
  bool pairing = false, pressed = false, gotH = false;
  uint8_t pk[32];                        // K while pairing
  char code[5] = "";
  char hid[17] = "", hname[24] = "";
  uint32_t closeAt = 0;                  // close a little later (after "paired")
};
static Conn session, pending;
static uint32_t lastHeard = 0;
static int commandNo = 0;
static LinkPair pairResult = PAIR_NONE;
static uint32_t pairResultAt = 0;

static void closeConn(Conn &k) {
  if (k.used) k.c.stop();
  k.used = k.authed = k.pairing = k.pressed = k.gotH = false;
  k.len = 0; k.overflow = false; k.closeAt = 0;
  k.code[0] = 0;
  memset(k.pk, 0, 32);
}

static void sendPlain(Conn &k, JsonDocument &doc) {
  String s;
  serializeJson(doc, s);
  s += '\n';
  k.c.write((const uint8_t *)s.c_str(), s.length());
}

static void tagOf(const uint8_t *sk, char dir, uint32_t seq, const char *json, size_t len, char out[33]) {
  HmacSha256 m;
  m.begin(sk, 32);
  char head[16];
  snprintf(head, sizeof head, "%c|%lu|", dir, (unsigned long)seq);
  m.add(head);
  m.add(json, len);
  uint8_t mac[32];
  m.end(mac);
  toHex(mac, 16, out);
}

static void sendSigned(Conn &k, JsonDocument &doc) {
  String s;
  serializeJson(doc, s);
  k.seqOut++;
  char tag[33];
  tagOf(k.sk, 'D', k.seqOut, s.c_str(), s.length(), tag);
  char head[48];
  snprintf(head, sizeof head, "%lu %s ", (unsigned long)k.seqOut, tag);
  String line = String(head) + s + "\n";
  k.c.write((const uint8_t *)line.c_str(), line.length());
}

static void sendError(Conn &k, const char *e) {
  JsonDocument d;
  d["t"] = "error";
  d["e"] = e;
  sendPlain(k, d);
  k.closeAt = millis() + 200;
}

static void randomHex(char *out, size_t bytes) {
  uint8_t b[32];
  esp_fill_random(b, bytes);
  toHex(b, bytes, out);
}

static void hello(Conn &k) {
  randomHex(k.dnonce, 16);
  JsonDocument d;
  d["t"] = "hello";
  d["v"] = 1;
  d["id"] = devId;
  d["name"] = devName;
  d["nonce"] = k.dnonce;
  d["paired"] = paired ? 1 : 0;
  d["pairing"] = linkAccepting() ? 1 : 0;
  sendPlain(k, d);
}

static void updateTxt() {
  if (!mdnsOn) return;
  mdns_service_txt_item_set("_macdeck", "_tcp", "name", devName);
  mdns_service_txt_item_set("_macdeck", "_tcp", "paired", paired ? "1" : "0");
  mdns_service_txt_item_set("_macdeck", "_tcp", "pairing", linkAccepting() ? "1" : "0");
}

// ── messages before authentication ──
static void plainMessage(Conn &k, JsonDocument &d) {
  const char *t = d["t"] | "";
  if (!strcmp(t, "auth")) {
    const char *hid = d["hid"] | "", *hn = d["nonce"] | "", *mac = d["mac"] | "";
    if (!paired) { sendError(k, "unpaired"); return; }
    uint8_t want[32], got[32];
    char msg[128];
    snprintf(msg, sizeof msg, "auth|%s|%s|%s", k.dnonce, hn, hid);
    hmacSha256(key, 32, msg, want);
    if (strcmp(hid, helperId) || strlen(hn) != 32 || !fromHex(mac, got, 32) || !sameBytes(want, got, 32)) {
      sendError(k, "auth");
      return;
    }
    snprintf(msg, sizeof msg, "session|%s|%s", k.dnonce, hn);
    hmacSha256(key, 32, msg, k.sk);
    k.authed = true;
    k.seqIn = k.seqOut = 0;
    k.heardAt = millis();
    if (session.used) closeConn(session);   // a new connection replaces the old one
    session = k;
    k.used = false;                          // the session owns the socket now
    k.len = 0;
    lastHeard = millis();
    JsonDocument w;
    w["t"] = "welcome";
    w["name"] = devName;
    w["ver"] = devVersion;
    sendSigned(session, w);
    Serial.printf("MacDeck: %s connected\n", macName);
  } else if (!strcmp(t, "pair")) {
    if (!linkAccepting() || k.pairing) { sendError(k, "locked"); return; }
    uint8_t hpub[32], secret[32], dpub[32], z[32];
    if (!fromHex(d["pub"] | "", hpub, 32)) { sendError(k, "bad"); return; }
    strlcpy(k.hid, d["hid"] | "", sizeof k.hid);
    strlcpy(k.hname, d["hname"] | "MAC", sizeof k.hname);
    esp_fill_random(secret, 32);
    x25519Public(dpub, secret);
    x25519(z, secret, hpub);
    memset(secret, 0, 32);
    uint8_t zero[32] = {0};
    if (sameBytes(z, zero, 32) || strlen(k.hid) != 16) { sendError(k, "bad"); return; }
    char dh[65], hh[65], msg[200];
    toHex(dpub, 32, dh);
    toHex(hpub, 32, hh);
    snprintf(msg, sizeof msg, "macdeck-key|%s|%s", dh, hh);
    hmacSha256(z, 32, msg, k.pk);
    uint8_t c[32];
    snprintf(msg, sizeof msg, "macdeck-code|%s|%s", dh, hh);
    hmacSha256(z, 32, msg, c);
    memset(z, 0, 32);
    uint32_t code = ((uint32_t)c[0] << 24 | (uint32_t)c[1] << 16 | (uint32_t)c[2] << 8 | c[3]) % 10000;
    snprintf(k.code, sizeof k.code, "%04u", (unsigned)code);
    k.pairing = true;
    k.openedAt = millis();
    JsonDocument r;
    r["t"] = "pairkey";
    r["pub"] = dh;
    sendPlain(k, r);
    Serial.printf("MacDeck: pairing with %s, code %s\n", k.hname, k.code);
  } else if (!strcmp(t, "pairok") && k.pairing) {
    uint8_t want[32], got[32];
    char msg[64];
    snprintf(msg, sizeof msg, "confirm-H|%s", k.dnonce);
    hmacSha256(k.pk, 32, msg, want);
    if (!fromHex(d["mac"] | "", got, 32) || !sameBytes(want, got, 32)) { sendError(k, "bad"); pairResult = PAIR_FAILED; pairResultAt = millis(); return; }
    k.gotH = true;
  } else if (!strcmp(t, "paircancel")) {
    if (k.pairing) { pairResult = PAIR_FAILED; pairResultAt = millis(); }
    closeConn(k);
  }
}

static void finishPairing(Conn &k) {
  if (!k.pairing || !k.pressed || !k.gotH) return;
  memcpy(key, k.pk, 32);
  strlcpy(helperId, k.hid, sizeof helperId);
  strlcpy(macName, k.hname, sizeof macName);
  paired = true;
  savePairing();
  accepting = false;
  if (session.used) closeConn(session);     // the old Mac's session, if any
  JsonDocument d;
  d["t"] = "paired";
  sendPlain(k, d);
  k.pairing = false;
  k.closeAt = millis() + 300;
  pairResult = PAIR_DONE;
  pairResultAt = millis();
  updateTxt();
  Serial.printf("MacDeck: paired with %s\n", macName);
}

// ── signed messages ──
static bool signedMessage(Conn &k, char *line) {
  char *sp1 = strchr(line, ' ');
  if (!sp1) return false;
  *sp1 = 0;
  char *sp2 = strchr(sp1 + 1, ' ');
  if (!sp2) return false;
  *sp2 = 0;
  uint32_t seq = strtoul(line, nullptr, 10);
  const char *tag = sp1 + 1, *json = sp2 + 1;
  if (seq != k.seqIn + 1 || strlen(tag) != 32) return false;
  char want[33];
  tagOf(k.sk, 'H', seq, json, strlen(json), want);
  uint8_t a[16], b[16];
  if (!fromHex(tag, a, 16) || !fromHex(want, b, 16) || !sameBytes(a, b, 16)) return false;
  k.seqIn = seq;
  JsonDocument d;
  if (deserializeJson(d, json)) return true;   // signed but not JSON: ignore it
  k.heardAt = lastHeard = millis();
  if (handler) handler(d);
  return true;
}

static void readLines(Conn &k, bool isSession) {
  while (k.used && k.c.available()) {
    char ch = (char)k.c.read();
    if (ch == '\r') continue;
    if (ch != '\n') {
      if (k.len + 1 < sizeof k.line) k.line[k.len++] = ch; else k.overflow = true;
      continue;
    }
    k.line[k.len] = 0;
    size_t n = k.len;
    k.len = 0;
    if (k.overflow) { k.overflow = false; continue; }
    if (!n) continue;
    if (isSession) {
      if (!signedMessage(k, k.line)) { Serial.println("MacDeck: bad line, closing"); closeConn(k); return; }
    } else {
      if (k.line[0] != '{') { closeConn(k); return; }
      JsonDocument d;
      if (deserializeJson(d, k.line)) continue;
      plainMessage(k, d);
      if (!k.used) return;   // became the session (or closed)
    }
  }
}

// ── public ──
void linkBegin(const char *name, const char *version, LinkHandler h) {
  handler = h;
  strlcpy(devName, name, sizeof devName);
  strlcpy(devVersion, version, sizeof devVersion);
  uint8_t mac[6];
  WiFi.macAddress(mac);
  toHex(mac, 6, devId);
  loadPairing();
}

void linkSetName(const char *name) {
  if (!strcmp(name, devName)) return;
  strlcpy(devName, name, sizeof devName);
  updateTxt();
}

void linkLoop() {
  if (WiFi.status() != WL_CONNECTED) {
    if (session.used) closeConn(session);
    if (pending.used) closeConn(pending);
    return;
  }
  if (!serverOn) { server.begin(); server.setNoDelay(true); serverOn = true; }
  if (!mdnsOn) {
    // The settings library starts mDNS (jogdeck.local) once online; add our service to it
    if (MDNS.addService("macdeck", "tcp", LINK_PORT)) {
      char inst[24];
      snprintf(inst, sizeof inst, "JogDeck-%s", devId + 8);
      mdns_service_instance_name_set("_macdeck", "_tcp", inst);
      mdns_service_txt_item_set("_macdeck", "_tcp", "id", devId);
      mdns_service_txt_item_set("_macdeck", "_tcp", "ver", devVersion);
      mdnsOn = true;
      updateTxt();
    }
  }
  uint32_t now = millis();
  WiFiClient c = server.accept();
  if (c) {
    if (pending.used && pending.pairing) {   // busy pairing: one at a time
      c.stop();
    } else {
      if (pending.used) closeConn(pending);
      pending.c = c;
      pending.used = true;
      pending.openedAt = pending.heardAt = now;
      pending.c.setNoDelay(true);
      hello(pending);
    }
  }
  if (pending.used) {
    readLines(pending, false);
    now = millis();                          // the reads above may have stamped later times
    if (pending.used) {
      if (pending.pairing) finishPairing(pending);
      uint32_t limit = pending.pairing ? 120000 : 10000;
      if (pending.closeAt && (int32_t)(now - pending.closeAt) >= 0) closeConn(pending);
      else if (!pending.closeAt && now - pending.openedAt > limit) {
        if (pending.pairing) { pairResult = PAIR_FAILED; pairResultAt = now; }
        closeConn(pending);
      } else if (!pending.c.connected()) {
        if (pending.pairing) { pairResult = PAIR_FAILED; pairResultAt = now; }
        closeConn(pending);
      }
    }
  }
  if (session.used) {
    readLines(session, true);
    now = millis();
    if (session.used && (!session.c.connected() || now - session.heardAt > 15000)) {
      Serial.println("MacDeck: the Mac went quiet");
      closeConn(session);
    }
  }
  if (pairResult != PAIR_NONE && now - pairResultAt > 4000) pairResult = PAIR_NONE;
}

bool linkPaired() { return paired; }
const char *linkMacName() { return macName; }
bool linkConnected() { return session.used && session.authed; }
uint32_t linkLastHeard() { return lastHeard; }

void linkAccept(bool on) {
  accepting = on;
  if (!on && pending.used && pending.pairing) closeConn(pending);
  updateTxt();
}
bool linkAccepting() { return accepting || !paired; }

LinkPair linkPairState() {
  if (pending.used && pending.pairing) return PAIR_CODE;
  return pairResult;
}
const char *linkCode() { return pending.code; }
bool linkPairPressed() { return pending.pressed; }
void linkPairConfirm() {
  if (!pending.used || !pending.pairing || pending.pressed) return;
  pending.pressed = true;
  uint8_t mac[32];
  char msg[64], hex[65];
  snprintf(msg, sizeof msg, "confirm-D|%s", pending.dnonce);
  hmacSha256(pending.pk, 32, msg, mac);
  toHex(mac, 32, hex);
  JsonDocument d;
  d["t"] = "pairok";
  d["mac"] = hex;
  sendPlain(pending, d);
}
void linkPairCancel() {
  if (pending.used && pending.pairing) {
    JsonDocument d;
    d["t"] = "paircancel";
    sendPlain(pending, d);
    closeConn(pending);
  }
}
void linkForget() {
  prefs.begin("macdeck-link", false);
  prefs.clear();
  prefs.end();
  paired = false;
  memset(key, 0, 32);
  helperId[0] = macName[0] = 0;
  if (session.used) closeConn(session);
  updateTxt();
}

bool linkSend(const char *action, int on) {
  if (!linkConnected()) return false;
  JsonDocument d;
  d["t"] = "do";
  d["n"] = ++commandNo;
  d["a"] = action;
  if (on >= 0) d["on"] = on;
  sendSigned(session, d);
  return true;
}
int linkLastCommand() { return commandNo; }
