#ifndef GAME_MGROUP_H
#define GAME_MGROUP_H
// Named terrain changes. Physics sets the region weights and the overhead map draws the matching models.
#include "game/common.h"

struct MorphGroup;

MorphGroup* FindMorphGroupByName(const char* name);
void SetMorphGroupPosition(MorphGroup* group, f32 t);
int CheckRegionExists(MorphGroup* group, int region);
void LoadMorphAndRegionData(void);
void UnloadMorphGroups(void);
void ResetAllMorphGroups(void);
void DrawMorphGroups(void);

#endif
