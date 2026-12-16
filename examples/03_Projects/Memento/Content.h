// Made by tools/make_content.py from content/lines.txt and content/quotes.txt.
// Do not edit here: change the text files and run the script again (see CONTENT.md).
#pragma once
#include <stdint.h>

enum LineGroup {
  G_HOME,
  G_YOU,
  G_HARD,
  G_JOURNEY,
  G_KIND,
  G_COURAGE,
  G_EVENING,
  G_QUOTE,
  G_MORNING_Q,
  G_MORNING_A,
  G_EVENING_Q,
  G_EVENING_GOOD,
  G_EVENING_OKAY,
  G_EVENING_LOW,
  G_CARD_SUMMERS,
  G_CARD_WEEKENDS,
  G_CARD_NEWYEARS,
  G_CARD_VISITS,
  G_SEEN_SUMMERS,
  G_SEEN_WEEKENDS,
  G_SEEN_NEWYEARS,
  G_WISH_DAY,
  G_WISH_WEEK,
  G_WISH_BIRTHDAY,
  G_WISH_NEWYEAR,
  G_COUNT
};
#define G_WORDS_LAST G_QUOTE   // the groups up to here are shown on TODAY'S WORDS
enum LineTag {
  T_NIGHT = 1UL << 0,
  T_LATE = 1UL << 1,
  T_MORNING = 1UL << 2,
  T_WEEKEND = 1UL << 3,
  T_MONDAY = 1UL << 4,
  T_FRIDAY = 1UL << 5,
  T_DESK = 1UL << 6,
  T_AFTERLOW = 1UL << 7,
  T_VISITS = 1UL << 8,
  T_LEFT = 1UL << 9,
  T_CHRISTMAS = 1UL << 10,
  T_NEWYEAR = 1UL << 11,
  T_LUNAR = 1UL << 12,
  T_MOTHERS = 1UL << 13,
  T_FATHERS = 1UL << 14,
  T_BIRTHDAY = 1UL << 15,
  T_SUMMER = 1UL << 16,
  T_WINTER = 1UL << 17,
  T_SPRING = 1UL << 18,
  T_AUTUMN = 1UL << 19,
  T_HELP = 1UL << 20,
};
struct MLine { const char *text; uint32_t tags; uint8_t group, layout, who; };
// layout: 0 one line at 26 px, 1 one or two lines at 18 px, 2 lines at 14 px, three to a page
