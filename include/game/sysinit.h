#ifndef GAME_SYSINIT_H
#define GAME_SYSINIT_H
// Prepares random numbers and file loading at startup. The game never reaches the matching cleanup.
#include "game/common.h"

void BeginAppResources(void);
void CleanUpResources(void);

#endif
