// jogdeck.h - the screen and the wheel, ready to use
//
// Everything 01_Display and 02_JogSwitch explained, in one file, so the other
// examples can get straight to the point. Every example has the same copy.
//
//     LB_Display display(LB_NARROW_225);
//     startDisplay(display);          // in setup()
//     JogEvent e = readJog();         // in loop(), often

#pragma once

#include <LonelyBinaryDisplay.h>

// Screen
#define PIN_CS       10
#define PIN_DC       9
#define PIN_RST      13
#define PIN_MOSI     11
#define PIN_SCLK     12
#define PIN_BL       8

// Wheel
#define PIN_UP       1
#define PIN_DOWN     42
#define PIN_CENTER   2

// 1 or 3: the two landscape ways round. Change it if the picture is upside
// down for the way you hold the board.
#define JOGDECK_ROTATION  1

inline bool startDisplay(LB_Display &display) {
    LB_Wiring pins = LB_WIRING;
    pins.cs = PIN_CS;  pins.dc = PIN_DC;  pins.rst = PIN_RST;
    pins.mosi = PIN_MOSI;  pins.sclk = PIN_SCLK;  pins.backlight = PIN_BL;
    display.setWiring(pins);

    pinMode(PIN_UP, INPUT);
    pinMode(PIN_DOWN, INPUT);
    pinMode(PIN_CENTER, INPUT);

    // true = draw into memory first; flush() then shows the finished picture
    if (!display.begin(true)) {
        Serial.println("The display did not start.");
        return false;
    }
    display.setRotation(JOGDECK_ROTATION);
    return true;
}

enum JogEvent {
    JOG_NONE,
    JOG_UP,        // pushed up; repeats while you hold it there
    JOG_DOWN,      // pushed down; repeats while you hold it there
    JOG_CENTER,    // pressed in and let go
    JOG_HOLD,      // pressed in and held
};

// What happened since the last call. Never waits, so call it on every loop().
inline JogEvent readJog() {
    const uint32_t DEBOUNCE_MS = 20, FIRST_REPEAT_MS = 400, REPEAT_MS = 120, HOLD_MS = 600;

    static uint8_t  candidate = 0, pressed = 0;     // the pin in use, 0 = none
    static uint32_t candidateAt = 0, nextRepeat = 0, pressedAt = 0;
    static bool     held = false;

    uint32_t now = millis();
    uint8_t  pin = digitalRead(PIN_UP)     ? PIN_UP
                 : digitalRead(PIN_DOWN)   ? PIN_DOWN
                 : digitalRead(PIN_CENTER) ? PIN_CENTER
                                           : 0;
    if (pin != candidate) {
        candidate = pin;
        candidateAt = now;
    }

    if (candidate != pressed && now - candidateAt >= DEBOUNCE_MS) {
        uint8_t before = pressed;
        pressed = candidate;
        pressedAt = now;
        nextRepeat = now + FIRST_REPEAT_MS;
        bool tapped = before == PIN_CENTER && !held;
        held = false;
        if (pressed == PIN_UP)   return JOG_UP;
        if (pressed == PIN_DOWN) return JOG_DOWN;
        if (tapped)              return JOG_CENTER;
        return JOG_NONE;
    }

    if (pressed == PIN_CENTER && !held && now - pressedAt >= HOLD_MS) {
        held = true;
        return JOG_HOLD;
    }
    if ((pressed == PIN_UP || pressed == PIN_DOWN) && (int32_t)(now - nextRepeat) >= 0) {
        nextRepeat = now + REPEAT_MS;
        return pressed == PIN_UP ? JOG_UP : JOG_DOWN;
    }
    return JOG_NONE;
}
