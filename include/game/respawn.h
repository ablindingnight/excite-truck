#ifndef GAME_RESPAWN_H
#define GAME_RESPAWN_H

#include "game/rmtx.h"

struct IdealPoint;
class ValueNode;

// Where a car is put (placecar.cpp): frame, velocity, optional ideal-line point and signed surface flags. The place-only
// functions (PlaceCarOnGround, CalculateCarPositionAndDirection, PlaceCarAtTeleport, ...) fill just this part.
struct CarPlace {  /* Helper name unproven */
    ValMatrix place;       // offset 0x0
    ValVec3 vel;      // offset 0x30
    IdealPoint* line_start_point;        // offset 0x3C
    s16 surface_flags; // offset 0x40: signed surface flags
};

// A car's start pose (InitCarStart): the place plus how the car starts.
struct Respawn : CarPlace {
    s32 mode;   // offset 0x44
    s32 unk48;  // offset 0x48
    ValueNode* ai_settings;  // offset 0x4C: the car's own AI values, or 0
};

extern "C" int HandleCarRespawn(Respawn* out, int car, int mode);
extern "C" int QueryTutorialTask(Respawn* out, int car, int mode);
extern "C" int GetMasterRespawn(int car, Respawn* out, int mode);

#endif
