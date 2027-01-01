#ifndef GAME_RECSCREEN_H
#define GAME_RECSCREEN_H
// recscreen.cpp's functions that other files call: ShowEventRecordsMenu (evpath.cpp, chalpath.cpp) and
// HandleRecordsMenu (popwarn.cpp's main menu).
#include "game/common.h"

void ShowEventRecordsMenu(int event, int difficulty);
void HandleRecordsMenu(void);

#endif
