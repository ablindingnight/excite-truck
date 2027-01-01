#ifndef GAME_RACING_H
#define GAME_RACING_H
// Race display helpers shared with the Excite Race intro, including the player's lap counter.
#include "game/common.h"

struct TextElem;
TextElem* GetLapBody(int player);
TextElem* GetLapBody1(int player);
void DrawPlayerLapCounter(int player, int lap, int total);

#endif
