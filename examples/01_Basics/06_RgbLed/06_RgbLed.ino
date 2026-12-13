// 06_RgbLed - change the colour of the RGB light on the ESP32-S3 board
// Board: ESP32-S3 N16R8 (16 MB flash, 8 MB PSRAM)
// Setup guide: see ../README.md
// Library: Lonely Binary Display
//
// UP and DOWN go round the colours. Press the wheel in to turn the light off
// and on. The light (a WS2812 on GPIO48) is on the back, on the ESP32-S3
// board itself.

#include "jogdeck.h"

#define PIN_RGB      48
#define BRIGHTNESS   40      // 0 - 255. It is a bright little light.

LB_Display display(LB_NARROW_225);

int  hue = 180;              // 0 - 359, once round the colour circle
bool lightOn = true;

// A pure colour from its place on the colour circle
void hueToRgb(int h, uint8_t &r, uint8_t &g, uint8_t &b) {
    int up = (h % 60) * 255 / 60;
    int down = 255 - up;
    switch (h / 60) {
        case 0:  r = 255;  g = up;   b = 0;    break;
        case 1:  r = down; g = 255;  b = 0;    break;
        case 2:  r = 0;    g = 255;  b = up;   break;
        case 3:  r = 0;    g = down; b = 255;  break;
        case 4:  r = up;   g = 0;    b = 255;  break;
        default: r = 255;  g = 0;    b = down; break;
    }
}

void show() {
    uint8_t r, g, b;
    hueToRgb(hue, r, g, b);

    if (lightOn) rgbLedWrite(PIN_RGB, r * BRIGHTNESS / 255, g * BRIGHTNESS / 255, b * BRIGHTNESS / 255);
    else         rgbLedWrite(PIN_RGB, 0, 0, 0);

    display.fillScreen(LB_BLACK);

    // The whole colour circle as a strip, with a marker at our place
    for (int x = 0; x < 260; x++) {
        uint8_t sr, sg, sb;
        hueToRgb(x * 359 / 259, sr, sg, sb);
        display.drawFastVLine(12 + x, 50, 14, LB_RGB(sr, sg, sb));
    }
    int x = 12 + hue * 259 / 359;
    display.fillRect(x - 2, 46, 5, 22, LB_WHITE);

    char text[24];
    if (lightOn) {
        display.fillRoundRect(12, 8, 60, 30, 6, LB_RGB(r, g, b));
        snprintf(text, sizeof(text), "R %d  G %d  B %d", r, g, b);
    } else {
        display.drawRoundRect(12, 8, 60, 30, 6, LB_GRAY);
        snprintf(text, sizeof(text), "off");
    }
    display.setTextColor(LB_WHITE);
    display.drawString(text, 84, 15);
    display.flush();
}

void setup() {
    Serial.begin(115200);
    startDisplay(display);
    show();
}

void loop() {
    JogEvent e = readJog();
    if (e == JOG_NONE) return;

    if (e == JOG_UP)     hue = (hue + 10) % 360;
    if (e == JOG_DOWN)   hue = (hue + 350) % 360;
    if (e == JOG_CENTER) lightOn = !lightOn;
    show();
}
