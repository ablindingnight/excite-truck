#ifndef GAME_GBACK_H
#define GAME_GBACK_H
// Menu backgrounds (gback.cpp): its functions, as it defines them.
#include "game/common.h"

struct Background;

extern "C" {
void InitializeBackgroundSystem(void);
void DeallocateBackgrounds(void);
Background* CreateBackgroundWithTexture(const char* tex, u8 spins, u8 drifts, s32 texScale, f32 dist);
void FreeBackground(Background* bg);
void DrawBackgroundLayer(Background* bg);
void UpdateBackgroundWidgets(Background* bg);
}

#endif
