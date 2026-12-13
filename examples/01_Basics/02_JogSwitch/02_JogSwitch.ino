// 02_JogSwitch - shows UP, CENTER and DOWN on the screen as you use the wheel
// Board: ESP32-S3 N16R8 (16 MB flash, 8 MB PSRAM)
// Setup guide: see ../README.md
// Library: Lonely Binary Display
//
// The wheel has three contacts: push it one way, push it the other way, or
// press it in. Each contact connects its pin to 3.3 V, and a 10k resistor on
// the board pulls the pin to GND the rest of the time. So:
//   HIGH = in use      LOW = released

#include <LonelyBinaryDisplay.h>

#define PIN_CS       10
#define PIN_DC       9
#define PIN_RST      13
#define PIN_MOSI     11
#define PIN_SCLK     12
#define PIN_BL       8

#define PIN_UP       1
#define PIN_DOWN     42
#define PIN_CENTER   2

#define DEBOUNCE_MS  20

LB_Display display(LB_NARROW_225);

struct Key {
    uint8_t     pin;
    const char *name;
    bool        down;        // the state we have reported
    bool        lastRaw;     // the state of the pin last time we looked
    uint32_t    changedAt;   // when the pin last changed
    int         count;       // how many times it was pressed
};

Key keys[3] = {
    {PIN_UP,     "UP",     false, false, 0, 0},
    {PIN_CENTER, "CENTER", false, false, 0, 0},
    {PIN_DOWN,   "DOWN",   false, false, 0, 0},
};

// One box per contact: filled while it is pressed, with a counter under the name
void drawKeys() {
    display.fillScreen(LB_BLACK);
    for (int i = 0; i < 3; i++) {
        int x = 6 + i * 92;
        lb_color_t text = keys[i].down ? LB_BLACK : LB_WHITE;

        if (keys[i].down) display.fillRoundRect(x, 8, 88, 60, 8, LB_CYAN);
        else              display.drawRoundRect(x, 8, 88, 60, 8, LB_GRAY);

        char number[12];
        snprintf(number, sizeof(number), "%d", keys[i].count);
        display.setTextColor(text);
        display.drawString(keys[i].name, x + (88 - display.textWidth(keys[i].name)) / 2, 18);
        display.drawString(number, x + (88 - display.textWidth(number)) / 2, 42);
    }
    display.flush();
}

void setup() {
    Serial.begin(115200);
    for (Key &k : keys) pinMode(k.pin, INPUT);   // the resistors are on the board

    LB_Wiring pins = LB_WIRING;
    pins.cs = PIN_CS;  pins.dc = PIN_DC;  pins.rst = PIN_RST;
    pins.mosi = PIN_MOSI;  pins.sclk = PIN_SCLK;  pins.backlight = PIN_BL;
    display.setWiring(pins);
    display.begin(true);
    drawKeys();
}

void loop() {
    bool changed = false;
    for (Key &k : keys) {
        bool raw = digitalRead(k.pin);
        if (raw != k.lastRaw) {
            k.lastRaw = raw;
            k.changedAt = millis();
        }
        // Report a change only after the contact has stopped bouncing
        if (raw != k.down && millis() - k.changedAt >= DEBOUNCE_MS) {
            k.down = raw;
            if (raw) k.count++;
            changed = true;
            Serial.printf("%-6s %s\n", k.name, raw ? "pressed" : "released");
        }
    }
    if (changed) drawKeys();
    delay(1);
}
