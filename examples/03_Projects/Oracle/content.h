// content.h - made by tools/make_assets.py from art/content.json. Do not edit.
#pragma once
#include <stdint.h>

struct OSetDef { const char *name; uint8_t n; const char *items[12]; };
struct OTarot { const char *name, *up, *rev; };
struct OFortune { const char *label; uint8_t pct; int8_t lamps; uint16_t color; const char *lines[3]; };
  // lamps: 0-3 lit, -1 = blink all, -2 = bottom one red

#define BUILTIN_SETS 4
static const OSetDef BUILTIN[BUILTIN_SETS] = {
  {"LUNCH", 6, {"NOODLES", "SUSHI", "BURGER", "SALAD", "TACOS", "CURRY"}},
  {"YES OR NO", 2, {"YES", "NO"}},
  {"DICE", 6, {"1", "2", "3", "4", "5", "6"}},
  {"WHO'S UP", 4, {"ALEX", "MIA", "NOAH", "LEO"}},
};
static const OTarot TAROT[22] = {
  {"THE FOOL", "Jump. The net appears later.", "Look before you leap this time."},
  {"THE MAGICIAN", "You already hold every tool.", "Tricks won't fix it. Skill will."},
  {"HIGH PRIESTESS", "The quiet answer is the right one.", "You know more than you admit."},
  {"THE EMPRESS", "Water what you planted. It grows.", "Rest first. Then create."},
  {"THE EMPEROR", "Make a plan and keep it.", "Loosen your grip a little."},
  {"THE HIEROPHANT", "Ask someone who has done it.", "Break one rule, kindly."},
  {"THE LOVERS", "Choose with your whole heart.", "Two paths. Pick one, not both."},
  {"THE CHARIOT", "Full speed. Hold the reins.", "Pulling two ways gets nowhere."},
  {"STRENGTH", "Gentle beats loud today.", "Be patient with yourself."},
  {"THE HERMIT", "Go quiet. The light is inside.", "Enough alone time. Call a friend."},
  {"THE WHEEL", "Luck turns. Ride the upswing.", "Slow spin. Wait one more turn."},
  {"JUSTICE", "Fair is fair. It will balance.", "Read the fine print twice."},
  {"HANGED MAN", "Pause. See it upside down.", "Stop waiting. Make the move."},
  {"DEATH", "One door shuts, another opens.", "Let the old thing go."},
  {"TEMPERANCE", "Mix it slowly. Find the middle.", "Too much of one thing. Rebalance."},
  {"THE DEVIL", "Name the habit that holds you.", "The chain was never locked."},
  {"THE TOWER", "Shake-up ahead. Build it better.", "Near miss. Fix the crack now."},
  {"THE STAR", "Hope is a good plan today.", "Wish smaller. It still counts."},
  {"THE MOON", "Not all is clear. Trust your gut.", "The fog is lifting."},
  {"THE SUN", "Yes. A big, bright, simple yes.", "Sunny later. Clouds will pass."},
  {"JUDGEMENT", "Answer the call you keep ignoring.", "Forgive the old you."},
  {"THE WORLD", "A full circle. Celebrate it.", "Almost there. Finish the lap."},
};
static const OFortune FORTUNE[5] = {
  {"GREAT FORTUNE", 10, -1, 0xB083, {"The wind is at your back all day.", "Ask boldly. Today you get it.", "Every door you knock will open."}},
  {"GOOD FORTUNE", 25, 3, 0xC203, {"A small win is on its way.", "Good news arrives by lunch.", "Your effort pays off this week."}},
  {"FAIR", 30, 2, 0x7A44, {"Steady steps. No surprises.", "Average day, great snack.", "Keep going. The road is flat."}},
  {"SMALL LUCK", 25, 1, 0x6AC8, {"Tiny luck. Spend it wisely.", "One green light, then a red.", "Luck is shy. Be patient."}},
  {"BAD LUCK", 10, -2, 0x3A4B, {"Stay in. Make tea. Try tomorrow.", "Double-check, then check again.", "Rain now, rainbow later."}},
};
