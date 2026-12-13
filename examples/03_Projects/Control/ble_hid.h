// ble_hid.h - JogDeck as a Bluetooth keyboard, media keys and mouse wheel
#pragma once
#include <stddef.h>
#include <stdint.h>

// HID usage codes (keyboard page 0x07)
#define HID_KEY_B      0x05
#define HID_KEY_SPACE  0x2C
#define HID_KEY_HOME   0x4A
#define HID_KEY_RIGHT  0x4F
#define HID_KEY_LEFT   0x50

void bleBegin(const char *name);     // start advertising as a keyboard called name
bool bleConnected();                 // connected and encrypted: keys will arrive
bool bleBonded();                    // a computer has paired before and will come back
void bleForget();
void bleStatus(char *out, size_t n);         // for the debug line                    // forget every paired computer
void bleKey(uint8_t usage);          // press and let go
void bleMedia(uint16_t usage);       // a consumer-control usage, as CONSUMER_CONTROL_*
void bleWheel(int8_t notches);
void bleBattery(uint8_t percent);
