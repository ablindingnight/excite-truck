#ifndef GAME_TOBJ_H
#define GAME_TOBJ_H
// A placed track object: graf's display nodes point at them, trackmod keeps them in lists, and TrackMod handlers get one
// per slot call. Names unproven (no retail symbols). The handler's own data starts at 0x2C.
#include "game/common.h"
#include "game/math_types.h"
#include "game/rvec.h"

struct ModelInfo;

struct TObj {
    void* Data(void) { return &d2C; }  // the handler's data (0x2C on)
    const void* Data(void) const { return &d2C; }

    s32 kind;         // offset 0x0 (1: it has a handler)
    s32 model;        // offset 0x4 (mrModelLoad handle)
    ModelInfo* info;  // offset 0x8
    TObj* next;       // offset 0xC
    s32 type;         // offset 0x10: which handler
    s32 slot;         // offset 0x14
    s32 piece1;       // offset 0x18: its piece in graf's list1
    s32 piece0;       // offset 0x1C: its piece in graf's list0
    RVec3 pos;        // offset 0x20
    s32 d2C;          // offset 0x2C: first word of the handler's data
    f32 d30;          // offset 0x30
    Mat3 rot;         // offset 0x34
};

#endif
