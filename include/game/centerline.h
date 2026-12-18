#ifndef GAME_CENTERLINE_H
#define GAME_CENTERLINE_H
// A track's line (the centre line or a racing line) as loaded from its ideal-line resource: idealres.cpp relocates it in
// place and idealline.cpp walks it. The points form a ring; a point's ilpos is its 16.16 position along the line.
#include "game/common.h"
#include "game/v2.h"

struct LineInfo;  // aiexc.h
struct ResExt;  // idealres.cpp: an extension block chained after the points

static inline f32 ILerpT(f32 t, f32 a, f32 b) { return a + t * (b - a); }

struct IdealPoint {
    // Point and heading at fraction t of the way to the next point (names unproven).
    void PosAt(f32 t, V2* o) const {
        o->x = ILerpT(t, pos.x, next->pos.x);
        o->y = ILerpT(t, pos.y, next->pos.y);
    }
    void DirAt(f32 t, V2* o) const {
        o->x = ILerpT(t, dir.x, next->dir.x);
        o->y = ILerpT(t, dir.y, next->dir.y);
    }
    V2 pos;            // offset 0x0
    V2 dir;            // offset 0x8
    u32 ilpos;         // offset 0x10 (16.16)
    IdealPoint* next;  // offset 0x14
    f32 len;           // offset 0x18
    f32 dist;          // offset 0x1C
    f32 speed;         // offset 0x20
    f32 curvature;         // offset 0x24
    f32 width;         // offset 0x28
    f32 lateral_offset;        // offset 0x2C (idealres: lateral)
    f32 lon;           // offset 0x30
    u8 type;           // offset 0x34
    u8 section;        // offset 0x35
    u8 pad36[6];
};

// The resource's header: its size and the size of the relocated segment.
struct ResHeader {
    u32 resSize;  // offset 0x0
    u32 segSize;  // offset 0x4
};

// The resource as loaded and relocated (idealres.cpp's messages name it: "ideal: bad IdealLineRes version").
struct IdealLineRes {
    f32 Length(int type) const { return len[type]; }
    int Count(void) const { return total >> 16; }  // points in the ring (total = count << 16)
    IdealPoint* Points(void) const { return points; }  // the ring's first point; name of the getter unproven

    ResHeader hdr;       // offset 0x0
    f32 len[4];          // offset 0x8 (per point type)
    u32 total;           // offset 0x18 (16.16)
    IdealPoint* points;  // offset 0x1C
    IdealPoint* start;   // offset 0x20
    ResExt* ext;         // offset 0x24
    LineInfo* blips;     // offset 0x28: the line's tuning (lineinfo.cpp)
    s32 nrelocs;         // offset 0x2C
    u32 relocs[1];       // offset 0x30
};

#endif
