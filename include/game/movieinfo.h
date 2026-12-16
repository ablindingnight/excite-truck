#ifndef GAME_MOVIEINFO_H
#define GAME_MOVIEINFO_H
// movieinfo.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/bink.h"
#include "game/common.h"

struct BinkMovie;

#ifdef __cplusplus
extern "C" {
#endif

int PopSingleMovie(void);

#ifdef __cplusplus
}
#endif

#ifdef __cplusplus
extern "C" {
#endif

int HasPushedMovie(void);
void ReplaceWithSingleMovie(void);
int PopMovie(void);
int PushMovie(const char* name);
#ifdef __cplusplus
}
#endif

#endif
