// Choosing Memento's lines: which line today, weighed by the moment (night,
// weekend, a holiday coming, a low evening yesterday...) and never the same
// line again until every line of its group has been shown.
// The lines themselves are in content/lines.txt and content/quotes.txt,
// turned into Content.h by tools/make_content.py.
#pragma once
#include <stdint.h>

// what is true right now (LineTag bits from Content.h, T_NIGHT ...)
struct LineMoment {
  uint32_t tags = 0;            // the tags that are true now; a line shows only if all its tags are
  bool evening = false;         // 18:00 - 22:00: the evening thoughts
  bool night = false;           // 22:00 - 05:00
  bool family = false;          // a weekend or a family day coming: more lines about home
  bool lowMood = false;         // a low evening yesterday: more comfort
  bool tired = false;           // late on a workday, or a long day at the desk: more looking after you
  int ownLines = 0;             // lines the person typed on the settings page
};

#define OWN_LINE 10000          // pickLine() returns OWN_LINE + n for the person's own line n

int  pickLine(const LineMoment &m, uint32_t random32);
int  lineGroup(int i);          // the LineGroup of a line
const char *lineText(int i);    // the text, screen lines split by '\n' (not for own lines)
int  lineLayout(int i);         // 0, 1 or 2 (see Content.h)
const char *lineLabel(int i);   // what goes under it: "— SENECA" or "ABOUT HOME"
int  lineCount();

// a line of one of the short groups (questions, card captions, wishes): a new one each day
const char *shortLine(int group, long day, int salt = 0);

// the "already shown" marks, to keep in flash
uint8_t *seenMarks();
int seenBytes();
