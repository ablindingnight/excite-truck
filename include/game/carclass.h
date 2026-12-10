#ifndef GAME_CARCLASS_H
#define GAME_CARCLASS_H
// carclass.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
extern "C" {
#endif

void FreeCarClassFile(void);
void LoadCarClassFile(void);
s32 FindCarClassByChassis(const char* chassis);

#ifdef __cplusplus
}
#endif

#endif
