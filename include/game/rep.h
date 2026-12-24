#ifndef GAME_REP_H
#define GAME_REP_H
// rep.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

extern "C" {
int RepGetRating(void);
}

void RepShutdown(void);
void RepInit(void);

#endif
