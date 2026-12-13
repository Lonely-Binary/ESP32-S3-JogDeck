// debug.h - test the game from a computer, over the USB serial port (115200)
//
// Type a command and Enter:
//   u  d  c     a short push UP, DOWN, or press in (c = rotate)
//   h           press in and hold 0.8 s (soft drop, then hard drop)
//   H           press in and hold 1.7 s (pause)
//   U  D  C     hold UP, DOWN or pressed in until you type the same letter again
//   bot         the autoplayer plays well;  bot2  it drops everything;  bot0  stop
//   clearbest   forget the best score (after testing)
//   shot        send the screen: "SHOT 284 76" + 43168 bytes RGB565 + "END"
//   info        screen, score, level, frame time, free heap and PSRAM
// Every change of screen is printed as "screen <n>", every 5 s the frame rate.
// None of this changes the game when nothing is typed.
#pragma once

static bool dbgHold[3];
static uint32_t dbgUntil[3];
static uint32_t dbgDrawUs = 0, dbgSendUs = 0, dbgFps = 0;

static bool dbgHeld(int i) { return dbgHold[i] || (int32_t)(dbgUntil[i] - millis()) > 0; }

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
  else if (c == "H") dbgUntil[2] = t + 1700;
  else if (c == "U") dbgHold[0] = !dbgHold[0];
  else if (c == "D") dbgHold[1] = !dbgHold[1];
  else if (c == "C") dbgHold[2] = !dbgHold[2];
  else if (c == "bot" || c == "bot1") bot::on = 1;
  else if (c == "bot2") bot::on = 2;
  else if (c == "bot0") bot::on = 0;
  else if (c == "clearbest") { blk::g.best = 0; saveBest(0); }
  else if (c == "shot") dbgShot();
  else if (c == "info")
    Serial.printf("screen %d  score %lu  lines %d  level %d  best %lu  startLv %d  sound %d  "
                  "%lu fps  draw %lu us  send %lu us  heap %u  psram %u\n",
                  blk::g.screen, (unsigned long)blk::g.score, blk::g.lines, blk::g.level,
                  (unsigned long)blk::g.best, blk::g.startLevel, blk::g.sound, (unsigned long)dbgFps,
                  (unsigned long)dbgDrawUs, (unsigned long)dbgSendUs, (unsigned)ESP.getFreeHeap(),
                  (unsigned)ESP.getFreePsram());
  else return;
  Serial.printf("ok %s\n", c.c_str());
}

static void dbgPoll() {
  static String line;
  static int seen = -1;
  if (blk::g.screen != seen) {
    seen = blk::g.screen;
    Serial.printf("screen %d\n", seen);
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
