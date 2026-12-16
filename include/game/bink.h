// Bink movie playback and audio memory.
#ifndef GAME_BINK_H
#define GAME_BINK_H

#include "game/common.h"

struct BinkMovie;

extern "C" {
void InitializeBinkAudioMemory(void);
void FreeBinkMemory(void);
BinkMovie* OpenBinkMovie(const char* name, int loop);
void UnloadBinkMovie(BinkMovie* m);
void UpdateBinkMovie(BinkMovie* r);
void RenderBinkMovie(BinkMovie* r, f32 x, f32 y, f32 w, f32 h);
int IsBinkPlaybackFinished(BinkMovie* unused);
}

#endif
