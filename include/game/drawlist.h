#ifndef GAME_DRAWLIST_H
#define GAME_DRAWLIST_H
// Tells the engine and gearbox when the game adds or removes a truck.
#include "game/common.h"

void NotifyCarInit(s32 car);
void NotifyCarDestroyed(s32 car);

#endif
