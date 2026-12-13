// lr_synth.h - the Lucky Reels synth in plain C++ (no Arduino): voices, the sound of every
// game event, and the mixer. lr_sound.h runs it in a task on the board; tools/soundtest.cpp
// renders every sound on a computer to measure its level and write WAVs.
#pragma once
#include <stdint.h>
#include <math.h>
#include "lr_game.h"

// Each sound is scaled so it peaks near full scale on its own (measured with
// tools/soundtest.cpp); ticks and coins stay quieter, they come in fast runs.
#define SFX_N 15
#include "lr_sfxgain.h"
static float sfxGain = 1;

#define SND_RATE   32000
#define SND_BLOCK  256           // 8 ms
#define SND_VOICES 20

enum VType : uint8_t { V_OFF, V_SQUARE, V_TRI, V_SINE, V_NOISE };
struct Voice {
  VType type = V_OFF;
  uint8_t group = 0;             // 1 = tension beeps (cut when reel 3 lands)
  int32_t wait = 0;              // samples before it starts
  int32_t len = 0, pos = 0;      // samples
  float f0 = 0, f1 = 0;          // frequency from f0 to f1 (exponential)
  float amp = 0, decay = 0;      // amplitude, and e-folding time in samples (0 = flat)
  float ph = 0;
  float fNow = 0, fMul = 1, gNow = 0, gMul = 1;          // per-sample steps (no pow/exp per sample)
  float b0 = 0, b2 = 0, a1 = 0, a2 = 0, x1 = 0, x2 = 0, y1 = 0, y2 = 0;   // band-pass for noise
};

static Voice vox[SND_VOICES];
static uint32_t sndSeed = 22222;

static inline float frnd() { sndSeed ^= sndSeed << 13; sndSeed ^= sndSeed >> 17; sndSeed ^= sndSeed << 5; return (sndSeed & 0xFFFF) / 32768.0f - 1; }

static Voice *voice(VType t, float startMs, float ms, float f0, float f1, float amp, float decayMs) {
  int best = -1;
  for (int i = 0; i < SND_VOICES; i++) if (vox[i].type == V_OFF) { best = i; break; }
  if (best < 0) {                       // steal the one closest to its end
    int32_t left = 0x7FFFFFFF;
    for (int i = 0; i < SND_VOICES; i++) { int32_t l = vox[i].len - vox[i].pos; if (l < left) { left = l; best = i; } }
  }
  Voice &v = vox[best];
  v = Voice();
  v.type = t;
  v.wait = (int32_t)(startMs * SND_RATE / 1000);
  v.len = (int32_t)(ms * SND_RATE / 1000);
  amp *= sfxGain;
  v.f0 = f0; v.f1 = f1; v.amp = amp;
  v.decay = decayMs > 0 ? decayMs * SND_RATE / 1000 : 0;
  v.fNow = f0; v.fMul = (f1 > 0 && f1 != f0 && v.len > 0) ? powf(f1 / f0, 1.0f / v.len) : 1;
  v.gNow = amp; v.gMul = v.decay > 0 ? expf(-1.0f / v.decay) : 1;
  if (t == V_NOISE) {                   // band-pass at f0, Q 3
    float w0 = 2 * M_PI * f0 / SND_RATE, al = sinf(w0) / (2 * 3.0f), cs = cosf(w0), a0 = 1 + al;
    v.b0 = al / a0; v.b2 = -al / a0; v.a1 = -2 * cs / a0; v.a2 = (1 - al) / a0;
  }
  return &v;
}

static const float NOTE_C5 = 523.25f;
static float note(int semis) { return NOTE_C5 * powf(2, semis / 12.0f); }

// A melody: semitones from C5 (99 = rest), each `ms` long
static void tune(float at, const int8_t *n, int count, float ms, float amp, VType t = V_SQUARE, int octave = 0) {
  for (int i = 0; i < count; i++, at += ms) {
    if (n[i] == 99) continue;
    float f = note(n[i] + octave * 12);
    voice(t, at, ms * 0.95f, f, f, amp, ms * 0.9f);
  }
}

static void sfxStart(int id, int p) {
  sfxGain = id >= 0 && id < SFX_N ? SFX_GAIN[id] : 1;
  switch (id) {
    case SFX_LEVER:            // ratchet, clunk at the bottom, spring back
      for (int i = 0; i < 3; i++) voice(V_NOISE, i * 38, 12, 2600 - i * 300, 0, 0.9f, 3);
      voice(V_SINE, 118, 70, 130, 60, 0.9f, 25);
      voice(V_NOISE, 118, 10, 900, 0, 1.0f, 3);
      voice(V_TRI, 190, 140, 260, 620, 0.18f, 60);
      break;
    case SFX_TICK:             // a symbol passing the line
      voice(V_NOISE, 0, 6, 1700 + p * 450, 0, 0.35f, 1.6f);
      break;
    case SFX_STOP: {           // the reel lands: thump + click, a little higher each reel
      float k = 1 + p * 0.14f;
      voice(V_SINE, 0, 110, 170 * k, 70 * k, 1.0f, 40);
      voice(V_NOISE, 0, 14, 3200 * k, 0, 1.0f, 2.5f);
      voice(V_SQUARE, 0, 30, 220 * k, 220 * k, 0.12f, 10);
      if (p == 2) for (int i = 0; i < SND_VOICES; i++) if (vox[i].group == 1) vox[i].type = V_OFF;
      break;
    }
    case SFX_TENSION:          // rising heartbeat while reel 3 keeps everyone waiting
      for (int i = 0; i < 12; i++) {
        float f = 330 * powf(2, i / 11.0f);
        Voice *v = voice(V_SQUARE, i * 130, 55, f, f, 0.16f + i * 0.012f, 30); v->group = 1;
        v = voice(V_SINE, i * 130, 60, 90, 60, 0.35f, 25); v->group = 1;
      }
      break;
    case SFX_WIN: {            // short rising arpeggio, longer for bigger wins
      static const int8_t a[] = {0, 4, 7, 12, 16};
      int n = p >= 6 ? 5 : 4;
      tune(0, a, n, 70, 0.28f);
      tune(0, a, n, 70, 0.10f, V_TRI, -1);
      break;
    }
    case SFX_NOWIN:
      voice(V_TRI, 0, 110, 330, 320, 0.22f, 60);
      voice(V_TRI, 120, 180, 247, 230, 0.22f, 80);
      break;
    case SFX_COIN:             // the counter clicking up
      voice(V_SQUARE, 0, 28, 1900 + (p % 5) * 90, 2500, 0.12f, 12);
      voice(V_NOISE, 0, 8, 5200, 0, 0.3f, 2);
      break;
    case SFX_BIG: {            // fanfare, about 2 s
      static const int8_t m[] = {0, 4, 7, 12, 99, 7, 12, 16, 19, 99, 24, 24, 24, 99};
      static const int8_t b[] = {-12, -12, -5, -5, -8, -8, -5, -5};
      tune(0, m, sizeof m, 110, 0.30f);
      tune(0, b, sizeof b, 190, 0.18f, V_TRI, -1);
      break;
    }
    case SFX_JACKPOT: {        // the big one: trill, fanfare, bell
      static const int8_t tr[] = {12, 16, 12, 16, 12, 16, 12, 16};
      static const int8_t m[] = {0, 4, 7, 12, 7, 12, 16, 19, 16, 19, 24, 99, 24, 99, 24, 24};
      static const int8_t b[] = {-12, -5, -12, -5, -8, -1, -8, -1, -12, -12};
      tune(0, tr, sizeof tr, 50, 0.20f);
      tune(400, m, sizeof m, 110, 0.30f);
      tune(400, b, sizeof b, 176, 0.18f, V_TRI, -1);
      voice(V_SINE, 2160, 600, note(24), note(24), 0.35f, 250);
      break;
    }
    case SFX_BET:
      voice(V_SQUARE, 0, 45, 500 + 220 * p, 520 + 220 * p, 0.2f, 25);
      break;
    case SFX_MENU:
      voice(V_SQUARE, 0, 18, 1200, 1100, 0.14f, 8);
      break;
    case SFX_SELECT:
      voice(V_SQUARE, 0, 40, 880, 880, 0.18f, 25);
      voice(V_SQUARE, 45, 60, 1320, 1320, 0.18f, 35);
      break;
    case SFX_BONUS: {
      static const int8_t a[] = {0, 4, 7, 12, 16, 19, 24};
      tune(0, a, sizeof a, 60, 0.25f);
      break;
    }
    case SFX_FREE: {
      static const int8_t a[] = {7, 12, 16};
      tune(0, a, sizeof a, 80, 0.22f);
      break;
    }
    case SFX_EMPTY:
      voice(V_SQUARE, 0, 140, 150, 120, 0.2f, 70);
      break;
  }
}


// Mix one block of all voices into out[] (-1..1 is full scale, before the limiter).
// Returns false when nothing is playing.
static bool synthMix(float *out, int n) {
  for (int i = 0; i < n; i++) out[i] = 0;
  bool any = false;
  for (int k = 0; k < SND_VOICES; k++) {
    Voice &v = vox[k];
    if (v.type == V_OFF) continue;
    any = true;
    for (int i = 0; i < n; i++) {
      if (v.wait > 0) { v.wait--; continue; }
      if (v.pos >= v.len) { v.type = V_OFF; break; }
      float f = v.fNow, g = v.gNow;
      v.fNow *= v.fMul; v.gNow *= v.gMul;
      if (v.pos < 48) g *= v.pos * (1 / 48.0f);                 // no clicks at the start
      int32_t tail = v.len - v.pos;
      if (tail < 96) g *= tail * (1 / 96.0f);                     // ...or at the end
      float s;
      switch (v.type) {
        case V_SQUARE: v.ph += f / SND_RATE; v.ph -= (int)v.ph; s = v.ph < 0.5f ? 0.6f : -0.6f; break;
        case V_TRI:    v.ph += f / SND_RATE; v.ph -= (int)v.ph; s = v.ph < 0.5f ? 4 * v.ph - 1 : 3 - 4 * v.ph; break;
        case V_SINE:   v.ph += f / SND_RATE; v.ph -= (int)v.ph; { float x = v.ph * 2 - 1; s = -4 * x * (1 - fabsf(x)); } break;
        default: {
          float x = frnd();
          float y = v.b0 * x + v.b2 * v.x2 - v.a1 * v.y1 - v.a2 * v.y2;
          v.x2 = v.x1; v.x1 = x; v.y2 = v.y1; v.y1 = y;
          s = y * 3.0f;
        }
      }
      out[i] += s * g;
      v.pos++;
    }
  }
  return any;
}

// Full-scale int16 with a soft knee: straight up to 0.8, then bends towards 1, never clips.
static inline int16_t synthOut(float s) {
  float a = fabsf(s);
  if (a > 0.8f) { float x = (a - 0.8f) / 0.2f; a = 0.8f + 0.2f * x / (1 + x); }
  return (int16_t)((s < 0 ? -a : a) * 32000);
}
