// lr_sound.h - Lucky Reels sounds on the board: the synth in lr_synth.h runs in its own task
// and feeds the speaker with JogDeck.speaker.write(), so every click lands with the reel that
// made it. The game posts events (sfxPost); the task turns them into voices and mixes them.
#pragma once
#include <LonelyBinaryJogDeck.h>
#include "lr_synth.h"

static QueueHandle_t sfxQ = nullptr;
static TaskHandle_t sndTask = nullptr;

static void soundTask(void *) {
  static int16_t buf[SND_BLOCK];
  static float mixb[SND_BLOCK];
  uint32_t quietBlocks = 1000;
  for (;;) {
    struct { int16_t id, p; } ev;
    // when quiet, sleep until something is posted
    if (quietBlocks > 40) {
      if (xQueueReceive(sfxQ, &ev, portMAX_DELAY) == pdTRUE) { sfxStart(ev.id, ev.p); quietBlocks = 0; }
    }
    while (xQueueReceive(sfxQ, &ev, 0) == pdTRUE) { sfxStart(ev.id, ev.p); quietBlocks = 0; }
    if (!synthMix(mixb, SND_BLOCK)) quietBlocks++;
    if (quietBlocks > 40) continue;                                 // 0.3 s of silence: stop sending
    for (int i = 0; i < SND_BLOCK; i++) buf[i] = synthOut(mixb[i]);
    JogDeck.speaker.write(buf, SND_BLOCK, SND_RATE);
  }
}

static void soundBegin() {
  sfxQ = xQueueCreate(32, 4);
  xTaskCreatePinnedToCore(soundTask, "lr_sound", 4096, nullptr, 4, &sndTask, 0);
}

static void sfxPost(int id, int p) {
  if (!sfxQ) return;
  struct { int16_t id, p; } ev = {(int16_t)id, (int16_t)p};
  xQueueSend(sfxQ, &ev, 0);
}
