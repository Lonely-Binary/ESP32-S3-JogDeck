// soundtest.cpp - render every Lucky Reels sound on a computer with the board's synth.
//   c++ -std=c++17 -O2 -I.. tools/soundtest.cpp -o /tmp/lr_snd && /tmp/lr_snd [OUTDIR] [--gains]
// Prints each sound's peak and loudness, writes OUTDIR/<name>.wav, and a whole spin with
// a win (spin.wav) through the real game timing. With --gains it writes ../lr_sfxgain.h:
// the gain that brings each sound's own peak to its target.
#include <stdio.h>
#include <string>
#include <vector>
#include "../lr_synth.h"

static const char *NAMES[SFX_N] = {"lever", "tick", "stop", "tension", "win", "nowin", "coin", "big",
                                   "jackpot", "bet", "menu", "select", "bonus", "free", "empty"};
static const int PARAM[SFX_N] = {0, 1, 2, 6, 6, 0, 3, 0, 0, 2, 0, 0, 0, 0, 0};
// target peak (1 = full scale before the limiter); quick repeated sounds sit lower
static const float TARGET[SFX_N] = {0.95f, 0.45f, 0.95f, 0.9f, 0.9f, 0.85f, 0.6f, 0.9f, 0.9f, 0.85f, 0.7f, 0.85f, 0.9f, 0.9f, 0.85f};

static void wav(const std::string &path, const std::vector<int16_t> &s) {
  FILE *f = fopen(path.c_str(), "wb");
  if (!f) return;
  uint32_t n = s.size() * 2, v;
  fwrite("RIFF", 1, 4, f); v = 36 + n; fwrite(&v, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f);
  v = 16; fwrite(&v, 4, 1, f); uint16_t h = 1; fwrite(&h, 2, 1, f); fwrite(&h, 2, 1, f);
  v = SND_RATE; fwrite(&v, 4, 1, f); v = SND_RATE * 2; fwrite(&v, 4, 1, f);
  h = 2; fwrite(&h, 2, 1, f); h = 16; fwrite(&h, 2, 1, f);
  fwrite("data", 1, 4, f); fwrite(&n, 4, 1, f); fwrite(s.data(), 2, s.size(), f); fclose(f);
}

static void clearVoices() { for (auto &v : vox) v.type = V_OFF; }

// render until quiet; returns peak (pre-limiter) and rms
static void render(std::vector<int16_t> &out, float &peak, float &rms, int maxMs = 4000) {
  float b[SND_BLOCK]; double sq = 0; long n = 0; peak = 0;
  for (int k = 0; k < maxMs * SND_RATE / 1000 / SND_BLOCK; k++) {
    bool any = synthMix(b, SND_BLOCK);
    for (int i = 0; i < SND_BLOCK; i++) {
      peak = fmaxf(peak, fabsf(b[i])); sq += b[i] * b[i]; n++;
      out.push_back(synthOut(b[i]));
    }
    if (!any) break;
  }
  rms = sqrtf(sq / (n ? n : 1));
}

static std::vector<int16_t> spinTrack;
static void hook(int s, int p) { sfxStart(s, p); }

int main(int argc, char **argv) {
  std::string out = argc > 1 ? argv[1] : ".";
  bool gains = argc > 2 && std::string(argv[2]) == "--gains";
  float newGain[SFX_N];
  printf("%-8s %6s %6s  %6s\n", "sound", "gain", "peak", "rms");
  for (int id = 0; id < SFX_N; id++) {
    clearVoices();
    std::vector<int16_t> s; float pk, rms;
    sfxStart(id, PARAM[id]);
    render(s, pk, rms);
    float g = pk > 0 ? SFX_GAIN[id] * TARGET[id] / pk : 1;
    newGain[id] = g;
    printf("%-8s %6.2f %6.3f  %6.3f\n", NAMES[id], SFX_GAIN[id], pk, rms);
    wav(out + "/" + NAMES[id] + ".wav", s);
  }
  // a whole spin through the game, three 7s
  {
    clearVoices();
    Game g; g.sfx = hook; g.begin(0); g.update(0); g.go(SC_GAME);
    for (int r = 0; r < 3; r++) for (int i = 0; i < STRIP_LEN; i++) if (STRIPS[r][i] == S_SEVEN) g.force[r] = i;
    g.press(KEY_DOWN);
    float b[SND_BLOCK], pk = 0; uint32_t t = 0;
    std::vector<int16_t> s;
    for (int k = 0; k < 7 * SND_RATE / SND_BLOCK; k++) {
      t = (uint32_t)((uint64_t)k * SND_BLOCK * 1000 / SND_RATE);
      g.update(t);
      synthMix(b, SND_BLOCK);
      for (int i = 0; i < SND_BLOCK; i++) { pk = fmaxf(pk, fabsf(b[i])); s.push_back(synthOut(b[i])); }
    }
    long knee = 0;
    for (auto v : s) if (abs(v) > 0.8f * 32000) knee++;
    printf("whole spin + big win: peak %.2f, %.2f %% of samples in the soft knee\n", pk, 100.0 * knee / s.size());
    wav(out + "/spin.wav", s);
  }
  if (gains) {
    FILE *f = fopen("lr_sfxgain.h", "w");
    fprintf(f, "// made by tools/soundtest.cpp --gains: each sound's own peak to its target\n");
    fprintf(f, "static const float SFX_GAIN[SFX_N] = {");
    for (int i = 0; i < SFX_N; i++) fprintf(f, "%s%.2ff", i ? ", " : "", newGain[i]);
    fprintf(f, "};\n");
    fclose(f);
    printf("wrote lr_sfxgain.h\n");
  }
  return 0;
}
