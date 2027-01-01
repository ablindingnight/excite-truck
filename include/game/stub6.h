#ifndef GAME_STUB6_H
#define GAME_STUB6_H
// Keeps the final drawing pass for each truck body group enabled. The two physics operations here are empty.
#include "game/common.h"

int Stub6ModeKey(int);
void Stub6ModeDraw(void);
void OnPhysicsInit(void);
void OnPhysicsShutdown(void);

extern u8 gSkipLeftoverMaskedDraw;

#endif
