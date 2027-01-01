#ifndef GAME_MODELPOOL_H
#define GAME_MODELPOOL_H
// Unused: terchunk.cpp has zero chunks on every US track. See modelpool.cpp for the slot and buffer lifetimes.
#include "game/common.h"

struct ModelPool;
struct ModelSlot;

ModelPool* CreateModelPool(s32 count, s32 max, s32 slotSize);
void DeleteModelPool(ModelPool* pool);
void UpdateModelPool(ModelPool* pool);
ModelSlot* AcquireModelSlot(ModelPool* pool, const char* name, s32 arg);
void ReleaseModelSlot(ModelSlot* slot);
s32 GetModelSlotInstance(ModelSlot* slot);
void RequestModelSlot(ModelSlot* slot, int);
s32 GetModelSlotState(ModelSlot* slot);

#endif
