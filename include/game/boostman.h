#ifndef GAME_BOOSTMAN_H
#define GAME_BOOSTMAN_H
// Unused: the marked landing areas would test wheel positions and draw lines and arrows for each view.
#include "game/common.h"

void CreateBoostManager(void);
int IsCarInBoostArea(int car);
void DrawBoostAreas(void);
void ClearBoostManager(void);

#endif
