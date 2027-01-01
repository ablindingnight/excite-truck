#ifndef GAME_STUB7_H
#define GAME_STUB7_H
// Runs but does nothing: race physics calls these empty steps during setup and cleanup.
#include "game/common.h"

void OnRacePhysicsInit(void);
void OnRacePhysicsCleanup(void);

#endif
