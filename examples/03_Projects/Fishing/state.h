// state.h - the screens of the game, in a header so the Arduino tools see it first
#pragma once

enum State { TITLE, READY, CHARGE, CASTING, WAIT, BITE, FIGHT, LANDING, CARD, LOST, BOOK };

// the three rows of control hints next to the wheel
enum Hint { H_UP, H_PRESS, H_DOWN };
