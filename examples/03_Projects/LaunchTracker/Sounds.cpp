// LaunchTracker's sounds - see Sounds.h
//
// Every sound is made of sine waves (no square waves) with a smooth start and
// a long fade, then scaled to its own peak level, so none of them is harsh:
// the alerts are bell-like notes, the ticks short muffled taps, the liftoff a
// rumble of filtered noise.
#include "Sounds.h"

#include <math.h>
#include <string.h>

static const float PI2 = 6.2831853f;

struct Spec { float seconds, peak; };
static const Spec SPEC[SND_COUNT] = {
  {1.9f, 0.34f},    // SND_ALERT_NEAR
  {1.5f, 0.20f},    // SND_ALERT_FAR: quieter than the 10-minute one
  {0.045f, 0.16f},  // SND_TICK
  {0.07f, 0.28f},   // SND_TICK_LAST
  {2.8f, 0.50f},    // SND_LIFTOFF
  {0.35f, 0.22f},   // SND_BLIP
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
  uint32_t seed = 0x2545F491u + id;
  float lp1 = 0, lp2 = 0, lp3 = 0, top = 1e-6f;
  for (int pass = 0; pass < 2; pass++) {
    float scale = SPEC[id].peak / top;
    seed = 0x2545F491u + id;
    lp1 = lp2 = lp3 = 0;
    for (size_t i = 0; i < n; i++) {
      float t = (float)i / SND_RATE, v = 0;
      seed = seed * 1664525u + 1013904223u;
      float noise = (float)(int32_t)(seed >> 8 << 8) / 2147483648.0f;
      switch (id) {
        case SND_ALERT_NEAR:   // E5, A5, C#6: an A major arpeggio going up, 0.16 s apart
          v = bell(t, 659.25f, 0.55f) + 0.9f * bell(t - 0.16f, 880.0f, 0.55f) + 0.8f * bell(t - 0.32f, 1108.73f, 0.7f);
          break;
        case SND_ALERT_FAR:    // C5 then E5, slower and lower
          v = bell(t, 523.25f, 0.55f) + 0.85f * bell(t - 0.22f, 659.25f, 0.6f);
          break;
        case SND_TICK:         // a muffled tap: low-passed noise and a short low tone
          lp1 += 0.25f * (noise - lp1);
          lp2 += 0.12f * (lp1 - lp2);
          v = lp2 * expf(-t / 0.005f) * 3.0f + sinf(PI2 * 380 * t) * expf(-t / 0.008f) * 0.5f;
          break;
        case SND_TICK_LAST:    // a soft wooden knock
          lp1 += 0.3f * (noise - lp1);
          v = (sinf(PI2 * 560 * t) * 0.7f + sinf(PI2 * 1400 * t) * 0.18f) * expf(-t / 0.014f)
            + lp1 * expf(-t / 0.002f) * 0.4f;
          break;
        case SND_LIFTOFF: {    // deep noise through three low-pass steps, under two low tones
          lp1 += 0.10f * (noise - lp1);           // about 300 Hz: low, but a small speaker still plays it
          lp2 += 0.10f * (lp1 - lp2);
          lp3 += 0.13f * (lp2 - lp3);
          float rumbleV = lp3 * 5.0f + 0.22f * sinf(PI2 * 98 * t + 0.8f * sinf(PI2 * 0.7f * t))
                        + 0.16f * sinf(PI2 * 147 * t) * (0.6f + 0.4f * sinf(PI2 * 3.1f * t));
          float env = t < 0.9f ? sinf(t / 0.9f * 1.5707963f) : t < 1.6f ? 1 : cosf((t - 1.6f) / 1.2f * 1.5707963f);
          v = rumbleV * env * env;
          break;
        }
        case SND_BLIP:
          v = bell(t, 880.0f, 0.12f);
          break;
      }
      if (id == SND_TICK || id == SND_TICK_LAST) v *= t < 0.0015f ? t / 0.0015f : 1;   // no snap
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
