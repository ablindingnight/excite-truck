#ifndef GAME_DRAWLIST_H
#define GAME_DRAWLIST_H
// Drawable registry (drawlist.cpp): its functions, as it defines them.
#include "game/common.h"

extern "C" {
void NotifyCarInit(s32 car);
void NotifyCarDestroyed(s32 car);
}

#endif
