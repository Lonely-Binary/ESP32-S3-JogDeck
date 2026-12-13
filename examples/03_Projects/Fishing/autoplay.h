// autoplay.h - the game plays itself, for testing on the board
//
// Only used when the sketch is built with -DAUTOPLAY. It holds the switches
// the way a careful player would, and prints every change of screen on Serial,
// so a long run shows the game never gets stuck and how fast each screen draws.
#pragma once

static bool apUp, apDown, apPress;

static void autoplay() {
  static State seen = TITLE;
  static uint32_t lookAt = 0;
  static bool reeling = true;
  if (state != seen) {
    Serial.printf("[%lu] %d -> %d  fish %d  %.2f kg  D %.2f  T %.2f\n", (unsigned long)now, seen, state,
                  fishKind, fishKg, D, tension);
    seen = state;
  }
  switch (state) {
    case TITLE: case READY: apPress = (now / 90) % 2; apUp = apDown = false; break;
    case CHARGE: apPress = castPower < 0.95f; break;
    case WAIT: apPress = false; break;
    case BITE: apPress = inState() > 300; break;
    case FIGHT:
      apPress = false;
      if (now < lookAt) break;               // a person needs a moment to react
      lookAt = now + 250;
      if (tension > 0.78f) reeling = false;
      if (tension < 0.5f) reeling = true;
      apDown = (surging && tension > 0.7f) || tension > 0.9f;
      apUp = reeling && !apDown;
      break;
    case CARD: case LOST: apUp = apDown = false; apPress = inState() > 2500 && (now / 100) % 2; break;
    default: apUp = apDown = apPress = false;
  }
  btnUp.raw = apDown; btnDown.raw = apUp;   // apUp = reel (DOWN), apDown = give (UP) btnPress.raw = apPress;
}
