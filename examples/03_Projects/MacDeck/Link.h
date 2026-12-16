// MacDeck's link to JogDeck Helper on the Mac: a TCP server on port 8091,
// found with Bonjour as _macdeck._tcp, pairing with a 4-digit code and signed
// lines. The whole protocol is in PROTOCOL.md.
#pragma once
#include <ArduinoJson.h>
#include <stdint.h>

#define LINK_PORT 8091

enum LinkPair { PAIR_NONE, PAIR_CODE, PAIR_DONE, PAIR_FAILED };

// what happens: a message from the paired Helper (t = "stats", "alert", "done")
typedef void (*LinkHandler)(JsonDocument &msg);

void linkBegin(const char *name, const char *version, LinkHandler handler);
void linkLoop();                       // every loop, while on Wi-Fi
void linkSetName(const char *name);    // the name shown in the Helper

bool linkPaired();                     // a Mac is paired (its key is kept)
const char *linkMacName();             // the paired Mac's name, as it said when pairing
bool linkConnected();                  // the paired Helper is connected now
uint32_t linkLastHeard();              // millis() of its last message (0: never)

// Pairing: JogDeck takes a new Mac when it has none, or after linkAccept(true)
void linkAccept(bool on);              // from the menu: PAIR WITH MAC (on), or back (off)
bool linkAccepting();
LinkPair linkPairState();              // PAIR_CODE: show linkCode() and wait for the press
const char *linkCode();                // "4719"
bool linkPairPressed();                // confirmed here, waiting for the Mac
void linkPairConfirm();                // the wheel was pressed: the code is the same
void linkPairCancel();
void linkForget();                     // forget the paired Mac

bool linkSend(const char *action, int on);   // a "do" to the Helper (on: -1 when not used); false: not connected
int linkLastCommand();
