#ifndef GAME_IDEALRES_H
#define GAME_IDEALRES_H
// Center and racing line resources. ilresmgr chooses the files and asks for a shared progress scale.
#include "game/common.h"

struct IdealPoint;
struct ResExt;
struct IdealLineRes;

int IdealPointTurnsCounterclockwise(IdealPoint* point);
ResExt* FindIdealLineExtType0(IdealLineRes* res);
IdealLineRes* LoadIdealLineResource(const char* name);
void FreeIdealLineResources(IdealLineRes** line_resource);
void MapRacingLineToCenterLine(IdealLineRes* a, IdealLineRes* b);
ResExt* FindNextIdealLineExtType2(IdealLineRes* res, ResExt* prev);

#endif
