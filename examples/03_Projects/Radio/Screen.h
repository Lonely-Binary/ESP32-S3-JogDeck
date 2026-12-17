// Screen - draws every Radio screen into a 284 x 76 RGB565 picture.
//
// It knows nothing about Wi-Fi or sound: Radio.ino fills in a View and calls
// drawScreen(). That also lets the same code run on a computer to make
// pictures of each screen.
#pragma once
#include <stdint.h>

#define SCREEN_W  284
#define SCREEN_H  76

enum Mode {
    MODE_PLAY,       // playing
    MODE_PAUSE,      // paused
    MODE_TUNE,       // the pointer slides to another station
    MODE_CONNECT,    // connecting and buffering
    MODE_FAIL,       // the station did not answer; skipping soon
    MODE_VOLUME,     // volume
    MODE_LOW,        // playing, with a low battery
    MODE_NIGHT,      // nobody has touched it for a while: the night screen
    MODE_SETUP,      // no Wi-Fi: scan the code to set it up
    MODE_APPS,       // APPS (hold on the settings address): press to update or install
};

struct View {
    Mode        mode;
    uint32_t    ms;               // the time, for every animation
    // The station
    int         channel;          // 1 - channels
    int         channels;         // how many stations are on the dial
    const char *name;             // "NIGHT OWL JAZZ"; UTF-8, Chinese is drawn too
    const char *genre;            // "JAZZ"
    uint32_t    color;            // 0xRRGGBB, the colour of the genre
    const char *track;            // "" when the station sends none; UTF-8
    // Tuning
    float       cursorFrom;       // pixel the pointer left from
    int         direction;        // +1 next, -1 previous
    float       progress;         // 0 - 1 through the slide
    // Connecting
    int         buffered;         // 0 - 100
    const char *connectWord;      // "BUFFERING" or "JOINING WI-FI"
    // Fail
    int         countdown;        // 3, 2, 1
    int         nextChannel;
    // Sound
    int         volume;           // 0 - 100
    float       bands[12];        // 0 - 8, the spectrum
    float       fine[24];         // 0 - 1, a finer spectrum, for the night screen
    // Status
    int         wifiBars;         // 0 - 4
    int         battery;          // percent
    bool        charging;
    bool        lowBattery;
    const char *clock;            // "21:47" or "--:--"
    const char *date;             // "WED 17 DEC", or "" before the clock is set
    const char *ip;               // "192.168.1.20", or "" without Wi-Fi
    // Setup: the code itself is drawn by JogDeckSettings, over the white box
    const char *setupTop;         // "NO WI-FI"
    const char *setupBig;         // "SCAN TO SET UP", or the address
    const char *setupLine;        // "JOIN JOGDECK-4F2A"
};

// The x of the slot of a channel on the dial
int slotX(int channel, int channels);
// Where the pointer is, progress (0 - 1) into a slide from `from` to `channel`
int cursorX(float from, int channel, int channels, float progress);

// Draw the view into px, SCREEN_W x SCREEN_H, row by row
void drawScreen(const View &v, uint16_t *px);
