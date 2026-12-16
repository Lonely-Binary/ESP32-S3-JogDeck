// NetScope: your own network (see Lan.h).
#include "Lan.h"
#include <Arduino.h>
#include <WiFi.h>
#include <NetworkClientSecure.h>
#include "esp_netif.h"
#include "esp_netif_net_stack.h"
#include "lwip/etharp.h"
#include "lwip/tcpip.h"
#include "lwip/sockets.h"
#include "lwip/netdb.h"
#include "lwip/inet_chksum.h"
#include "lwip/prot/icmp.h"
#include "lwip/prot/ip4.h"
#include "Oui.h"

static SemaphoreHandle_t lock;
struct Hold {
  Hold() { xSemaphoreTake(lock, portMAX_DELAY); }
  ~Hold() { xSemaphoreGive(lock); }
};

// ── Vendor ──────────────────────────────────────────────────────────────────
const char *lanVendor(const uint8_t *mac) {
  if (mac[0] & 0x02) return "PRIVATE";          // a randomised (locally administered) address
  uint32_t key = ((uint32_t)mac[0] << 16) | ((uint32_t)mac[1] << 8) | mac[2];
  int lo = 0, hi = OUI_COUNT - 1;
  while (lo <= hi) {
    int mid = (lo + hi) / 2;
    uint32_t k = OUI_TABLE[mid] >> 8;
    if (k == key) return OUI_NAMES[OUI_TABLE[mid] & 0xFF];
    if (k < key) lo = mid + 1;
    else hi = mid - 1;
  }
  return "UNKNOWN";
}

// A name to an IPv4 address (lwIP's own call: safe from any task)
static bool resolve(const char *host, uint32_t &ipNet) {
  ip4_addr_t a;
  if (ip4addr_aton(host, &a)) { ipNet = a.addr; return true; }
  struct addrinfo hints = {}, *res = nullptr;
  hints.ai_family = AF_INET;
  hints.ai_socktype = SOCK_STREAM;
  if (lwip_getaddrinfo(host, nullptr, &hints, &res) != 0 || !res) return false;
  ipNet = ((struct sockaddr_in *)res->ai_addr)->sin_addr.s_addr;
  lwip_freeaddrinfo(res);
  return ipNet != 0;
}
static bool online() { return WiFi.status() == WL_CONNECTED && (uint32_t)WiFi.localIP() != 0; }
static uint32_t hostOrder(IPAddress a) { return ntohl((uint32_t)a); }

// ── WHO'S ON ────────────────────────────────────────────────────────────────
static LanHost *work = nullptr, *last = nullptr;    // in PSRAM
static int workN = 0, lastN = 0;
static volatile bool sweepWanted = false, sweeping = false;
static volatile int progress = 0;
static volatile uint32_t sweepsDone = 0;
// names found before, by address (devices that answered once keep their name)
struct Named { uint8_t mac[6]; char name[32]; };
static Named *names = nullptr;
static int nameN = 0;

void lanSweep() { if (!sweeping) sweepWanted = true; }
bool lanSweeping() { return sweeping || sweepWanted; }
int lanProgress() { return progress; }
uint32_t lanSweeps() { return sweepsDone; }
int lanHosts(LanHost *out, int max, bool running) {
  Hold h;
  const LanHost *src = running ? work : last;
  int n = running ? workN : lastN;
  if (n > max) n = max;
  memcpy(out, src, n * sizeof(LanHost));
  return n;
}
static const char *nameOf(const uint8_t *mac) {
  for (int i = 0; i < nameN; i++)
    if (!memcmp(names[i].mac, mac, 6)) return names[i].name;
  return nullptr;
}
static void keepName(const uint8_t *mac, const char *name) {
  if (!name[0]) return;
  for (int i = 0; i < nameN; i++)
    if (!memcmp(names[i].mac, mac, 6)) { strlcpy(names[i].name, name, 32); return; }
  if (nameN >= LAN_MAX) memmove(names, names + 1, (--nameN) * sizeof(Named));
  memcpy(names[nameN].mac, mac, 6);
  strlcpy(names[nameN].name, name, 32);
  nameN++;
}
static void addHost(uint32_t ipNet, const uint8_t *mac, bool self, bool gw) {
  Hold h;
  for (int i = 0; i < workN; i++)
    if (work[i].ip == ipNet) return;
  if (workN >= LAN_MAX) return;
  LanHost &d = work[workN++];
  memset(&d, 0, sizeof d);
  d.ip = ipNet;
  memcpy(d.mac, mac, 6);
  d.self = self;
  d.gateway = gw;
  const char *n = nameOf(mac);
  if (n) strlcpy(d.name, n, sizeof d.name);
}

// ARP: ask every address of the subnet (at most the /24 we are in) who has it.
// lwIP keeps only 10 answers, so ask a few at a time and read them at once.
static void arpSweep() {
  struct netif *nif = (struct netif *)esp_netif_get_netif_impl(WiFi.STA.netif());
  if (!nif) return;
  uint32_t me = hostOrder(WiFi.localIP()), mask = hostOrder(WiFi.subnetMask()), gw = hostOrder(WiFi.gatewayIP());
  if (mask < 0xFFFFFF00) mask = 0xFFFFFF00;          // a bigger network: only our /24
  uint32_t net = me & mask, count = (~mask) - 1;      // .1 .. .254 on a /24
  uint8_t myMac[6];
  WiFi.macAddress(myMac);
  addHost(htonl(me), myMac, true, false);
  const int BATCH = 6;
  for (uint32_t first = 1; first <= count && online(); first += BATCH) {
    uint32_t n = first + BATCH - 1 <= count ? BATCH : count - first + 1;
    for (uint32_t k = 0; k < n; k++) {
      uint32_t h = net + first + k;
      if (h == me) continue;
      ip4_addr_t a;
      a.addr = htonl(h);
      LOCK_TCPIP_CORE();
      etharp_request(nif, &a);
      UNLOCK_TCPIP_CORE();
    }
    vTaskDelay(pdMS_TO_TICKS(260));
    for (uint32_t k = 0; k < n; k++) {
      uint32_t h = net + first + k;
      if (h == me) continue;
      ip4_addr_t a;
      a.addr = htonl(h);
      struct eth_addr *eth = nullptr;
      const ip4_addr_t *ipr = nullptr;
      uint8_t mac[6];
      bool got = false;
      LOCK_TCPIP_CORE();
      if (etharp_find_addr(nif, &a, &eth, &ipr) >= 0 && eth) { memcpy(mac, eth->addr, 6); got = true; }
      UNLOCK_TCPIP_CORE();
      if (got) addHost(htonl(h), mac, false, h == gw);
    }
    progress = (int)(first + n - 1) * 90 / count;
  }
}

// Names: ask each device for its name at once (mDNS reverse lookup to port 5353,
// NetBIOS node status to port 137), then take the answers for 1.5 s.
static int putName(uint8_t *p, const char *name) {   // "a.b.c" -> labels
  int n = 0;
  while (*name) {
    const char *dot = strchr(name, '.');
    int len = dot ? dot - name : strlen(name);
    p[n++] = len;
    memcpy(p + n, name, len);
    n += len;
    name += len + (dot ? 1 : 0);
  }
  p[n++] = 0;
  return n;
}
static int readName(const uint8_t *msg, int len, int at, char *out, int outN) {   // a DNS name; returns the end
  int o = 0, end = -1, jumps = 0;
  out[0] = 0;
  while (at < len) {
    uint8_t l = msg[at];
    if (l == 0) { at++; break; }
    if ((l & 0xC0) == 0xC0) {
      if (at + 1 >= len || ++jumps > 8) return -1;
      if (end < 0) end = at + 2;
      at = ((l & 0x3F) << 8) | msg[at + 1];
      continue;
    }
    at++;
    if (at + l > len) return -1;
    if (o && o < outN - 1) out[o++] = '.';
    for (int i = 0; i < l && o < outN - 1; i++) out[o++] = msg[at + i];
    out[o] = 0;
    at += l;
  }
  return end >= 0 ? end : at;
}
static void cleanName(char *s) {
  char *dot = strstr(s, ".local");
  if (dot) *dot = 0;
  for (char *p = s; *p; p++)
    if ((uint8_t)*p < 32 || (uint8_t)*p > 126) *p = '?';
  // trailing spaces (NetBIOS pads with them)
  for (int n = strlen(s); n && s[n - 1] == ' '; n--) s[n - 1] = 0;
}
static void lookUpNames() {
  int md = socket(AF_INET, SOCK_DGRAM, 0), nb = socket(AF_INET, SOCK_DGRAM, 0);
  if (md < 0 || nb < 0) { if (md >= 0) close(md); if (nb >= 0) close(nb); return; }
  LanHost hosts[LAN_MAX];
  int n = lanHosts(hosts, LAN_MAX, true);
  for (int i = 0; i < n; i++) {
    if (hosts[i].self || hosts[i].name[0]) continue;
    uint8_t q[80];
    memset(q, 0, 12);
    q[5] = 1;                                         // one question
    uint32_t h = ntohl(hosts[i].ip);
    char rev[40];
    snprintf(rev, sizeof rev, "%lu.%lu.%lu.%lu.in-addr.arpa", (unsigned long)(h & 255), (unsigned long)((h >> 8) & 255),
             (unsigned long)((h >> 16) & 255), (unsigned long)(h >> 24));
    int k = 12 + putName(q + 12, rev);
    q[k++] = 0; q[k++] = 12;                          // PTR
    q[k++] = 0x80; q[k++] = 1;                        // IN, answer by unicast
    sockaddr_in to = {};
    to.sin_family = AF_INET;
    to.sin_addr.s_addr = hosts[i].ip;
    to.sin_port = htons(5353);
    sendto(md, q, k, 0, (sockaddr *)&to, sizeof to);
    // NetBIOS node status: name "*" encoded
    uint8_t s[50];
    memset(s, 0, sizeof s);
    s[0] = 0x4E; s[1] = 0x53; s[5] = 1;
    s[12] = 32;
    s[13] = 'C'; s[14] = 'K';
    for (int j = 15; j < 45; j++) s[j] = 'A';
    s[45] = 0;
    s[46] = 0; s[47] = 0x21;                          // NBSTAT
    s[48] = 0; s[49] = 1;
    to.sin_port = htons(137);
    sendto(nb, s, 50, 0, (sockaddr *)&to, sizeof to);
    vTaskDelay(pdMS_TO_TICKS(8));                     // gently
  }
  uint32_t t0 = millis();
  uint8_t buf[600];
  while (millis() - t0 < 1500) {
    fd_set fds;
    FD_ZERO(&fds);
    FD_SET(md, &fds);
    FD_SET(nb, &fds);
    timeval tv = {0, 100000};
    if (select((md > nb ? md : nb) + 1, &fds, nullptr, nullptr, &tv) <= 0) continue;
    for (int sock : {md, nb}) {
      if (!FD_ISSET(sock, &fds)) continue;
      sockaddr_in from;
      socklen_t fl = sizeof from;
      int len = recvfrom(sock, buf, sizeof buf, 0, (sockaddr *)&from, &fl);
      if (len < 12) continue;
      char name[64] = "";
      if (sock == md) {
        int qd = buf[4] << 8 | buf[5], an = buf[6] << 8 | buf[7];
        if (!an) continue;
        char tmp[80];
        int at = 12;
        for (int i = 0; i < qd && at > 0; i++) { at = readName(buf, len, at, tmp, sizeof tmp); at += 4; }
        if (at <= 0) continue;
        at = readName(buf, len, at, tmp, sizeof tmp);      // the answer's own name
        if (at <= 0 || at + 10 > len) continue;
        int type = buf[at] << 8 | buf[at + 1];
        if (type != 12) continue;
        if (readName(buf, len, at + 10, name, sizeof name) <= 0) continue;
      } else {
        if (len < 57) continue;
        int nn = buf[56];
        for (int i = 0; i < nn && 57 + i * 18 + 18 <= len; i++) {
          const uint8_t *e = buf + 57 + i * 18;
          bool group = e[16] & 0x80;
          if (e[15] == 0x00 && !group) { memcpy(name, e, 15); name[15] = 0; break; }
        }
      }
      cleanName(name);
      if (!name[0]) continue;
      Hold h;
      for (int i = 0; i < workN; i++)
        if (work[i].ip == from.sin_addr.s_addr && !work[i].name[0]) {
          strlcpy(work[i].name, name, sizeof work[i].name);
          keepName(work[i].mac, work[i].name);
        }
    }
    progress = 90 + (millis() - t0) * 10 / 1500;
  }
  close(md);
  close(nb);
}

// ── PORT CHECK ──────────────────────────────────────────────────────────────
const uint16_t LAN_PORT_LIST[LAN_PORTS] = {23, 21, 22, 80, 443, 445, 554, 3389, 5900, 8080};
static volatile uint32_t portIp = 0;
static volatile bool portsWanted = false, portsBusy = false, portsStop = false;
static uint8_t portState[LAN_PORTS];

bool lanPortCheck(uint32_t ip) {
  uint32_t me = hostOrder(WiFi.localIP()), mask = hostOrder(WiFi.subnetMask());
  uint32_t h = ntohl(ip);
  if (!online() || (h & mask) != (me & mask) || h == me) return false;    // only our own subnet
  memset(portState, 0, sizeof portState);
  portIp = ip;
  portsStop = false;
  portsWanted = true;
  return true;
}
bool lanPortsBusy() { return portsWanted || portsBusy; }
void lanPortStates(uint8_t *out) { memcpy(out, portState, LAN_PORTS); }
void lanPortStop() { portsStop = true; }

static uint8_t tryPort(uint32_t ip, uint16_t port) {
  int s = socket(AF_INET, SOCK_STREAM, 0);
  if (s < 0) return 2;
  fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) | O_NONBLOCK);
  sockaddr_in to = {};
  to.sin_family = AF_INET;
  to.sin_addr.s_addr = ip;
  to.sin_port = htons(port);
  uint8_t st = 2;
  int r = connect(s, (sockaddr *)&to, sizeof to);
  if (r == 0) st = 1;
  else if (errno == EINPROGRESS) {
    fd_set w;
    FD_ZERO(&w);
    FD_SET(s, &w);
    timeval tv = {1, 200000};
    if (select(s + 1, nullptr, &w, nullptr, &tv) > 0) {
      int err = 0;
      socklen_t el = sizeof err;
      getsockopt(s, SOL_SOCKET, SO_ERROR, &err, &el);
      st = err == 0 ? 1 : 2;
    }
  }
  close(s);
  return st;
}
static void portCheck() {
  for (int i = 0; i < LAN_PORTS && !portsStop; i++) {
    portState[i] = tryPort(portIp, LAN_PORT_LIST[i]);
    vTaskDelay(pdMS_TO_TICKS(150));                  // one port at a time, gently
  }
}

static void workTask(void *) {
  for (;;) {
    if (portsWanted) {
      portsWanted = false;
      portsBusy = true;
      portCheck();
      portsBusy = false;
    }
    if (sweepWanted && online()) {
      sweepWanted = false;
      sweeping = true;
      progress = 0;
      { Hold h; workN = 0; }
      arpSweep();
      if (online()) lookUpNames();
      {
        Hold h;
        memcpy(last, work, workN * sizeof(LanHost));
        lastN = workN;
      }
      progress = 100;
      sweeping = false;
      sweepsDone = sweepsDone + 1;
    } else if (sweepWanted && !online()) {
      sweepWanted = false;
    }
    vTaskDelay(pdMS_TO_TICKS(50));
  }
}

// ── Pings ───────────────────────────────────────────────────────────────────
static int icmp = -1;
static uint16_t pingSeq = 0;
static int ping(uint32_t ip, int timeoutMs) {        // ms, or -1
  if (icmp < 0) {
    icmp = socket(AF_INET, SOCK_RAW, IPPROTO_ICMP);
    if (icmp < 0) return -1;
  }
  uint8_t pkt[sizeof(icmp_echo_hdr) + 16];
  icmp_echo_hdr *e = (icmp_echo_hdr *)pkt;
  memset(pkt, 0, sizeof pkt);
  ICMPH_TYPE_SET(e, ICMP_ECHO);
  ICMPH_CODE_SET(e, 0);
  e->id = htons(0x4E53);
  e->seqno = htons(++pingSeq);
  for (int i = 0; i < 16; i++) pkt[sizeof(icmp_echo_hdr) + i] = 'a' + i;
  e->chksum = inet_chksum(pkt, sizeof pkt);
  sockaddr_in to = {};
  to.sin_family = AF_INET;
  to.sin_addr.s_addr = ip;
  uint32_t t0 = millis();
  if (sendto(icmp, pkt, sizeof pkt, 0, (sockaddr *)&to, sizeof to) < 0) return -1;
  uint8_t buf[96];
  while ((int)(millis() - t0) < timeoutMs) {
    int left = timeoutMs - (millis() - t0);
    timeval tv = {left / 1000, (left % 1000) * 1000};
    setsockopt(icmp, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
    sockaddr_in from;
    socklen_t fl = sizeof from;
    int len = recvfrom(icmp, buf, sizeof buf, 0, (sockaddr *)&from, &fl);
    if (len <= 0) break;
    int hl = (buf[0] & 0x0F) * 4;
    if (len < hl + (int)sizeof(icmp_echo_hdr)) continue;
    icmp_echo_hdr *r = (icmp_echo_hdr *)(buf + hl);
    if (from.sin_addr.s_addr == ip && ICMPH_TYPE(r) == ICMP_ER && r->id == htons(0x4E53) && r->seqno == htons(pingSeq)) {
      int ms = millis() - t0;
      return ms < 1 ? 1 : ms;
    }
  }
  return -1;
}

volatile uint32_t lanRadioBusyAt = 0;
static volatile bool healthOn = false;
static char target[64] = "1.1.1.1";
static uint32_t targetIp = 0;
static LanSample samples[64];
static int sampleN = 0;
static volatile int8_t dnsOk = -1, pubOk = -1;
static char publicIp[24] = "";
static LanLink linkState = {false, false, 0};
static uint32_t firstFail = 0, lastDns = 0, lastPub = 0;
static int fails = 0;
static int lastGw = -2, lastNet = -2;

void lanHealth(bool on) {
  if (on && !healthOn) { Hold h; sampleN = 0; }
  healthOn = on;
}
void lanTarget(const char *host) {
  Hold h;
  if (strcmp(host, target)) { strlcpy(target, host[0] ? host : "1.1.1.1", sizeof target); targetIp = 0; }
}
int lanSamples(LanSample *out, int max) {
  Hold h;
  int n = sampleN < max ? sampleN : max;
  memcpy(out, samples + sampleN - n, n * sizeof(LanSample));
  return n;
}
int8_t lanDnsOk() { return dnsOk; }
int8_t lanPublicOk() { return pubOk; }
const char *lanPublicIp() { return publicIp; }
void lanLink(LanLink &l) { Hold h; l = linkState; }

static void checkDns() {
  static const char *NAMES[3] = {"example.com", "wikipedia.org", "cloudflare.com"};
  static int k = 0;
  uint32_t a;
  dnsOk = resolve(NAMES[k++ % 3], a);
  lastDns = millis();
}
// Our public address: asked from a few plain services in turn (HTTPS; only the answer is read)
static bool askPublic(const char *host) {
  uint32_t ip;
  if (!resolve(host, ip)) return false;
  NetworkClientSecure c;
  c.setInsecure();
  c.setTimeout(8000);                   // ms
  if (!c.connect(IPAddress(ip), 443, host, nullptr, nullptr, nullptr)) return false;
  c.printf("GET / HTTP/1.1\r\nHost: %s\r\nUser-Agent: JogDeck\r\nConnection: close\r\n\r\n", host);
  String body;
  bool inBody = false;
  uint32_t t0 = millis();
  while ((c.connected() || c.available()) && millis() - t0 < 8000) {
    if (!c.available()) { vTaskDelay(pdMS_TO_TICKS(20)); continue; }
    String line = c.readStringUntil('\n');
    line.trim();
    if (!inBody) { if (!line.length()) inBody = true; continue; }
    if (line.length()) { body = line; break; }
  }
  c.stop();
  IPAddress a;
  if (!a.fromString(body)) return false;
  Hold h;
  strlcpy(publicIp, body.c_str(), sizeof publicIp);
  return true;
}
static void checkPublic() {
  lastPub = millis();
  static const char *HOSTS[3] = {"api.ipify.org", "icanhazip.com", "checkip.amazonaws.com"};
  for (const char *h : HOSTS)
    if (askPublic(h)) { pubOk = 1; return; }
  pubOk = 0;
}

static void pingTask(void *) {
  uint32_t next = millis();
  for (;;) {
    uint32_t now = millis();
    if ((int32_t)(now - next) < 0) { vTaskDelay(pdMS_TO_TICKS(20)); continue; }
    bool health = healthOn;
    next = now + (health ? 1000 : 5000);
    int gw = -1, net = -1;
    bool on = online();
    if (on) {
      if (!targetIp) {
        char t[64];
        { Hold h; strlcpy(t, target, sizeof t); }
        uint32_t a;
        if (resolve(t, a)) targetIp = a;
      }
      gw = ping((uint32_t)WiFi.gatewayIP(), health ? 800 : 1000);
      if (targetIp) net = ping(targetIp, health ? 900 : 1500);
      if (net < 0 && !health) {                       // before calling it a drop, ask a second place
        IPAddress alt(8, 8, 8, 8);
        if ((uint32_t)alt != targetIp) net = ping((uint32_t)alt, 1500);
      }
    }
    lastGw = gw;
    lastNet = net;
    {
      Hold h;
      if (health) {
        if (sampleN == 64) { memmove(samples, samples + 1, 63 * sizeof(LanSample)); sampleN = 63; }
        samples[sampleN++] = {(int16_t)(on ? gw : -1), (int16_t)(on ? net : -1)};
      }
      // the link: down after 10 s without an answer from the internet (Wi-Fi lost counts)
      uint32_t t = millis();
      if (net >= 0) {
        fails = 0;
        if (!linkState.known || !linkState.up) { linkState.up = true; linkState.since = t; }
        linkState.known = true;
      } else if (linkState.known && t - lanRadioBusyAt > 2500) {
        if (!fails++) firstFail = t;
        if (linkState.up && t - firstFail >= 10000 && fails >= 2) { linkState.up = false; linkState.since = firstFail; }
      }
    }
    if (on && net >= 0) {
      if (millis() - lastDns > (health ? 20000UL : 300000UL) || dnsOk < 0) checkDns();
      if (health && (pubOk < 0 || millis() - lastPub > 600000UL)) checkPublic();
    } else if (on && health && millis() - lastDns > 20000UL) {
      checkDns();
    }
  }
}

void lanInfo() {
  Serial.printf("lan: sweep %s %d%%, %d found (last %d), ports %s, health %s, gw %d ms, net %d ms, dns %d, ip %s, link %s\n",
                sweeping ? "running" : "idle", (int)progress, workN, lastN, portsBusy ? "busy" : "idle",
                healthOn ? "on" : "off", lastGw, lastNet, dnsOk, pubOk > 0 ? "known" : pubOk == 0 ? "failed" : "-",
                !linkState.known ? "unknown" : linkState.up ? "up" : "down");
}

void lanBegin() {
  lock = xSemaphoreCreateMutex();
  work = (LanHost *)ps_calloc(LAN_MAX, sizeof(LanHost));
  last = (LanHost *)ps_calloc(LAN_MAX, sizeof(LanHost));
  names = (Named *)ps_calloc(LAN_MAX, sizeof(Named));
  xTaskCreatePinnedToCore(workTask, "lanWork", 12288, nullptr, 1, nullptr, 0);
  xTaskCreatePinnedToCore(pingTask, "lanPing", 12288, nullptr, 1, nullptr, 0);
}
