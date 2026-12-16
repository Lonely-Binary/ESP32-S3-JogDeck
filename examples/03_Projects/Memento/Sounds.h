// Memento's sounds, made once at start-up as small WAVs (16-bit mono) and
// played with JogDeck.speaker.playWav(), which never waits.
// Only soft bells: sine waves with a gentle start and a long fade, no beeps.
// Plain C++ (no Arduino), so a computer can write them to .wav files to listen to.
#pragma once
#include <stddef.h>
#include <stdint.h>

enum SoundId {
  SND_MILESTONE,    // a birthday or a milestone: four warm bell notes, slowly rising
  SND_MORNING,      // the morning question answered: one clear bell, its fifth above
  SND_EVENING,      // the evening saved: two low, quiet notes going down
  SND_SOFT,         // the morning or evening question comes up: one quiet note
  SND_BLIP,         // sound switched on in the menu
  SND_COUNT
};
#define SND_RATE 16000

size_t soundBytes(int id);                   // the whole WAV, header included
void   makeSound(int id, uint8_t *wav);      // fills soundBytes(id) bytes
