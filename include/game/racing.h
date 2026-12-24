#ifndef GAME_RACING_H
#define GAME_RACING_H
// racing.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

struct TextElem;
TextElem* GetLapBody(int player);
TextElem* GetLapBody1(int player);
void DrawPlayerLapCounter(int player, int lap, int total);

#endif
