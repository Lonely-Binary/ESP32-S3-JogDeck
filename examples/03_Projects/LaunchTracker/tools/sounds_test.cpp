// Writes LaunchTracker's sounds to .wav files, to listen to on a computer:
//   c++ -std=c++17 -I. tools/sounds_test.cpp Sounds.cpp -o /tmp/lt_sounds && /tmp/lt_sounds out/
#include <stdio.h>
#include <stdlib.h>
#include <string>

#include "../Sounds.h"

int main(int argc, char **argv) {
  std::string dir = argc > 1 ? argv[1] : ".";
  static const char *NAMES[SND_COUNT] = {"alert_10min", "alert_1hour", "tick", "tick_last3", "liftoff", "blip"};
  for (int i = 0; i < SND_COUNT; i++) {
    size_t n = soundBytes(i);
    uint8_t *w = (uint8_t *)malloc(n);
    makeSound(i, w);
    std::string path = dir + "/" + NAMES[i] + ".wav";
    FILE *f = fopen(path.c_str(), "wb");
    fwrite(w, 1, n, f);
    fclose(f);
    free(w);
    printf("%s  %zu bytes\n", path.c_str(), n);
  }
  return 0;
}
