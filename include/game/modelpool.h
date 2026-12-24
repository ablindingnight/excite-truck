#ifndef GAME_MODELPOOL_H
#define GAME_MODELPOOL_H
// modelpool.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

struct ModelPool;
struct ModelSlot;

extern "C" {
ModelPool* CreateModelPool(s32 count, s32 max, s32 slotSize);
void DeleteModelPool(ModelPool* pool);
void UpdateModelPool(ModelPool* pool);
ModelSlot* AcquireModelSlot(ModelPool* pool, const char* name, s32 arg);
void ReleaseModelSlot(ModelSlot* slot);
s32 GetModelSlotInstance(ModelSlot* slot);
void RequestModelSlot(ModelSlot* slot, int);
s32 GetModelSlotState(ModelSlot* slot);
}

#endif
