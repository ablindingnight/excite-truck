#ifndef GAME_RESPAWN_H
#define GAME_RESPAWN_H
// Declares CarPlace, Respawn, and respawn-query hooks (HandleCarRespawn, GetMasterRespawn, QueryTutorialTask).
// HandleCarRespawn and GetMasterRespawn live in amaster.cpp, QueryTutorialTask in tutorial.cpp; used by placecar.

#include "game/rmtx.h"

struct IdealPoint;

// Where a car is put (placecar.cpp): frame, velocity, optional ideal-line point and signed surface flags.
// Place-only functions such as PlaceCarOnGround, CalculateCarPositionAndDirection and PlaceCarAtTeleport
// fill only this part.
struct CarPlace {
    // The pose to place (the model origin); SetState moves mtx back from it by the centre-of-mass offset.
    ValMatrix place;       // offset 0x0
    // Starting velocity, m/s: SetState gives it to the body (spin starts at 0); placers mostly aim it along rot.z.
    ValVec3 vel;      // offset 0x30
    // Starting point passed to the line follower on placement. All direct assignments here supply null.
    IdealPoint* line_start_point;        // offset 0x3C
    s16 surface_flags; // offset 0x40: signed surface flags
};

// A car's start pose (InitCarStart): the place plus how the car starts.
struct Respawn : CarPlace {
    // Grid placement gives mode 1 pit speed and mode 2 zero speed. Driver reset overwrites the initial control flags.
    s32 mode;   // offset 0x44
    // Start setup clears the whole record. Crush clears this field again after placing a car in a valid spawn slot.
    s32 unk48;  // offset 0x48
    ValueNode* ai_settings;  // offset 0x4C: the car's own AI values, or 0
};

int HandleCarRespawn(Respawn* out, int car, int mode);
int GetMasterRespawn(int car, Respawn* out, int mode);
int QueryTutorialTask(Respawn* out, int car, int mode);

#endif
