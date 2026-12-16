// Memento's sounds - see Sounds.h
//
// Every sound is a bell made of sine waves: a soft 15 ms start, the note with a
// little of its octave and twelfth that die away sooner, and a long fade. Each is
// scaled to its own quiet peak, so none of them is sharp.
#include "Sounds.h"

#include <math.h>
#include <string.h>

static const float PI2 = 6.2831853f;

struct Spec { float seconds, peak; };
static const Spec SPEC[SND_COUNT] = {
  {3.6f, 0.30f},    // SND_MILESTONE
  {1.8f, 0.24f},    // SND_MORNING
  {2.2f, 0.20f},    // SND_EVENING
  {1.4f, 0.14f},    // SND_SOFT
  {0.6f, 0.18f},    // SND_BLIP
};

static size_t samples(int id) { return (size_t)(SPEC[id].seconds * SND_RATE); }
size_t soundBytes(int id) { return id < 0 || id >= SND_COUNT ? 0 : 44 + samples(id) * 2; }

static float bell(float t, float hz, float decay) {
  if (t < 0) return 0;
  float attack = t < 0.015f ? sinf(t / 0.015f * 1.5707963f) : 1;
  attack *= attack;
  return attack * expf(-t / decay) *
         (sinf(PI2 * hz * t) + 0.18f * sinf(PI2 * 2.0f * hz * t) * expf(-t / 0.25f) +
          0.05f * sinf(PI2 * 3.0f * hz * t) * expf(-t / 0.12f));
}

static float tailFade(size_t i, size_t n) {   // the last 60 ms fade to nothing
  size_t f = SND_RATE * 6 / 100;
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

  float top = 1e-6f;
  for (int pass = 0; pass < 2; pass++) {      // first find the loudest point, then scale to the peak
    float scale = SPEC[id].peak / top;
    for (size_t i = 0; i < n; i++) {
      float t = (float)i / SND_RATE, v = 0;
      switch (id) {
        case SND_MILESTONE:    // C5, E5, G5, C6: a C major chord laid out slowly
          v = bell(t, 523.25f, 0.9f) + 0.85f * bell(t - 0.28f, 659.25f, 0.9f) +
              0.75f * bell(t - 0.56f, 783.99f, 1.0f) + 0.7f * bell(t - 0.84f, 1046.5f, 1.2f);
          break;
        case SND_MORNING:      // A5 and E6 together, like a small glass bell
          v = bell(t, 880.0f, 0.6f) + 0.35f * bell(t - 0.02f, 1318.5f, 0.45f);
          break;
        case SND_EVENING:      // G4 then C4, slow and low
          v = bell(t, 392.0f, 0.8f) + 0.8f * bell(t - 0.35f, 261.63f, 1.0f);
          break;
        case SND_SOFT:         // one quiet E5
          v = bell(t, 659.25f, 0.5f);
          break;
        case SND_BLIP:
          v = bell(t, 880.0f, 0.18f);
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
}
