// sound.h - Oracle's sounds, made once at start as small WAVs in memory.
// They go into the speaker's queue, so nothing here waits.
#pragma once
#include <LonelyBinaryJogDeck.h>
#include "oracle_game.h"

// ── Sounds, made once at start as small WAVs in memory (16 kHz, 16-bit mono) ──
#define SR 16000
struct Wav { uint8_t *data = nullptr; size_t bytes = 0; };
static Wav wTick[3], wClack[2], wChordMaj, wChordMin, wWhoosh;
static bool soundOn = true;

static Wav makeWav(const float *s, int n, float peak) {
  Wav w;
  w.bytes = 44 + n * 2;
  w.data = (uint8_t *)ps_malloc(w.bytes);
  if (!w.data) { w.bytes = 0; return w; }
  uint8_t *h = w.data;
  auto u32 = [](uint8_t *p, uint32_t v) { p[0] = v; p[1] = v >> 8; p[2] = v >> 16; p[3] = v >> 24; };
  auto u16 = [](uint8_t *p, uint16_t v) { p[0] = v; p[1] = v >> 8; };
  memcpy(h, "RIFF", 4); u32(h + 4, w.bytes - 8); memcpy(h + 8, "WAVEfmt ", 8);
  u32(h + 16, 16); u16(h + 20, 1); u16(h + 22, 1); u32(h + 24, SR); u32(h + 28, SR * 2); u16(h + 32, 2); u16(h + 34, 16);
  memcpy(h + 36, "data", 4); u32(h + 40, n * 2);
  float m = 0;
  for (int i = 0; i < n; i++) m = fmaxf(m, fabsf(s[i]));
  float k = m > 0 ? peak * 32767 / m : 0;
  for (int i = 0; i < n; i++) { int16_t v = (int16_t)(s[i] * k); u16(h + 44 + i * 2, (uint16_t)v); }
  return w;
}
// Square wave 1.9 kHz (x pitch) falling to 0.7 kHz in 25 ms, dying away in 35 ms
static Wav makeTick(float pitch) {
  const int n = SR * 40 / 1000;
  static float s[SR * 40 / 1000];
  float ph = 0, f0 = 1900 * pitch, f1 = 700;
  for (int i = 0; i < n; i++) {
    float t = (float)i / SR;
    float f = t < 0.025f ? f0 * powf(f1 / f0, t / 0.025f) : f1;
    ph += f / SR;
    float g = t < 0.035f ? 0.18f * powf(0.001f / 0.18f, t / 0.035f) : 0;
    s[i] = (fmodf(ph, 1) < 0.5f ? 1 : -1) * g;
  }
  return makeWav(s, n, 0.7f);
}
// A short knock: noise through a band-pass, dying in a few ms
static Wav makeClack(float fc) {
  const int n = SR * 40 / 1000;
  static float s[SR * 40 / 1000];
  float w0 = 2 * M_PI * fc / SR, al = sinf(w0) / (2 * 4), cs = cosf(w0);
  float b0 = al, b2 = -al, a0 = 1 + al, a1 = -2 * cs, a2 = 1 - al;
  float x1 = 0, x2 = 0, y1 = 0, y2 = 0;
  for (int i = 0; i < n; i++) {
    float x = (frand() * 2 - 1) * expf(-(float)i / (SR * 0.006f));
    float y = (b0 * x + b2 * x2 - a1 * y1 - a2 * y2) / a0;
    x2 = x1; x1 = x; y2 = y1; y1 = y;
    s[i] = y;
  }
  return makeWav(s, n, 0.8f);
}
// Four triangle notes, one every 60 ms, each ringing for 0.9 s
static Wav makeChord(bool minor) {
  const int n = SR * 11 / 10;
  float *s = (float *)ps_malloc(n * sizeof(float));
  if (!s) return Wav();
  const float maj[4] = {523.3f, 659.3f, 784.0f, 1046.5f}, mi[4] = {220.0f, 261.6f, 329.6f, 440.0f};
  const float *f = minor ? mi : maj;
  for (int i = 0; i < n; i++) {
    float t = (float)i / SR, v = 0;
    for (int k = 0; k < 4; k++) {
      float tk = t - k * 0.06f;
      if (tk < 0) continue;
      float g = tk < 0.01f ? 0.12f * tk / 0.01f : (tk < 0.9f ? 0.12f * powf(0.001f / 0.12f, (tk - 0.01f) / 0.89f) : 0);
      float ph = fmodf(tk * f[k], 1);
      v += (ph < 0.5f ? 4 * ph - 1 : 3 - 4 * ph) * g;
    }
    s[i] = v;
  }
  Wav w = makeWav(s, n, 0.8f);
  free(s);
  return w;
}
// Air: noise in a soft hump, high-passed
static Wav makeWhoosh() {
  const int n = SR * 18 / 100;
  static float s[SR * 18 / 100];
  float rc = 1 / (2 * M_PI * 2000), dt = 1.0f / SR, a = rc / (rc + dt), px = 0, py = 0;
  for (int i = 0; i < n; i++) {
    float x = (frand() * 2 - 1) * sinf(M_PI * i / n);
    float y = a * (py + x - px);
    px = x; py = y; s[i] = y;
  }
  return makeWav(s, n, 0.5f);
}
static void makeSounds() {
  wTick[0] = makeTick(1); wTick[1] = makeTick(0.8f); wTick[2] = makeTick(1.2f);
  wClack[0] = makeClack(1100); wClack[1] = makeClack(1600);
  wChordMaj = makeChord(false); wChordMin = makeChord(true); wWhoosh = makeWhoosh();
}
static void play(const Wav &w, bool cut) {
  if (!soundOn || !w.bytes) return;
  if (cut) JogDeck.speaker.stop();
  JogDeck.speaker.playWav(w.data, w.bytes);
}
static uint32_t ticks = 0;
void sfxTick(float pitch) { ticks++; play(wTick[pitch < 0.9f ? 1 : pitch > 1.1f ? 2 : 0], JogDeck.speaker.playing()); }
void sfxClack() { play(wClack[oRandom() & 1], false); }
void sfxChord(bool minor) { play(minor ? wChordMin : wChordMaj, true); }
void sfxWhoosh() { play(wWhoosh, true); }

