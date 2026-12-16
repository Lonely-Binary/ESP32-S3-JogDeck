// Cosmos' sounds - see Sounds.h
//
// Every sound is made of sine waves (no square waves) with a smooth start and
// a long fade, then scaled to its own peak level, so none of them is harsh.
#include "Sounds.h"

#include <math.h>
#include <string.h>

static const float PI2 = 6.2831853f;

struct Spec { float seconds, peak; };
static const Spec SPEC[SND_COUNT] = {
  {2.2f, 0.30f},    // SND_REMIND
  {0.75f, 0.24f},   // SND_RIGHT
  {0.7f, 0.16f},    // SND_WRONG
  {0.04f, 0.07f},   // SND_TICK
  {1.1f, 0.20f},    // SND_SPARKLE
  {0.35f, 0.20f},   // SND_BLIP
};

static size_t samples(int id) { return (size_t)(SPEC[id].seconds * SND_RATE); }
size_t soundBytes(int id) { return id < 0 || id >= SND_COUNT ? 0 : 44 + samples(id) * 2; }

// One bell note starting at 0: a soft attack, the fundamental with a little of
// the octave and the twelfth, which die away faster than the note itself
static float bell(float t, float hz, float decay) {
  if (t < 0) return 0;
  float attack = t < 0.012f ? sinf(t / 0.012f * 1.5707963f) : 1;
  attack *= attack;
  return attack * expf(-t / decay) *
         (sinf(PI2 * hz * t) + 0.22f * sinf(PI2 * 2.0f * hz * t) * expf(-t / 0.18f) +
          0.06f * sinf(PI2 * 3.0f * hz * t) * expf(-t / 0.09f));
}
// A rounder note (no overtones), for the soft ones
static float soft(float t, float hz, float decay) {
  if (t < 0) return 0;
  float attack = t < 0.025f ? sinf(t / 0.025f * 1.5707963f) : 1;
  return attack * attack * expf(-t / decay) * sinf(PI2 * hz * t);
}

// A gentle ending for the last 30 ms, so nothing is cut off with a click
static float tailFade(size_t i, size_t n) {
  size_t f = SND_RATE * 3 / 100;
  return i + f >= n ? (float)(n - i) / f : 1;
}

static void put32(uint8_t *p, uint32_t v) { p[0] = v; p[1] = v >> 8; p[2] = v >> 16; p[3] = v >> 24; }
static void put16(uint8_t *p, uint16_t v) { p[0] = v; p[1] = v >> 8; }

void makeSound(int id, uint8_t *wav) {
  if (id < 0 || id >= SND_COUNT) return;
  size_t n = samples(id);
  memcpy(wav, "RIFF", 4); put32(wav + 4, 36 + n * 2); memcpy(wav + 8, "WAVEfmt ", 8);
  put32(wav + 16, 16); put16(wav + 20, 1); put16(wav + 22, 1); put32(wav + 24, SND_RATE);
  put32(wav + 28, SND_RATE * 2); put16(wav + 32, 2); put16(wav + 34, 16);
  memcpy(wav + 36, "data", 4); put32(wav + 40, n * 2);
  int16_t *out = (int16_t *)(wav + 44);

  // made twice: the first pass finds the loudest point, the second scales to the peak
  float top = 1e-6f;
  for (int pass = 0; pass < 2; pass++) {
    float scale = SPEC[id].peak / top;
    for (size_t i = 0; i < n; i++) {
      float t = (float)i / SND_RATE, v = 0;
      switch (id) {
        case SND_REMIND:   // G5, E5, C5: a falling C major chime, 0.26 s apart, ringing on
          v = bell(t, 783.99f, 0.7f) + 0.9f * bell(t - 0.26f, 659.25f, 0.75f) + 0.85f * bell(t - 0.52f, 523.25f, 0.9f);
          break;
        case SND_RIGHT:    // E5 then A5
          v = bell(t, 659.25f, 0.28f) + bell(t - 0.11f, 880.0f, 0.35f);
          break;
        case SND_WRONG:    // A4 then F4, round and quiet
          v = soft(t, 440.0f, 0.2f) + 0.9f * soft(t - 0.14f, 349.23f, 0.28f);
          break;
        case SND_TICK:     // a tiny tap: a high soft tone dying in a few milliseconds
          v = sinf(PI2 * 1800 * t) * expf(-t / 0.006f) * (t < 0.001f ? t / 0.001f : 1);
          break;
        case SND_SPARKLE:  // C6 E6 G6 C7, quick and light
          v = bell(t, 1046.5f, 0.3f) + 0.8f * bell(t - 0.07f, 1318.5f, 0.3f) + 0.7f * bell(t - 0.14f, 1568.0f, 0.3f) +
              0.6f * bell(t - 0.21f, 2093.0f, 0.4f);
          break;
        case SND_BLIP:
          v = bell(t, 880.0f, 0.12f);
          break;
      }
      v *= tailFade(i, n);
      if (pass == 0) { float a = fabsf(v); if (a > top) top = a; }
      else {
        float s = v * scale * 32767;
        out[i] = (int16_t)(s > 32767 ? 32767 : s < -32767 ? -32767 : s);
      }
    }
  }
  // the WAV is little-endian; the ESP32 and a Mac both are, so out[] is already right
}
