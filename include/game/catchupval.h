#ifndef GAME_CATCHUPVAL_H
#define GAME_CATCHUPVAL_H
// AI catch-up (catchupval.cpp): its functions, as it defines them.
#include "game/common.h"

extern "C" {
void CalculateCatchupValues(s32 n);
void ResetCatchupState(void);
void TickCatchup(void);
}

#endif
