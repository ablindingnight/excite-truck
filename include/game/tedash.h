#ifndef GAME_TEDASH_H
#define GAME_TEDASH_H
// tedash.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

#ifdef __cplusplus
extern "C" {
#endif

void AddTedashStat(const char* name, u32* value);

#ifdef __cplusplus
}
#endif

#endif
