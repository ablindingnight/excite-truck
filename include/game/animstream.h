#ifndef GAME_ANIMSTREAM_H
#define GAME_ANIMSTREAM_H
// Video owns the buffer pool. The track animation clients are unused in the US game.
#include "game/common.h"

struct AnimInst;

void AllocAnimStreamBuffers(void);
void FreeAnimStreamBuffers(void);
void FreeAnimationInstance(AnimInst* a);
int GetMaxStreamedAnims(void);

#endif
