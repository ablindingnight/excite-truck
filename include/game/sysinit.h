#ifndef GAME_SYSINIT_H
#define GAME_SYSINIT_H
// sysinit.cpp's functions that other files use, as it defines them.
#include "game/common.h"

extern "C" {
void BeginAppResources(void);
void CleanUpResources(void);
}

#endif
