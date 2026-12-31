#ifndef GAME_ILPOS_H
#define GAME_ILPOS_H
// Position on a track centre line: segment start, fraction along the segment, and mode (idealline.cpp).
#include "game/centerline.h"

// CenterLine's position on the ideal line. The segment and fraction locate
// a point along it and give the direction and distance there.
struct ILPos {
    // Starts with no segment, a zero fraction and mode 10000.
    ILPos(void) {
        seg = 0;
        mode = 10000;
        t = 0.0f;
    }
    // Stores the segment, fraction and mode as given, without clamping the fraction.
    ILPos(IdealPoint* s, f32 f, s32 m) {
        seg = s;
        t = f;
        mode = m;
    }
    // Point and heading on the line at this position.
    void Pos(V2* o) const { seg->PosAt(t, o); }
    // Blends the segment's direction with the next one at t and writes both components without normalizing them.
    void Dir(V2* o) const { seg->DirAt(t, o); }
    // Accepts any non-null segment without checking the fraction or the next point.
    bool Valid(void) const { return seg != 0; }
    // Distance along the line at this position.
    f32 Dist(void) const { return seg->dist + seg->len * t; }
    IdealPoint* seg;  // offset 0x0
    f32 t;            // offset 0x4
    // A tag copied between positions, never tested: 10000 new, else 0 (clear, car update or reset, distance lookup).
    // A camera region would set its group mode, but no shipped camera file has region spheres.
    s32 mode;         // offset 0x8
};

#endif
