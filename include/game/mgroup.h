#ifndef GAME_MGROUP_H
#define GAME_MGROUP_H
// mgroup.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

struct MorphGroup;

extern "C" {
MorphGroup* FindMorphGroupByName(const char* name);
void SetMorphGroupPosition(MorphGroup* group, f32 t);
int CheckRegionExists(MorphGroup* group, int region);
void LoadMorphAndRegionData(void);
void UnloadMorphGroups(void);
void ResetAllMorphGroups(void);
void DrawMorphGroups(void);
}

#endif
