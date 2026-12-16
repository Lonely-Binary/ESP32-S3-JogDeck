// Facts.h - the planet cards and the quiz. Plain C++ (no Arduino).
// Numbers: NASA's planetary fact sheets (nssdc.gsfc.nasa.gov/planetary/factsheet),
// moons as counted in 2025. "By car" and "sunlight" use today's real distances.
#pragma once
#include "Ui.h"

#define CARD_COUNT 11        // Sun, Mercury, Venus, Earth, Moon, Mars, Jupiter, Saturn, Uranus, Neptune, Pluto
#define CARD_PAGES 10        // the cover and nine facts
int cardBody(int card);      // card 0..10 -> BodyId
int cardOf(int body);        // BodyId -> card
// Fill the card view: the cover (page 0) or a fact, for the time `now` (live distances)
void fillCard(UiView &v, int card, int page, double now);

// The quiz: a question with four choices
struct Question {
  const char *q;
  const char *choice[4];
  int answer;                // 0..3
  const char *why;           // "IT'S SATURN \xC2\xB7 274 MOONS"
  int body[4];               // pictures for the choices (BodyId, -1 none)
};
int quizCount();
const Question &quizQuestion(int i);
