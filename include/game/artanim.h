#ifndef GAME_ARTANIM_H
#define GAME_ARTANIM_H
// Art animations (artanim.cpp): its functions, as it defines them.
#include "game/common.h"

extern "C" {
void ResetArtTiming(void);
void ClearArtAnims(void);
void DrawArtAnimViewer(void);
int HandleArtTimingKey(int key);
}

#endif
