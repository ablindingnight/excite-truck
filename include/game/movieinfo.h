#ifndef GAME_MOVIEINFO_H
#define GAME_MOVIEINFO_H
// movieinfo.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

struct BinkMovie;

#ifdef __cplusplus
extern "C" {
#endif

int PopSingleMovie(void);

#ifdef __cplusplus
}
#endif

extern "C" BinkMovie* OpenBinkMovie(const char* name, int loop);

extern "C" void UnloadBinkMovie(BinkMovie* m);

extern "C" void UpdateBinkMovie(BinkMovie* r);

extern "C" void RenderBinkMovie(BinkMovie* r, f32 x, f32 y, f32 w, f32 h);

extern "C" int IsBinkPlaybackFinished(BinkMovie* movie);

#endif
