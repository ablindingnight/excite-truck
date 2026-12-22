// Terrain editing hooks and screen-to-ground picking.
#ifndef GAME_TERRPICK_H
#define GAME_TERRPICK_H

#include "game/common.h"

class ObjDesc;
struct PlacedObj;
struct RaceSetup;

extern "C" {
f32 GetRaceWallTextureHeight(void);
void TerrainPickEnd(void);
void TerrainPickBegin(void);
f32 GetTerrainPickDistanceBias(void);
void TerrEditModeEnter(void);
void TerrEditModeLeave(void);
void TerrEditModeUpdate(void);
void TerrEditModeDraw(void);
int TerrEditModeKey(int );
void TerrainPickObjectProps(void* editor_context, ValueNode* object_node, ValueNode* properties);
void OnObjectPlaced(ObjDesc* descriptor, PlacedObj* object);
void TerrainPickBeginObjects(RaceSetup* race);
void TerrainPickEndObjects(void);
int IsTerrainEditMode(void);
int IsTrackObjectsLoaded(void);
int AreTreesEnabled(void);
void TerrainExcavateCell(s32 , f32 , f32 );
void TerrainExcavateBegin(V2* min_corner, V2* max_corner);
void TerrainExcavateEnd(void);
int PickTerrainAtScreen(ValVec3* out, ValVec3* outNormal, s16* surface_flags, const ValMatrix* cam, int sx, int sy);
void TerrainPickAfterSolLoad(void);
void OnTrackAnimsAndSoundsUpdated(void);
}

#endif
