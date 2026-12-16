// NetScope's look at your own network, in two background tasks so the screen
// never waits:
//   work task: WHO'S ON (ARP over your subnet, then names by mDNS and NetBIOS) and
//              PORT CHECK (one device of your own subnet, one port at a time)
//   ping task: the router and the internet, every 5 s (every second while HEALTH
//              is open), the DNS check and your public address
// Only addresses of the subnet JogDeck is on are ever swept or checked.
#pragma once
#include <stdint.h>

struct LanHost {
  uint32_t ip;          // network order, as IPAddress keeps it
  uint8_t mac[6];
  char name[32];        // from mDNS or NetBIOS, "" if it did not say
  bool self, gateway;
};
static const int LAN_MAX = 96;

void lanBegin();
// Set while Wi-Fi scans (the radio leaves the router's channel): a missed ping then is no outage
extern volatile uint32_t lanRadioBusyAt;

// ── WHO'S ON ──
void lanSweep();                       // look now (does nothing if one is running)
bool lanSweeping();
int  lanProgress();                    // 0..100 of the running sweep
uint32_t lanSweeps();                  // how many sweeps have finished
int  lanHosts(LanHost *out, int max, bool running);   // the running sweep's finds, or the last finished one's
const char *lanVendor(const uint8_t *mac);             // "APPLE", "PRIVATE", "UNKNOWN"

// ── PORT CHECK ──
static const int LAN_PORTS = 10;
extern const uint16_t LAN_PORT_LIST[LAN_PORTS];
bool lanPortCheck(uint32_t ip);        // false if the address is not on our subnet
bool lanPortsBusy();
void lanPortStates(uint8_t *out);      // LAN_PORTS states: 0 waiting, 1 open, 2 shut
void lanPortStop();

// ── HEALTH and the link ──
void lanHealth(bool on);               // ping every second instead of every 5 s
void lanTarget(const char *host);      // what "the internet" is (an address or a name)
struct LanSample { int16_t gw, net; }; // ms, -1 no reply, -2 not asked
int  lanSamples(LanSample *out, int max);   // the last seconds, oldest first (HEALTH)
int8_t lanDnsOk();                     // 1 ok, 0 failed, -1 not checked yet
const char *lanPublicIp();             // "" until known
int8_t lanPublicOk();
struct LanLink { bool known, up; uint32_t since; };   // since: millis() of the last change
void lanLink(LanLink &l);
void lanInfo();                        // serial: what the tasks are doing
