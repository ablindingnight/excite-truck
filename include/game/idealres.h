#ifndef GAME_IDEALRES_H
#define GAME_IDEALRES_H
// idealres.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

struct IdealPoint;
struct ResExt;
struct IdealLineRes;

extern "C" {
int IdealPointTurnsCounterclockwise(IdealPoint* point);
ResExt* FindIdealLineExtType0(IdealLineRes* res);
IdealLineRes* LoadIdealLineResource(const char* name);
void FreeIdealLineResources(IdealLineRes** line_resource);
void MapRacingLineToCenterLine(IdealLineRes* a, IdealLineRes* b);
ResExt* FindNextIdealLineExtType2(IdealLineRes* res, ResExt* prev);
}

#endif
