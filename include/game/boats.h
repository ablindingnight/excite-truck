#ifndef GAME_BOATS_H
#define GAME_BOATS_H
// Background boats (boats.cpp): its functions, as it defines them.
#include "game/common.h"

extern "C" {
void LoadBoatData(void);
void UnloadBoatModels(void);
void DrawBoats(void);
}

#endif
