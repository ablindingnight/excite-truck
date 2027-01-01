#ifndef GAME_PLACECAR_H
#define GAME_PLACECAR_H
// placecar.cpp's functions that other files call, as it defines them. InitCarStart: each physics reset's start
// (carbody.cpp); the rest place the modes' own starts and the respawns, except PlaceCarOnLine, which other files use
// only in interlude.cpp's unused playback. See placecar.cpp's top.
#include "game/common.h"

struct CarPlace;
struct Respawn;
struct ILPos;
struct ObjTeleport;
class CenterLine;

void PlaceCarOnGround(CarPlace* placement, const V2* pos, const V2* dir);
void PlaceCarOnLine(CarPlace* placement, CenterLine* follower, f32 side, f32 dist);
void PlaceCarAtLinePos(CarPlace* placement, const ILPos* line_pos, f32 side);
void PlaceCarAtLineOffset(CarPlace* placement, CenterLine* follower, f32 side, f32 dist);
void PlaceCarAtTeleport(CarPlace* placement, const ObjTeleport* teleport);
void InitCarStart(Respawn* respawn, int car, int carType);

#endif
