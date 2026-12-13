// 04_Speaker - pick a note with the wheel, press to play it
// Board: ESP32-S3 N16R8 (16 MB flash, 8 MB PSRAM)
// Setup guide: see ../README.md
// Library: Lonely Binary Display
//
// You need a small speaker in the SPEAKER connector.
//   UP / DOWN   choose a note and hear it
//   press in    play the whole scale
//
// The amplifier chip (NS4168) receives digital audio over I2S:
//   BCLK  = bit clock        (GPIO40)
//   LRCLK = left/right clock (GPIO39)
//   DIN   = the audio data   (GPIO41)

#include <math.h>
#include <driver/i2s_std.h>
#include "jogdeck.h"

#define PIN_BCLK     40
#define PIN_LRCLK    39
#define PIN_DIN      41
#define SAMPLE_RATE  16000
#define VOLUME       0.3      // 0.0 - 1.0

LB_Display display(LB_NARROW_225);
i2s_chan_handle_t tx;          // the I2S output channel

const char *names[8] = {"C4", "D4", "E4", "F4", "G4", "A4", "B4", "C5"};
const float freqs[8] = {262, 294, 330, 349, 392, 440, 494, 523};
int note = 0;

// Play a sine wave. The first and last 5 ms fade, so there is no click.
void playTone(float freq, int ms) {
    int total = SAMPLE_RATE * ms / 1000;
    int fade = SAMPLE_RATE * 5 / 1000;

    for (int i = 0; i < total; i++) {
        float level = 1.0;
        if (i < fade)         level = (float)i / fade;
        if (total - i < fade) level = (float)(total - i) / fade;
        int16_t sample = sinf(2 * M_PI * freq * i / SAMPLE_RATE) * level * VOLUME * 32767;

        int16_t frame[2] = {sample, sample};    // left and right
        size_t written;
        i2s_channel_write(tx, frame, sizeof(frame), &written, portMAX_DELAY);
    }
}

// Eight bars, one per note; the chosen one is lit
void show() {
    char text[16];
    snprintf(text, sizeof(text), "%.0f Hz", freqs[note]);

    display.fillScreen(LB_BLACK);
    display.setTextColor(LB_WHITE);
    display.setTextSize(2);
    display.drawString(names[note], 10, 4);
    display.setTextSize(1);
    display.drawString(text, 10, 48);
    for (int i = 0; i < 8; i++) {
        int h = 20 + i * 6;
        display.fillRoundRect(88 + i * 24, 70 - h, 18, h, 4, i == note ? LB_ORANGE : LB_DARKGRAY);
    }
    display.flush();
}

void startSpeaker() {
    i2s_chan_config_t chan = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_1, I2S_ROLE_MASTER);
    chan.auto_clear = true;     // send silence when we have nothing to play
    i2s_new_channel(&chan, &tx, nullptr);

    // 16 kHz, 16 bit, stereo, on our three pins
    i2s_std_config_t cfg = {
        .clk_cfg  = I2S_STD_CLK_DEFAULT_CONFIG(SAMPLE_RATE),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT,
                                                        I2S_SLOT_MODE_STEREO),
        .gpio_cfg = {
            .mclk = I2S_GPIO_UNUSED,
            .bclk = (gpio_num_t)PIN_BCLK,
            .ws   = (gpio_num_t)PIN_LRCLK,
            .dout = (gpio_num_t)PIN_DIN,
            .din  = I2S_GPIO_UNUSED,
            .invert_flags = {false, false, false},
        },
    };
    i2s_channel_init_std_mode(tx, &cfg);
    i2s_channel_enable(tx);
}

void setup() {
    Serial.begin(115200);
    startDisplay(display);
    startSpeaker();
    show();
}

void loop() {
    JogEvent e = readJog();

    if (e == JOG_UP || e == JOG_DOWN) {
        note = constrain(note + (e == JOG_UP ? 1 : -1), 0, 7);
        show();
        playTone(freqs[note], 150);
    }
    if (e == JOG_CENTER) {
        for (note = 0; note < 8; note++) {
            show();
            playTone(freqs[note], 250);
        }
        note = 7;
    }
}
