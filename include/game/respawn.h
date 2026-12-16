#ifndef GAME_RESPAWN_H
#define GAME_RESPAWN_H

#include "game/rmtx.h"

struct IdealPoint;
class ValueNode;

// Where a car is put (placecar.cpp): its frame, velocity and line-hint node (-1 = find one). The place-only
// functions (PlaceCarOnGround, CalculateCarPositionAndDirection, PlaceCarAtTeleport, ...) fill just this part.
struct CarPlace {  /* Helper name unproven */
    ValMatrix place;       // offset 0x0
    ValVec3 vel;      // offset 0x30
    IdealPoint* line_start_point;        // offset 0x3C
    s16 hint;         // offset 0x40
};

// A car's start pose (InitCarStart): the place plus how the car starts.
struct Respawn : CarPlace {
    s32 mode;   // offset 0x44
    s32 unk48;  // offset 0x48
    ValueNode* ai_settings;  // offset 0x4C: the car's own AI values, or 0
};

#endif
