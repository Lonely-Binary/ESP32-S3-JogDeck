// 05_Battery - battery voltage, level and charging state on the screen
// Board: ESP32-S3 N16R8 (16 MB flash, 8 MB PSRAM)
// Setup guide: see ../README.md
// Library: Lonely Binary Display
//
//   - GPIO6 reads the battery through two 100k resistors, so the pin sees
//     half of the battery voltage.
//   - GPIO14 is the charger's status output (TP4054, CHRG pin). The charger
//     pulls it LOW while it charges and lets go of it otherwise, so it needs
//     the ESP32-S3's own pull-up.
//
// With USB plugged in and no battery, the voltage you see is the charger's
// output, not a battery, and the charging state can flicker.

#include "jogdeck.h"

#define PIN_BATT_ADC   6
#define PIN_CHARGING   14

LB_Display display(LB_NARROW_225);

// Battery voltage in volts (average of 16 readings, times 2 for the resistors)
float batteryVolts() {
    uint32_t mv = 0;
    for (int i = 0; i < 16; i++) {
        mv += analogReadMilliVolts(PIN_BATT_ADC);
    }
    return mv / 16.0 * 2 / 1000.0;
}

// Rough charge level of a lithium battery from its voltage
int batteryPercent(float v) {
    const float volts[]   = {3.30, 3.60, 3.70, 3.75, 3.80, 3.90, 4.00, 4.10, 4.20};
    const int   percent[] = {   0,   10,   20,   30,   40,   60,   75,   90,  100};
    if (v <= volts[0]) return 0;
    for (int i = 1; i < 9; i++) {
        if (v <= volts[i]) {
            float f = (v - volts[i - 1]) / (volts[i] - volts[i - 1]);
            return percent[i - 1] + f * (percent[i] - percent[i - 1]);
        }
    }
    return 100;
}

void show(float v, int percent, bool charging) {
    lb_color_t color = percent > 50 ? LB_GREEN : percent > 20 ? LB_ORANGE : LB_RED;
    char text[16];

    display.fillScreen(LB_BLACK);

    // The battery: an outline, the tip, and the level inside
    display.drawRoundRect(12, 14, 96, 48, 8, LB_WHITE);
    display.fillRoundRect(110, 28, 6, 20, 2, LB_WHITE);
    if (percent > 0) display.fillRoundRect(16, 18, 88 * percent / 100, 40, 5, color);

    display.setTextColor(LB_WHITE);
    display.setTextSize(2);
    snprintf(text, sizeof(text), "%.2f V", v);
    display.drawString(text, 134, 8);

    display.setTextSize(1);
    snprintf(text, sizeof(text), "about %d%%", percent);
    display.drawString(text, 134, 46);
    if (charging) {
        display.setTextColor(LB_YELLOW);
        display.drawString("charging", 218, 46);
    }
    display.flush();
}

void setup() {
    Serial.begin(115200);
    startDisplay(display);
    pinMode(PIN_CHARGING, INPUT_PULLUP);
}

void loop() {
    float v = batteryVolts();
    int   percent = batteryPercent(v);
    bool  charging = digitalRead(PIN_CHARGING) == LOW;

    show(v, percent, charging);
    Serial.printf("Battery %.2f V  about %d%%  %s\n", v, percent,
                  charging ? "charging" : "not charging");
    delay(1000);
}
