#ifndef GAME_OBJPLACE_H
#define GAME_OBJPLACE_H
// Ground model sets, point lookup and per-view drawing lists in objplace.cpp.
#include "game/common.h"
#include "game/simplearray.h"
#include "game/umat.h"

struct SetPlacer;
struct ObjList;

void InitGroundObjects(void);
void FreeObjectPlacerSets(void);
void AddSetPlacer(ValueNode* node);
SetPlacer* FindSetPlacerByName(const char* name);
void ResetSetPlacer(SetPlacer* set);
void DrawSetPlacer(SetPlacer* placer);
void UpdateSetPlacer(SetPlacer* placer);
ObjList* GetPlacedObjectList(SetPlacer* set, u16 id, int layer);
void QueueObjLoc(ObjList* list, const ValVec3* pos, u16 id, f32 alpha);
int GetGroundObjectLayerCount(SetPlacer* v);
void ExtractTweakersFromLayer(SimpleArray<ObjItem>* out, u8** clumpy, SetPlacer* set, int layer);

#endif
