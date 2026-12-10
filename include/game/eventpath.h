#ifndef GAME_EVENTPATH_H
#define GAME_EVENTPATH_H
// eventpath.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
extern "C" {
#endif

void LoadAllSlotPaths(void);
void UnloadAllSlotPaths(void);

#ifdef __cplusplus
}
#endif

#endif
