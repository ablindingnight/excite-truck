#ifndef GAME_TOBJ_H
#define GAME_TOBJ_H
// Unused without track.grf. Display nodes would point to placed objects and trackmod would list them for
// TrackMod handlers. Each call gets one object with handler data starting at 0x2C.
#include "game/common.h"
#include "game/math_types.h"
#include "game/rvec.h"

struct ModelInfo;

// Track object passed to the model handler selected by type. Carries the model,
// position, rotation and handler data starting at param0.
// TObj::next: unused (no track.grf). Next object in its handler's list (swapped on load); handler draws walk it.
struct TObj {
    // Unused track graph accessor. Gives handlers writable data starting at param0 for operations such as swapping.
    void* Data(void) { return &param0; }  // the handler's data (0x2C on)
    // Returns a read-only pointer to the first handler word for the unused track graph's model builders.
    const void* Data(void) const { return &param0; }

    s32 kind;         // offset 0x0 (1: it has a handler)
    s32 model;        // offset 0x4 (mrModelLoad handle)
    // Unused: no track.grf ships. The model's info, relocated and fixed up on load; display lists are built from it.
    ModelInfo* info;  // offset 0x8
    TObj* next;       // offset 0xC
    s32 type;         // offset 0x10: which handler
    // Byte-swapped with model data. Only the unused fade draw reads it as an index from 0 through 47.
    s32 slot;         // offset 0x14
    s32 piece1;       // offset 0x18: its piece in graf's list1
    s32 piece0;       // offset 0x1C: its piece in graf's list0
    // Unused: no track.grf ships. World position (swapped on load); rotators, cross-fades and facing draws place by it.
    RVec3 pos;        // offset 0x20
    s32 param0;       // offset 0x2C: first word of the handler's data
    // Handler-specific second data word. Rotators use it as speed and cross-fades use it as the start value.
    f32 param1;       // offset 0x30
    // A rotator would apply its timed Y turn to this basis. The US tracks have no GRAF objects.
    Mat3 rot;         // offset 0x34
};

#endif
