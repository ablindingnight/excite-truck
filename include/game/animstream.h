#ifndef GAME_ANIMSTREAM_H
#define GAME_ANIMSTREAM_H
// Skeletal animation streams (animstream.cpp): its functions, as it defines them.
#include "game/common.h"

struct AnimInst;

void AllocAnimStreamBuffers(void);
void FreeAnimStreamBuffers(void);
void FreeAnimationInstance(AnimInst* a);
int GetMaxStreamedAnims(void);

#endif
