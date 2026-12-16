// Made by tools/make_content.py from content/life_expectancy.csv and content/lunar_new_year.csv.
// Do not edit here: change the files and run the script again (see CONTENT.md).
#pragma once
#include <stdint.h>

enum { DR_NONE, DR_NTH, DR_FIXED, DR_EASTER, DR_FRANCE };
// NTH: the n-th weekday (Monday 0) of the month, n -1 the last; FIXED: month and day (n);
// EASTER: n days after Easter Sunday; FRANCE: the last Sunday of May, a week later if that is Pentecost
struct DayRule { uint8_t kind, month; int8_t n; uint8_t wd; };
struct LifeRow { const char *name; float female, male; uint8_t christmas, lunar; DayRule mothers, fathers; };
#define LIFE_SOURCE "World Bank WDI 2024 (UN World Population Prospects), CC BY 4.0"
#define LIFE_COUNT 41
#define LIFE_WORLD 0
static const LifeRow LIFE[LIFE_COUNT] = {
  {"World average", 76.0f, 71.1f, 1, 0, {DR_NONE, 0, 0, 0}, {DR_NONE, 0, 0, 0}},
  {"Argentina", 80.0f, 75.0f, 1, 0, {DR_NTH, 10, 3, 6}, {DR_NTH, 6, 3, 6}},
  {"Australia", 85.1f, 81.1f, 1, 0, {DR_NTH, 5, 2, 6}, {DR_NTH, 9, 1, 6}},
  {"Austria", 84.3f, 79.8f, 1, 0, {DR_NTH, 5, 2, 6}, {DR_NTH, 6, 2, 6}},
  {"Belgium", 84.4f, 80.3f, 1, 0, {DR_NTH, 5, 2, 6}, {DR_NTH, 6, 2, 6}},
  {"Brazil", 79.1f, 73.0f, 1, 0, {DR_NTH, 5, 2, 6}, {DR_NTH, 8, 2, 6}},
  {"Canada", 84.3f, 80.0f, 1, 0, {DR_NTH, 5, 2, 6}, {DR_NTH, 6, 3, 6}},
  {"Chile", 83.2f, 79.5f, 1, 0, {DR_NTH, 5, 2, 6}, {DR_NTH, 6, 3, 6}},
  {"China", 81.0f, 75.2f, 0, 1, {DR_NTH, 5, 2, 6}, {DR_NTH, 6, 3, 6}},
  {"Colombia", 80.6f, 75.2f, 1, 0, {DR_NTH, 5, -1, 6}, {DR_NTH, 6, 3, 6}},
  {"Denmark", 84.2f, 80.4f, 1, 0, {DR_NTH, 5, 2, 6}, {DR_FIXED, 6, 5, 0}},
  {"Finland", 85.0f, 79.8f, 1, 0, {DR_NTH, 5, 2, 6}, {DR_NTH, 11, 2, 6}},
  {"France", 85.9f, 80.2f, 1, 0, {DR_FRANCE, 5, 0, 6}, {DR_NTH, 6, 3, 6}},
  {"Germany", 83.2f, 78.5f, 1, 0, {DR_NTH, 5, 2, 6}, {DR_EASTER, 0, 39, 0}},
  {"Greece", 84.4f, 79.4f, 1, 0, {DR_NTH, 5, 2, 6}, {DR_NTH, 6, 3, 6}},
  {"Hong Kong", 88.2f, 82.7f, 1, 1, {DR_NTH, 5, 2, 6}, {DR_NTH, 6, 3, 6}},
  {"India", 73.9f, 70.7f, 0, 0, {DR_NTH, 5, 2, 6}, {DR_NTH, 6, 3, 6}},
  {"Ireland", 84.7f, 81.4f, 1, 0, {DR_EASTER, 0, -21, 0}, {DR_NTH, 6, 3, 6}},
  {"Italy", 86.0f, 82.0f, 1, 0, {DR_NTH, 5, 2, 6}, {DR_FIXED, 3, 19, 0}},
  {"Japan", 87.1f, 81.1f, 0, 0, {DR_NTH, 5, 2, 6}, {DR_NTH, 6, 3, 6}},
  {"Malaysia", 79.5f, 74.4f, 0, 1, {DR_NTH, 5, 2, 6}, {DR_NTH, 6, 3, 6}},
  {"Mexico", 78.0f, 72.4f, 1, 0, {DR_FIXED, 5, 10, 0}, {DR_NTH, 6, 3, 6}},
  {"Netherlands", 83.4f, 80.6f, 1, 0, {DR_NTH, 5, 2, 6}, {DR_NTH, 6, 3, 6}},
  {"New Zealand", 83.7f, 80.4f, 1, 0, {DR_NTH, 5, 2, 6}, {DR_NTH, 9, 1, 6}},
  {"Norway", 84.8f, 81.6f, 1, 0, {DR_NTH, 2, 2, 6}, {DR_NTH, 11, 2, 6}},
  {"Pakistan", 70.3f, 65.5f, 0, 0, {DR_NTH, 5, 2, 6}, {DR_NTH, 6, 3, 6}},
  {"Peru", 80.3f, 75.6f, 1, 0, {DR_NTH, 5, 2, 6}, {DR_NTH, 6, 3, 6}},
  {"Philippines", 73.0f, 67.0f, 1, 0, {DR_NTH, 5, 2, 6}, {DR_NTH, 6, 3, 6}},
  {"Poland", 82.2f, 74.8f, 1, 0, {DR_FIXED, 5, 26, 0}, {DR_FIXED, 6, 23, 0}},
  {"Portugal", 85.2f, 79.7f, 1, 0, {DR_NTH, 5, 1, 6}, {DR_FIXED, 3, 19, 0}},
  {"Singapore", 85.6f, 81.2f, 1, 1, {DR_NTH, 5, 2, 6}, {DR_NTH, 6, 3, 6}},
  {"South Africa", 69.8f, 62.8f, 1, 0, {DR_NTH, 5, 2, 6}, {DR_NTH, 6, 3, 6}},
  {"South Korea", 86.6f, 80.8f, 1, 1, {DR_FIXED, 5, 8, 0}, {DR_FIXED, 5, 8, 0}},
  {"Spain", 86.5f, 81.4f, 1, 0, {DR_NTH, 5, 1, 6}, {DR_FIXED, 3, 19, 0}},
  {"Sweden", 85.6f, 82.6f, 1, 0, {DR_NTH, 5, -1, 6}, {DR_NTH, 11, 2, 6}},
  {"Switzerland", 86.2f, 82.7f, 1, 0, {DR_NTH, 5, 2, 6}, {DR_NTH, 6, 1, 6}},
  {"Thailand", 81.0f, 72.3f, 0, 0, {DR_FIXED, 8, 12, 0}, {DR_FIXED, 12, 5, 0}},
  {"Turkey", 80.3f, 74.6f, 0, 0, {DR_NTH, 5, 2, 6}, {DR_NTH, 6, 3, 6}},
  {"United Kingdom", 83.3f, 79.5f, 1, 0, {DR_EASTER, 0, -21, 0}, {DR_NTH, 6, 3, 6}},
  {"United States", 81.4f, 76.5f, 1, 0, {DR_NTH, 5, 2, 6}, {DR_NTH, 6, 3, 6}},
  {"Vietnam", 79.4f, 70.1f, 0, 1, {DR_NONE, 0, 0, 0}, {DR_NONE, 0, 0, 0}},
};
struct YMD { uint16_t y; uint8_t m, d; };
#define LUNAR_COUNT 15
static const YMD LUNAR[LUNAR_COUNT] = {{2026, 2, 17}, {2027, 2, 6}, {2028, 1, 26}, {2029, 2, 13}, {2030, 2, 3}, {2031, 1, 23}, {2032, 2, 11}, {2033, 1, 31}, {2034, 2, 19}, {2035, 2, 8}, {2036, 1, 28}, {2037, 2, 15}, {2038, 2, 4}, {2039, 1, 24}, {2040, 2, 12}};
