#ifndef GAME_PHOBLIST_H
#define GAME_PHOBLIST_H
// phoblist.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

struct PhobCell;
class CollVolume;

extern "C" {
void FindCellNeighbors(PhobCell** out, int* n, const ValVec3* pos);
void InitPhobList(void);
void FreePhobList(void);
PhobCell* GetPhobCell(const ValVec3* pos, f32 radius);
void RemovePhobFromCell(PhobCell* cell, CollVolume* phob);
void AddPhobNodeToCell(PhobCell* c, CollVolume* p);
}

#endif
