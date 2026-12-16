// MacDeck's sounds, made once at start-up as small WAVs (16-bit mono) and
// played with JogDeck.speaker.playWav(), which never waits. All soft: sine
// waves with a smooth start and a long fade, no beeps.
// Plain C++, so tools/sounds_test.cpp can write them as .wav files to listen to.
#pragma once
#include <stddef.h>
#include <stdint.h>

enum SoundId {
  SND_DONE,       // an action ran: two soft notes going up
  SND_FAIL,       // it could not: one low, short note
  SND_ALERT,      // an amber alert: a gentle two-note chime
  SND_ALERT_RED,  // memory critical: three notes going down, still quiet
  SND_PAIRED,     // paired with a Mac: a little rising arpeggio
  SND_TICK,       // the trash question: a quiet tap
  SND_COUNT
};
#define SND_RATE 16000

size_t soundBytes(int id);
void makeSound(int id, uint8_t *wav);
