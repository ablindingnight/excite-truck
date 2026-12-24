#ifndef GAME_STUB6_H
#define GAME_STUB6_H
// stub6.cpp's functions and data that other files use, as it defines them.
#include "game/common.h"

extern "C" {
int Stub6ModeKey(int);
void Stub6ModeDraw(void);
void OnPhysicsInit(void);
void OnPhysicsShutdown(void);
}

extern u8 gSkipLeftoverMaskedDraw;

#endif
