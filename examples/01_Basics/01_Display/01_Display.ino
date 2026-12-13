// 01_Display - colours, a border and text on the 2.25 inch screen
// Board: ESP32-S3 N16R8 (16 MB flash, 8 MB PSRAM)
// Setup guide: see ../README.md
// Library: Lonely Binary Display (it brings Lonely Binary GFX with it)
//
// Shows red, green, blue and white, then a test picture. Press the wheel in
// to turn the picture upside down, for holding the board the other way round.

#include <LonelyBinaryDisplay.h>

#define PIN_CS       10
#define PIN_DC       9
#define PIN_RST      13
#define PIN_MOSI     11      // marked SDA on the board
#define PIN_SCLK     12      // marked SCK on the board
#define PIN_BL       8
#define PIN_CENTER   2       // press the wheel in

// The library knows every Lonely Binary screen by name; this is the 2.25 inch one
LB_Display display(LB_NARROW_225);

uint8_t rotation = 1;        // 1 and 3 are the two landscape ways round

void drawTestPicture() {
    int w = display.width();
    int h = display.height();

    display.fillScreen(LB_BLACK);

    // One pixel wide, right on the edge: all four sides must be visible
    display.drawRect(0, 0, w, h, LB_WHITE);

    display.setTextColor(LB_WHITE);
    display.setTextSize(2);
    display.drawString("JogDeck", 10, 8);

    char line[32];
    snprintf(line, sizeof(line), "%d x %d  rotation %d", w, h, rotation);
    display.setTextSize(1);
    display.drawString(line, 10, 46);

    display.fillRect(w - 80, 10, 20, h - 20, LB_RED);
    display.fillRect(w - 55, 10, 20, h - 20, LB_GREEN);
    display.fillRect(w - 30, 10, 20, h - 20, LB_BLUE);
    display.flush();
}

void setup() {
    Serial.begin(115200);
    delay(600);
    pinMode(PIN_CENTER, INPUT);

    // Start from the library's wiring, then change the pins that differ here
    LB_Wiring pins = LB_WIRING;
    pins.cs        = PIN_CS;
    pins.dc        = PIN_DC;
    pins.rst       = PIN_RST;
    pins.mosi      = PIN_MOSI;
    pins.sclk      = PIN_SCLK;
    pins.backlight = PIN_BL;
    display.setWiring(pins);

    // true = draw into memory first; flush() then shows the finished picture
    if (!display.begin(true)) {
        Serial.println("The display did not start.");
        while (true) delay(1000);
    }
    display.printInfo();

    display.fillScreen(LB_RED);    display.flush();  delay(700);
    display.fillScreen(LB_GREEN);  display.flush();  delay(700);
    display.fillScreen(LB_BLUE);   display.flush();  delay(700);
    display.fillScreen(LB_WHITE);  display.flush();  delay(700);

    display.setRotation(rotation);
    drawTestPicture();
}

void loop() {
    static bool wasPressed = false;
    bool pressed = digitalRead(PIN_CENTER);
    if (pressed && !wasPressed) {
        rotation = (rotation == 1) ? 3 : 1;
        display.setRotation(rotation);
        drawTestPicture();
    }
    wasPressed = pressed;
    delay(20);
}
