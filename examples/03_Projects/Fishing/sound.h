// sound.h - the game's sound effects
//
// Notes come from JogDeck.speaker.tone(); the noisy sounds (splash, whoosh,
// snap...) are tiny WAVs made by art/make_assets.py. Neither waits: they go
// into the speaker's queue and the game keeps drawing.
#pragma once

#include <LonelyBinaryJogDeck.h>
#include "assets.h"

#define WAV(name) WAV_##name, sizeof(WAV_##name)

static uint32_t sfxBusyUntil = 0;     // for the sounds that repeat while held

static void sfxStop() { JogDeck.speaker.stop(); }

static void sfxMenu() { JogDeck.speaker.tone(1200, 14); }

static void sfxCast() {
  sfxStop();
  JogDeck.speaker.playWav(WAV(WHOOSH));
}

static void sfxPlop() { JogDeck.speaker.playWav(WAV(PLOP)); }

static void sfxNibble() { JogDeck.speaker.tone(700, 18); }

static void sfxBite(bool big) {
  sfxStop();
  JogDeck.speaker.playWav(WAV(SPLASH));
  JogDeck.speaker.tone(1568, 55);
  JogDeck.speaker.tone(0, 25);
  JogDeck.speaker.tone(1568, 55);
  if (big) {
    JogDeck.speaker.tone(0, 25);
    JogDeck.speaker.tone(2093, 90);
  }
}

static void sfxHook() {
  sfxStop();
  JogDeck.speaker.tone(660, 35);
  JogDeck.speaker.tone(990, 70);
}

static void sfxTooSoon() {
  sfxStop();
  JogDeck.speaker.tone(330, 80);
  JogDeck.speaker.tone(262, 120);
}

// While UP is held: the clicks of the reel, faster when it turns faster
static void sfxReel(uint32_t now, uint32_t every) {
  if ((int32_t)(now - sfxBusyUntil) < 0 || JogDeck.speaker.playing()) return;
  JogDeck.speaker.playWav(WAV(CLICK));
  sfxBusyUntil = now + every;
}

// While DOWN is held: the drag buzzes as line runs out
static void sfxDrag(uint32_t now) {
  if ((int32_t)(now - sfxBusyUntil) < 0 || JogDeck.speaker.playing()) return;
  JogDeck.speaker.playWav(WAV(DRAG));
  sfxBusyUntil = now + 95;
}

static void sfxWarn(uint32_t now) {
  static uint32_t next = 0;
  if ((int32_t)(now - next) < 0) return;
  next = now + 260;
  JogDeck.speaker.tone(2349, 28);
}

static void sfxSurge() {
  JogDeck.speaker.playWav(WAV(SPLASH));
}

static void sfxSnap() {
  sfxStop();
  JogDeck.speaker.playWav(WAV(SNAP));
  JogDeck.speaker.tone(392, 120);
  JogDeck.speaker.tone(294, 220);
}

static void sfxEscape() {
  sfxStop();
  JogDeck.speaker.playWav(WAV(SPLASH));
  JogDeck.speaker.tone(523, 110);
  JogDeck.speaker.tone(415, 110);
  JogDeck.speaker.tone(330, 260);
}

static void sfxLanded() {
  sfxStop();
  JogDeck.speaker.playWav(WAV(SPLASH));
  JogDeck.speaker.tone(523, 80);
  JogDeck.speaker.tone(659, 80);
  JogDeck.speaker.tone(784, 80);
  JogDeck.speaker.tone(1047, 200);
}

static void sfxRecord() {
  JogDeck.speaker.tone(0, 120);
  JogDeck.speaker.tone(1319, 70);
  JogDeck.speaker.tone(1568, 70);
  JogDeck.speaker.tone(2093, 240);
}
