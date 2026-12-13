// 07_Sleep - switch JogDeck "off" and wake it with the wheel
// Board: ESP32-S3 N16R8 (16 MB flash, 8 MB PSRAM)
// Setup guide: see ../README.md
// Library: Lonely Binary Display
//
// JogDeck has no power switch, so on battery your program has to put it to
// sleep. This one sleeps when you hold the wheel in, or after 30 seconds
// without a touch. Press the wheel in, or push it UP, to wake it.
//
//   - This is deep sleep: the ESP32-S3 stops, and waking up starts the sketch
//     again from setup(). Only RTC_DATA_ATTR variables keep their values.
//   - DOWN cannot wake it. Deep sleep only listens to GPIO0 - GPIO21, and DOWN
//     is on GPIO42.
//   - Sleep is not the same as off. The small power light, the USB chip and
//     the speaker amplifier have no off switch and go on using a little
//     current. Unplug the battery if you put JogDeck away for long.
//
// To use this in your own sketch, copy wakeUp(), goToSleep() and holdPin().

#include "jogdeck.h"
#include <sys/time.h>
#include "esp_sleep.h"
#include "driver/gpio.h"
#include "driver/rtc_io.h"

#define PIN_BATT_ADC   6
#define PIN_CHARGING   14
#define PIN_I2S_DIN    41
#define PIN_I2S_BCLK   40
#define PIN_I2S_LRCLK  39
#define PIN_RGB        48

#define SLEEP_AFTER_S  30

LB_Display display(LB_NARROW_225);

// These live in a corner of memory that stays on during deep sleep
RTC_DATA_ATTR int     sleeps = 0;
RTC_DATA_ATTR int64_t sleptAt = 0;

uint32_t lastTouch = 0;
char     story[40] = "Fresh start";      // how we got here, for the screen

// Seconds on a clock that keeps going in deep sleep
int64_t clockSeconds() {
    struct timeval now;
    gettimeofday(&now, nullptr);
    return now.tv_sec;
}

// Set a pin and lock it, so that it stays like that during deep sleep
void holdPin(int pin, int level) {
    gpio_reset_pin((gpio_num_t)pin);      // take it back from SPI, PWM, I2S...
    pinMode(pin, OUTPUT);
    digitalWrite(pin, level);
    gpio_hold_en((gpio_num_t)pin);
}

void goToSleep() {
    // Screen: light off. The light is on when its pin is LOW, so off is HIGH.
    display.backlight(0);
    holdPin(PIN_BL, HIGH);

    // Screen: a reset puts its chip to sleep, until begin() wakes it
    digitalWrite(PIN_RST, LOW);
    delay(10);
    holdPin(PIN_RST, HIGH);
    holdPin(PIN_CS, HIGH);                // HIGH = not talking to the screen
    holdPin(PIN_DC, LOW);
    holdPin(PIN_MOSI, LOW);
    holdPin(PIN_SCLK, LOW);

    // Speaker amplifier: no clock, no data
    holdPin(PIN_I2S_BCLK, LOW);
    holdPin(PIN_I2S_LRCLK, LOW);
    holdPin(PIN_I2S_DIN, LOW);

    // RGB light: it remembers its last colour, so tell it "off" first
    rgbLedWrite(PIN_RGB, 0, 0, 0);
    delay(1);
    holdPin(PIN_RGB, LOW);

    // Battery pins: the board drives these two, so just disconnect them
    rtc_gpio_isolate((gpio_num_t)PIN_BATT_ADC);
    rtc_gpio_isolate((gpio_num_t)PIN_CHARGING);

    // Wait until the wheel is let go, or it would wake us straight away
    while (digitalRead(PIN_UP) || digitalRead(PIN_CENTER)) delay(10);
    delay(50);

    sleeps++;
    sleptAt = clockSeconds();
    Serial.printf("Going to sleep (number %d)\n", sleeps);
    Serial.flush();

    gpio_deep_sleep_hold_en();            // keep the locked pins locked
    esp_sleep_enable_ext1_wakeup((1ULL << PIN_UP) | (1ULL << PIN_CENTER), ESP_EXT1_WAKEUP_ANY_HIGH);
    esp_deep_sleep_start();               // the sketch stops here
}

// First thing in setup(): unlock the pins that goToSleep() locked
void wakeUp() {
    const int locked[] = {PIN_BL, PIN_RST, PIN_CS, PIN_DC, PIN_MOSI, PIN_SCLK,
                          PIN_I2S_BCLK, PIN_I2S_LRCLK, PIN_I2S_DIN, PIN_RGB,
                          PIN_BATT_ADC, PIN_CHARGING};
    gpio_deep_sleep_hold_dis();
    for (int pin : locked) gpio_hold_dis((gpio_num_t)pin);
    rtc_gpio_deinit((gpio_num_t)PIN_UP);
    rtc_gpio_deinit((gpio_num_t)PIN_CENTER);

    if (esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_EXT1) {
        bool up = esp_sleep_get_ext1_wakeup_status() & (1ULL << PIN_UP);
        long s = clockSeconds() - sleptAt;
        if (s < 120) snprintf(story, sizeof(story), "%s woke me after %ld s", up ? "UP" : "CENTER", s);
        else         snprintf(story, sizeof(story), "%s woke me after %ld min", up ? "UP" : "CENTER", s / 60);
    }
}

void show(int secondsLeft) {
    float volts = analogReadMilliVolts(PIN_BATT_ADC) * 2 / 1000.0;
    char  text[40];

    display.fillScreen(LB_BLACK);
    display.setTextSize(1);
    display.setTextColor(LB_WHITE);
    display.drawString(story, 8, 6);

    display.setTextColor(LB_CYAN);
    snprintf(text, sizeof(text), "Sleeping in %d s", secondsLeft);
    display.drawString(text, 8, 28);
    display.setTextColor(LB_GRAY);
    display.drawString("or hold the wheel in", 8, 50);

    display.setTextColor(LB_GREEN);
    snprintf(text, sizeof(text), "%.2f V", volts);
    display.drawString(text, 222, 28);
    display.setTextColor(LB_GRAY);
    snprintf(text, sizeof(text), "Slept %d", sleeps);
    display.drawString(text, 214, 50);
    display.flush();
}

void setup() {
    Serial.begin(115200);
    wakeUp();
    startDisplay(display);
    pinMode(PIN_CHARGING, INPUT_PULLUP);

    Serial.printf("%s. Battery %.2f V\n", story, analogReadMilliVolts(PIN_BATT_ADC) * 2 / 1000.0);
    show(SLEEP_AFTER_S);

    // The press that woke us is not a command: wait for it to end
    while (digitalRead(PIN_UP) || digitalRead(PIN_CENTER)) delay(10);
    lastTouch = millis();
}

void loop() {
    JogEvent e = readJog();
    if (e == JOG_HOLD) goToSleep();
    if (e != JOG_NONE) lastTouch = millis();

    int left = SLEEP_AFTER_S - (int)((millis() - lastTouch) / 1000);
    if (left <= 0) goToSleep();

    static int shown = -1;
    if (left != shown) {
        shown = left;
        show(left);
    }
}
