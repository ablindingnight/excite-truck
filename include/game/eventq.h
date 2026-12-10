#ifndef GAME_EVENTQ_H
#define GAME_EVENTQ_H
// eventq.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
extern "C" {
#endif

void GetMouseState(s32* a, s32* b, s32* c);

#ifdef __cplusplus
}
#endif

#endif
