// Timer - a desk timer for tea, work and breaks
// Board: ESP32-S3 N16R8 (16 MB flash, 8 MB PSRAM)
// Setup guide: see ../../01_Basics/README.md
// Library: Lonely Binary JogDeck
//
//   UP / DOWN   more or less time, one minute at a time
//   press in    start, pause, or stop the bell
//   hold        back to the time you set
//   hold 3 s    while it shows "press to start": APPS, to update this
//               program or install another over Wi-Fi (hold there to leave)
//
// It remembers your time and goes to sleep when you leave it alone. Press the
// wheel in or push it UP to wake it.

#define APP_VERSION "1.2.0"   // what changed: CHANGELOG.md
#include <LonelyBinaryJogDeck.h>
#include <JogDeckApps.h>

#define SLEEP_AFTER_MS  60000
#define APPS_HINT_MS    1200      // a hold on "press to start": show "hold for APPS"...
#define APPS_AT_MS      3000      // ...and open the Apps screen

enum State { READY, RUNNING, PAUSED, RINGING };

RTC_DATA_ATTR int minutesSet = 25;     // keeps its value during sleep

State    state = READY;
uint32_t left = 0;                     // milliseconds to go...
uint32_t endsAt = 0;                   // ...and when that is, while running
uint32_t appsHoldFrom = 0;             // when a hold on the ready screen began, or 0

void resetTimer() {
    state = READY;
    left = minutesSet * 60000UL;
    JogDeck.speaker.stop();
    JogDeck.rgb(0, 0, 0);
}

void startTimer() {
    state = RUNNING;
    endsAt = millis() + left;
    JogDeck.speaker.tone(880, 60);
}

void pauseTimer() {
    state = PAUSED;
    left = endsAt - millis();
    JogDeck.speaker.tone(440, 60);
}

void ring() {
    if (JogDeck.speaker.playing()) return;
    JogDeck.speaker.tone(1047, 120);
    JogDeck.speaker.tone(0, 60);
    JogDeck.speaker.tone(1319, 120);
    JogDeck.speaker.tone(0, 600);
}

void show() {
    const char *words[] = {"press to start", "running", "paused", "time is up"};
    lb_color_t colors[] = {LB_WHITE, LB_GREEN, LB_ORANGE, LB_RED};
    lb_color_t color = colors[state];

    uint32_t seconds = (left + 999) / 1000;        // round up: 25:00 lasts a second
    char text[16];
    snprintf(text, sizeof(text), "%02lu:%02lu", (unsigned long)seconds / 60, (unsigned long)seconds % 60);

    LB_Display &screen = JogDeck.display;
    screen.fillScreen(LB_BLACK);
    bool flash = state == RINGING && millis() / 300 % 2;
    screen.setTextColor(flash ? LB_BLACK : color);
    screen.setTextSize(3);
    screen.drawString(text, 8, 6);

    screen.setTextSize(1);
    uint32_t held = appsHoldFrom ? millis() - appsHoldFrom : 0;
    if (held >= APPS_HINT_MS) {
        // keep holding: a little bar fills, then the Apps screen opens
        screen.setTextColor(LB_WHITE);
        screen.drawString("hold for APPS", 152, 12);
        int fill = 116 * (held - APPS_HINT_MS) / (APPS_AT_MS - APPS_HINT_MS);
        screen.drawRoundRect(152, 33, 120, 10, 3, LB_DARKGRAY);
        screen.fillRect(154, 35, min(fill, 116), 6, LB_WHITE);
    } else {
        screen.setTextColor(color);
        screen.drawString(words[state], 152, 12);
        screen.setTextColor(LB_GRAY);
        snprintf(text, sizeof(text), "of %d min", minutesSet);
        screen.drawString(text, 152, 34);
    }

    // A bar the full width of the long screen
    int width = 268 * (uint64_t)left / (minutesSet * 60000UL);
    screen.drawRoundRect(6, 60, 272, 12, 4, LB_DARKGRAY);
    if (width > 0) screen.fillRect(8, 62, width, 8, color);
    screen.flush();
}

// The Apps screen draws on the display itself and waits for the wheel.
// When it comes back, the timer is ready again with the time you set.
void openApps() {
    appsHoldFrom = 0;
    resetTimer();
    JogDeckApps.open();                // installing restarts JogDeck instead
    resetTimer();
    JogDeck.stayAwake();
}

void setup() {
    Serial.begin(115200);
    JogDeck.begin();
    JogDeckApps.begin("Timer", APP_VERSION);  // hold the wheel UP at power-on: update, or install another project
    resetTimer();
}

void loop() {
    JogEvent e = JogDeck.jog();

    if (state == RINGING) {
        if (e != JOG_NONE) resetTimer();
    } else if (e == JOG_CENTER) {
        if (state == RUNNING) pauseTimer();
        else                  startTimer();
    } else if (e == JOG_HOLD) {
        // a hold that starts on "press to start" can go on to the Apps screen
        if (state == READY) appsHoldFrom = millis() - 600;   // the hold began 0.6 s ago
        resetTimer();
    } else if (state == READY && (e == JOG_UP || e == JOG_DOWN)) {
        minutesSet = constrain(minutesSet + (e == JOG_UP ? 1 : -1), 1, 99);
        left = minutesSet * 60000UL;
    }

    if (appsHoldFrom) {
        if (!JogDeck.held(JOG_CENTER)) appsHoldFrom = 0;
        else if (millis() - appsHoldFrom >= APPS_AT_MS) openApps();
    }

    if (state == RUNNING) {
        int32_t rest = endsAt - millis();
        left = rest > 0 ? rest : 0;
        if (left == 0) {
            state = RINGING;
            JogDeck.rgb(40, 0, 0);
        }
    }
    if (state == RINGING) ring();

    show();

    if (state == RUNNING || state == RINGING) JogDeck.stayAwake();
    if (JogDeck.idle() > SLEEP_AFTER_MS)      JogDeck.sleep();
}
