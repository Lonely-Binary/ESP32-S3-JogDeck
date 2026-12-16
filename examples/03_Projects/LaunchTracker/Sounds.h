// LaunchTracker's sounds, made once at start-up as small WAVs (16-bit mono) and
// played with JogDeck.speaker.playWav(), which never waits.
// Plain C++ (no Arduino), so tools/sounds_test.cpp can write them to .wav
// files on a computer to listen to.
#pragma once
#include <stddef.h>
#include <stdint.h>

enum SoundId {
  SND_ALERT_NEAR,   // the 10-minute alert: three soft rising bell notes
  SND_ALERT_FAR,    // the 1-hour alert: two lower notes, quieter
  SND_TICK,         // each of the last ten seconds: a quiet muffled tap
  SND_TICK_LAST,    // the last three: a little stronger, a wooden knock
  SND_LIFTOFF,      // a low rumble that swells and fades
  SND_BLIP,         // sound switched on in the menu: one soft note
  SND_COUNT
};
#define SND_RATE 16000

size_t soundBytes(int id);                   // the whole WAV, header included
void   makeSound(int id, uint8_t *wav);      // fills soundBytes(id) bytes
