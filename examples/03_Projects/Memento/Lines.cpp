// Memento's line chooser - see Lines.h
#include "Lines.h"
#include <string.h>
#include "ContentData.h"

static uint8_t seen[(LINE_COUNT + 7) / 8];
static int ownNext = 0;

uint8_t *seenMarks() { return seen; }
int seenBytes() { return sizeof seen; }
int lineCount() { return LINE_COUNT; }

static bool isSeen(int i) { return seen[i >> 3] & (1 << (i & 7)); }
static void mark(int i) { seen[i >> 3] |= 1 << (i & 7); }

int lineGroup(int i) { return i >= 0 && i < LINE_COUNT ? LINES[i].group : -1; }
const char *lineText(int i) { return i >= 0 && i < LINE_COUNT ? LINES[i].text : ""; }
int lineLayout(int i) { return i >= 0 && i < LINE_COUNT ? LINES[i].layout : 1; }
const char *lineLabel(int i) {
  if (i >= OWN_LINE) return "FOR YOU, FROM YOU";
  if (i < 0 || i >= LINE_COUNT) return "";
  if (LINES[i].who) return WHO[LINES[i].who];
  return LINES[i].group <= G_WORDS_LAST ? GROUP_LABEL[LINES[i].group] : "";
}

// How much each group counts at this moment (tenths). The words screen mixes them.
static int groupWeight(int g, const LineMoment &m) {
  int w;
  switch (g) {
    case G_HOME:    w = 30; break;
    case G_YOU:     w = 30; break;
    case G_HARD:    w = 15; break;
    case G_JOURNEY: w = 30; break;
    case G_KIND:    w = 20; break;
    case G_COURAGE: w = 20; break;
    case G_EVENING: w = 0;  break;
    case G_QUOTE:   w = 30; break;
    default: return 0;
  }
  if (m.evening) { if (g == G_EVENING) w = 60; if (g == G_COURAGE) w = 8; }
  if (m.night) { if (g == G_YOU) w *= 2; if (g == G_COURAGE) w = 5; }
  if (m.family && g == G_HOME) w *= 2;
  if (m.lowMood && g == G_HARD) w *= 4;
  if (m.tired && g == G_YOU) w *= 2;
  return w;
}

static bool fits(int i, const LineMoment &m) { return (LINES[i].tags & ~m.tags) == 0; }
// a line written for a moment (night, a holiday...) counts six times while it fits;
// @visits, @left and @help only say when a line may show at all
static uint32_t weight(int i, const LineMoment &m) {
  return groupWeight(LINES[i].group, m) * ((LINES[i].tags & ~(uint32_t)(T_VISITS | T_LEFT | T_HELP)) ? 6 : 1);
}

int pickLine(const LineMoment &m, uint32_t r) {
  // a group whose every fitting line has been shown starts again
  for (int g = 0; g <= G_WORDS_LAST; g++) {
    bool any = false, fresh = false;
    for (int i = GROUP_START[g]; i < GROUP_START[g + 1]; i++)
      if (fits(i, m)) { any = true; if (!isSeen(i)) { fresh = true; break; } }
    if (any && !fresh)
      for (int i = GROUP_START[g]; i < GROUP_START[g + 1]; i++) seen[i >> 3] &= ~(1 << (i & 7));
  }
  // weigh every line not yet shown
  uint32_t total = 0;
  for (int i = 0; i < GROUP_START[G_WORDS_LAST + 1]; i++) {
    if (isSeen(i) || !fits(i, m)) continue;
    total += weight(i, m);
  }
  // the person's own lines: each counts like six of ours, together at most a quarter
  uint32_t own = (uint32_t)m.ownLines * 30 * 6;
  if (own > total / 3) own = total / 3;
  if (m.ownLines && !own) own = 1;
  if (!total && !own) return 0;
  uint32_t pick = r % (total + own);
  if (pick >= total) {
    int n = ownNext++ % m.ownLines;
    return OWN_LINE + n;
  }
  for (int i = 0; i < GROUP_START[G_WORDS_LAST + 1]; i++) {
    if (isSeen(i) || !fits(i, m)) continue;
    uint32_t w = weight(i, m);
    if (pick < w) { mark(i); return i; }
    pick -= w;
  }
  return 0;
}

const char *shortLine(int group, long day, int salt) {
  if (group < 0 || group >= G_COUNT) return "";
  int n = GROUP_START[group + 1] - GROUP_START[group];
  if (n <= 0) return "";
  long k = (day + salt * 7L) % n;
  if (k < 0) k += n;
  return LINES[GROUP_START[group] + k].text;
}
