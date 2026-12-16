#ifndef GAME_ILPOS_H
#define GAME_ILPOS_H
// A position on a centre line: the segment's start point, the fraction along it and a mode (idealline.cpp).
// One declaration for every unit (port ODR work, 2026-11-16). Names unproven.
#include "game/centerline.h"

struct ILPos {
    ILPos(void) {
        seg = 0;
        mode = 10000;
        t = 0.0f;
    }
    ILPos(IdealPoint* s, f32 f, s32 m) {
        seg = s;
        t = f;
        mode = m;
    }
    // Point and heading on the line at this position (method names unproven).
    void Pos(V2* o) const { seg->PosAt(t, o); }
    void Dir(V2* o) const { seg->DirAt(t, o); }
    bool Valid(void) const { return seg != 0; }  // name unproven
    // Distance along the line at this position (zone).
    f32 Dist(void) const { return seg->dist + seg->len * t; }
    IdealPoint* seg;  // offset 0x0
    f32 t;            // offset 0x4
    s32 mode;         // offset 0x8
};

#endif
