#ifndef GAME_PLACECAR_H
#define GAME_PLACECAR_H
// placecar.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

struct CarPlace;
struct Respawn;
struct ILPos;
struct ObjTeleport;
class LineFollower;

extern "C" {
void PlaceCarOnGround(CarPlace* placement, const V2* pos, const V2* dir);
void PlaceCarOnLine(CarPlace* placement, LineFollower* follower, f32 side, f32 dist);
void PlaceCarAtLinePos(CarPlace* placement, const ILPos* line_pos, f32 side);
void PlaceCarAtLineOffset(CarPlace* placement, LineFollower* follower, f32 side, f32 dist);
void PlaceCarAtTeleport(CarPlace* placement, const ObjTeleport* teleport);
void InitCarStart(Respawn* respawn, int car, int mode);
}

#endif
