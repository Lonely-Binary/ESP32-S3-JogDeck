// Cosmos' sounds, made once at start-up as small WAVs (16-bit mono) and played
// with JogDeck.speaker.playWav(), which never waits.
// Plain C++ (no Arduino), so tools/sounds_test.cpp can write them to .wav files
// on a computer to listen to.
#pragma once
#include <stddef.h>
#include <stdint.h>

enum SoundId {
  SND_REMIND,       // an event reminder: three soft falling bell notes, like a distant chime
  SND_RIGHT,        // quiz, right answer: two notes going up
  SND_WRONG,        // quiz, wrong answer: two low notes going down, very soft
  SND_TICK,         // moving through the menu and the lists: a tiny soft tap
  SND_SPARKLE,      // the birthday sky: a quick rising sparkle
  SND_BLIP,         // sound switched on in the menu: one soft note
  SND_COUNT
};
#define SND_RATE 16000

size_t soundBytes(int id);                   // the whole WAV, header included
void   makeSound(int id, uint8_t *wav);      // fills soundBytes(id) bytes
