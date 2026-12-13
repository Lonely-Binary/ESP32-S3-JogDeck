// 03_Backlight - set the brightness of the screen with the wheel
// Board: ESP32-S3 N16R8 (16 MB flash, 8 MB PSRAM)
// Setup guide: see ../README.md
// Library: Lonely Binary Display
//
// UP and DOWN change the brightness. Press the wheel in to turn the light off
// and on again.
//
// The light is switched by a transistor that is ON when its pin is LOW. The
// library knows that, so for you 0 is always off and 255 is always full.

#include "jogdeck.h"

LB_Display display(LB_NARROW_225);

int  percent = 80;
bool lightOn = true;

void show() {
    display.backlight(lightOn ? percent * 255 / 100 : 0);

    char text[8];
    snprintf(text, sizeof(text), "%d%%", percent);

    display.fillScreen(LB_BLACK);
    display.setTextColor(LB_WHITE);
    display.setTextSize(1);
    display.drawString("Brightness", 12, 16);
    display.setTextSize(2);
    display.drawString(text, display.width() - 12 - display.textWidth(text), 6);

    int w = display.width() - 24;
    display.drawRoundRect(12, 46, w, 18, 6, LB_GRAY);
    display.fillRoundRect(15, 49, (w - 6) * percent / 100, 12, 4, LB_YELLOW);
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

    if (e == JOG_UP)     percent = min(percent + 5, 100);
    if (e == JOG_DOWN)   percent = max(percent - 5, 5);
    if (e == JOG_CENTER) lightOn = !lightOn;
    else                 lightOn = true;
    show();
}
