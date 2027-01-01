#ifndef GAME_ARTANIM_H
#define GAME_ARTANIM_H
// Finish-screen art animations. Effects setup and cleanup reset the loaded list; the viewer and its keys are unused.
#include "game/common.h"

void ResetArtTiming(void);
void ClearArtAnims(void);
void DrawArtAnimViewer(void);
int HandleArtTimingKey(int key);

#endif
