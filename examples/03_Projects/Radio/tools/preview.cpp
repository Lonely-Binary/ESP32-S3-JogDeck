// Save Radio's screens as pictures, on a computer, without the board: the same
// Screen.cpp and Chinese.cpp the radio runs, fed with made-up sound.
//
//   c++ -std=c++17 -O2 -I.. tools/preview.cpp Screen.cpp Chinese.cpp -o /tmp/radio_preview
//   /tmp/radio_preview out/
//
// Writes one .ppm per picture (284 x 76, RGB565 as the screen gets it).
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include "../Screen.h"

static uint16_t fb[SCREEN_W * SCREEN_H];

static void save(const std::string &path) {
    FILE *f = fopen(path.c_str(), "wb");
    if (!f) return;
    fprintf(f, "P6\n%d %d\n255\n", SCREEN_W, SCREEN_H);
    for (int i = 0; i < SCREEN_W * SCREEN_H; i++) {
        uint16_t c = fb[i];
        uint8_t r = (c >> 11) & 31, g = (c >> 5) & 63, b = c & 31;
        uint8_t px[3] = {(uint8_t)(r << 3 | r >> 2), (uint8_t)(g << 2 | g >> 4), (uint8_t)(b << 3 | b >> 2)};
        fwrite(px, 1, 3, f);
    }
    fclose(f);
}

// Music-like sound: strong bass, a falling slope, beats, and wobble per band.
// loud: 0 - 1, roughly how full the columns are.
static void sound(View &v, uint32_t ms, float loud) {
    float beat = expf(-(float)(ms % 500) / 140.0f);            // 120 bpm
    for (int b = 0; b < 24; b++) {
        float slope = 1.0f - b / 30.0f;
        float wob = 0.5f + 0.5f * sinf(ms * 0.0031f * (1 + b * 0.37f) + b * 1.7f);
        float x = loud * (0.55f * slope + 0.3f * wob * slope + (b < 5 ? 0.35f * beat : 0.1f * beat));
        v.fine[b] = x < 0 ? 0 : x > 1 ? 1 : x;
    }
    for (int b = 0; b < 12; b++) v.bands[b] = (v.fine[2 * b] + v.fine[2 * b + 1]) * 4;
}

int main(int argc, char **argv) {
    std::string dir = argc > 1 ? argv[1] : "./";
    View v = {};
    v.channel = 6; v.channels = 12; v.wifiBars = 3; v.battery = 80;
    v.name = "NIGHT OWL JAZZ"; v.genre = "JAZZ"; v.color = 0x7CF5D0;
    v.track = "MILES DAVIS - SO WHAT"; v.clock = "23:47"; v.date = "WED 17 DEC"; v.ip = "192.168.1.247";
    v.volume = 40; v.connectWord = "BUFFERING";

    struct { const char *file; float loud; uint32_t color; const char *genre; } nights[] = {
        {"night_quiet", 0.35f, 0x7CF5D0, "JAZZ"},
        {"night_medium", 0.7f, 0xA99BFF, "ELECTRONIC"},
        {"night_loud", 1.0f, 0xFF8AD8, "DISCO"},
        {"night_lofi_medium", 0.65f, 0xF5C77C, "LOFI"},
    };
    for (auto &n : nights) {
        v.mode = MODE_NIGHT; v.color = n.color; v.genre = n.genre;
        for (uint32_t ms = 100000; ms <= 104000; ms += 50) {      // 4 s at 20 frames a second
            v.ms = ms;
            sound(v, ms, n.loud);
            drawScreen(v, fb);
        }
        save(dir + n.file + ".ppm");
    }
    v.mode = MODE_NIGHT; v.clock = "--:--"; v.date = "";
    sound(v, 100000, 0.5f);
    v.ms = 104050; drawScreen(v, fb); save(dir + "night_no_clock.ppm");
    v.clock = "23:47"; v.date = "WED 17 DEC";

    // Chinese
    v.mode = MODE_PLAY; v.color = 0xF2E6C8; v.genre = "CLASSICAL"; v.ms = 100000;
    v.name = "香港電台第一台"; v.track = "陳奕迅 - 富士山下";
    sound(v, v.ms, 0.6f);
    drawScreen(v, fb); save(dir + "play_chinese_hk.ppm");
    v.name = "蜻蜓FM 音乐台"; v.track = "周杰伦 - 晴天 (LIVE)"; v.color = 0xA99BFF; v.genre = "POP";
    drawScreen(v, fb); save(dir + "play_chinese_mixed.ppm");
    v.mode = MODE_TUNE; v.progress = 0.45f; v.cursorFrom = 60; v.direction = 1;
    drawScreen(v, fb); save(dir + "tune_chinese.ppm");
    v.mode = MODE_NIGHT;
    for (uint32_t ms = 100000; ms <= 103000; ms += 50) { v.ms = ms; sound(v, ms, 0.7f); drawScreen(v, fb); }
    save(dir + "night_chinese_station.ppm");
    v.mode = MODE_PLAY; v.name = "NIGHT OWL JAZZ"; v.color = 0x7CF5D0; v.genre = "JAZZ";
    v.track = "MILES DAVIS - SO WHAT";
    drawScreen(v, fb); save(dir + "play_latin.ppm");
    return 0;
}
