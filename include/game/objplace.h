#ifndef GAME_OBJPLACE_H
#define GAME_OBJPLACE_H
// Loads object placements and puts them into worlds.
#include "game/common.h"
#include "game/simplearray.h"
#include "game/umat.h"

struct SetPlacer;
struct ObjList;

extern "C" {
void InitGroundObjects(void);
void FreeObjectPlacerSets(void);
void AddSetPlacer(ValueNode* node);
SetPlacer* FindSetPlacerByName(const char* name);
void ResetSetPlacer(SetPlacer* set);
void DrawSetPlacer(SetPlacer* placer);
void UpdateSetPlacer(SetPlacer* placer);
ObjList* GetPlacedObjectList(SetPlacer* set, u16 id, int layer);
void QueueObjLoc(ObjList* list, const ValVec3* pos, u16 kind, f32 scale);
int GetGroundObjectLayerCount(SetPlacer* v);
void ExtractTweakersFromLayer(SimpleArray<ObjItem>* out, u8** clumpy, SetPlacer* set, int layer);
}

#endif
