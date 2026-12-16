#ifndef GAME_UPDLIST_H
#define GAME_UPDLIST_H
// updlist.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
extern "C" {
#endif

void DecrementUpdatableCount(class Updatable* updatable);

#ifdef __cplusplus
}
#endif

#endif
