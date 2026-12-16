// MacDeck's sounds - see Sounds.h
#include "Sounds.h"

#include <math.h>
#include <string.h>

static const float PI2 = 6.2831853f;

struct Spec { float seconds, peak; };
static const Spec SPEC[SND_COUNT] = {
  {0.70f, 0.20f},   // SND_DONE
  {0.40f, 0.16f},   // SND_FAIL
  {1.40f, 0.24f},   // SND_ALERT
  {1.70f, 0.26f},   // SND_ALERT_RED
  {1.20f, 0.22f},   // SND_PAIRED
  {0.05f, 0.12f},   // SND_TICK
};

static size_t samples(int id) { return (size_t)(SPEC[id].seconds * SND_RATE); }
size_t soundBytes(int id) { return id < 0 || id >= SND_COUNT ? 0 : 44 + samples(id) * 2; }

// one soft bell note from t = 0: a smooth attack, the fundamental with a little
// octave that dies away sooner
static float bell(float t, float hz, float decay) {
  if (t < 0) return 0;
  float attack = t < 0.015f ? sinf(t / 0.015f * 1.5707963f) : 1;
  attack *= attack;
  return attack * expf(-t / decay) * (sinf(PI2 * hz * t) + 0.18f * sinf(PI2 * 2 * hz * t) * expf(-t / 0.15f));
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
  float top = 1e-6f;
  for (int pass = 0; pass < 2; pass++) {       // first find the loudest point, then scale to the peak
    float scale = SPEC[id].peak / top;
    for (size_t i = 0; i < n; i++) {
      float t = (float)i / SND_RATE, v = 0;
      switch (id) {
        case SND_DONE: v = bell(t, 784.0f, 0.22f) + 0.8f * bell(t - 0.09f, 1046.5f, 0.28f); break;   // G5, C6
        case SND_FAIL: v = bell(t, 330.0f, 0.12f); break;                                            // E4
        case SND_ALERT: v = bell(t, 659.25f, 0.45f) + 0.85f * bell(t - 0.22f, 880.0f, 0.5f); break;   // E5, A5
        case SND_ALERT_RED:                                                                          // A5, F5, D5
          v = bell(t, 880.0f, 0.4f) + 0.9f * bell(t - 0.2f, 698.46f, 0.4f) + 0.85f * bell(t - 0.4f, 587.33f, 0.55f);
          break;
        case SND_PAIRED:                                                                             // C5 E5 G5 C6
          v = bell(t, 523.25f, 0.4f) + 0.9f * bell(t - 0.1f, 659.25f, 0.4f) + 0.85f * bell(t - 0.2f, 784.0f, 0.4f) +
              0.8f * bell(t - 0.3f, 1046.5f, 0.5f);
          break;
        case SND_TICK: v = sinf(PI2 * 520 * t) * expf(-t / 0.01f) * (t < 0.002f ? t / 0.002f : 1); break;
      }
      size_t f = SND_RATE * 3 / 100;           // a gentle ending for the last 30 ms
      if (i + f >= n) v *= (float)(n - i) / f;
      if (pass == 0) { if (fabsf(v) > top) top = fabsf(v); }
      else {
        float s = v * scale * 32767;
        out[i] = (int16_t)(s > 32767 ? 32767 : s < -32767 ? -32767 : s);
      }
    }
  }
}
