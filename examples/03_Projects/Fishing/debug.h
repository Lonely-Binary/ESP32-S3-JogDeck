// debug.h - test the game from a computer, over the USB serial port (115200)
//
// Type a command and Enter in the Serial Monitor:
//   u  d  c     a short push UP, DOWN, or press in
//   h           press in and hold for 0.8 s (a cast)
//   U  D  C     hold UP, DOWN or pressed in until you type the same letter again
//   shot        send the screen: "SHOT 284 76" + 43168 bytes RGB565 + "END"
//   info        state, fish, tension, distance, free heap and PSRAM
// Every change of screen is printed as "screen <n>", and every 5 seconds the
// frame rate. None of this changes the game when nothing is typed.
#pragma once

static bool dbgHold[3];            // up, down, press: held from the serial port
static uint32_t dbgUntil[3];       // ... or until this time

static bool dbgHeld(JogEvent e) {
  int i = e == JOG_UP ? 0 : (e == JOG_DOWN ? 1 : 2);
  return dbgHold[i] || (int32_t)(dbgUntil[i] - millis()) > 0;
}

static void dbgShot() {
  Serial.printf("SHOT %d %d\n", SW, SH);
  Serial.write((const uint8_t *)fb, SW * SH * 2);
  Serial.print("\nEND\n");
}

static void dbgCommand(const String &c) {
  uint32_t t = millis();
  if (c == "u") dbgUntil[0] = t + 90;
  else if (c == "d") dbgUntil[1] = t + 90;
  else if (c == "c") dbgUntil[2] = t + 90;
  else if (c == "h") dbgUntil[2] = t + 800;
  else if (c == "U") dbgHold[0] = !dbgHold[0];
  else if (c == "D") dbgHold[1] = !dbgHold[1];
  else if (c == "C") dbgHold[2] = !dbgHold[2];
  else if (c == "shot") dbgShot();
  else if (c == "info")
    Serial.printf("screen %d  fish %d %.2f kg  D %.2f  T %.2f  stamina %.2f  time %d  heap %u  psram %u\n", state,
                  fishKind, fishKg, D, tension, stamina, timeOfDay, (unsigned)ESP.getFreeHeap(),
                  (unsigned)ESP.getFreePsram());
  else return;
  Serial.printf("ok %s\n", c.c_str());
}

static void dbgPoll() {
  static String line;
  static State seen = TITLE;
  if (state != seen) {
    seen = state;
    Serial.printf("screen %d\n", state);
  }
  while (Serial.available()) {
    char ch = Serial.read();
    if (ch == '\n' || ch == '\r') {
      if (line.length()) dbgCommand(line);
      line = "";
    } else if (line.length() < 16) {
      line += ch;
    }
  }
}
