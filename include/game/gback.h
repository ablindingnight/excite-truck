#ifndef GAME_GBACK_H
#define GAME_GBACK_H
// App startup checks the empty list. The unused Back widget would own each moving background.
#include "game/common.h"

struct Background;

void InitializeBackgroundSystem(void);
void DeallocateBackgrounds(void);
Background* CreateBackgroundWithTexture(const char* tex, u8 spins, u8 drifts, s32 texScale, f32 dist);
void FreeBackground(Background* bg);
void DrawBackgroundLayer(Background* bg);
void UpdateBackgroundWidgets(Background* bg);

#endif
