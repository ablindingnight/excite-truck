#ifndef GAME_CENTERLINE_H
#define GAME_CENTERLINE_H
// idealres.cpp relocates the centre or racing line in place. idealline.cpp walks the ring of points.
// Each point's ilpos is its 16.16 position along the line.
#include "game/common.h"
#include "game/floatops.h"
#include "game/v2.h"

struct LineInfo;  // aiexc.h
struct ResExt;  // resext.h, an extension in the resource's linked list

// Point in an IdealLineRes ring. Stores position, direction, speed, curvature
// and width, with a link to the next point for interpolation.
struct IdealPoint {
    // Point and heading at fraction t of the way to the next point.
    void PosAt(f32 t, V2* o) const {
        o->x = Lerp(pos.x, next->pos.x, t);
        o->y = Lerp(pos.y, next->pos.y, t);
    }
    // Interpolates both direction components toward the next point at fraction t without normalizing the result.
    void DirAt(f32 t, V2* o) const {
        o->x = Lerp(dir.x, next->dir.x, t);
        o->y = Lerp(dir.y, next->dir.y, t);
    }
    // The point's ground (x, z), from the line resource.
    V2 pos;            // offset 0x0
    V2 dir;            // offset 0x8: unit vector toward the next point (OffsetIdealLine recomputes it)
    u32 ilpos;         // offset 0x10 (16.16): position along the line, read from the file
    // The ideal line forms a ring. AI interpolates curvature from this point to the next one.
    IdealPoint* next;  // offset 0x14
    f32 len;           // offset 0x18: distance to the next point
    f32 dist;          // offset 0x1C: running distance from the first point
    // SampleAhead interpolates speed. Orbit reads the current point directly. SpringCar's lift stays disabled.
    f32 speed;         // offset 0x20
    // AI interpolates curvature between ideal points. Active Orbit uses the current segment's value for boost
    // when factor > maxSf - 0.01 and dist < boostLon. The boost bounds pointer stays null.
    f32 curvature;         // offset 0x24
    // Full segment width used for AI track and lane limits, the wide test in Project and fixed camera offsets.
    f32 width;         // offset 0x28
    f32 lateral_offset;        // offset 0x2C (idealres: lateral): sideways offset from the reference line
    // Distance along the line at this ideal point. Proxer::Update adds the follower travel to it.
    f32 lon;           // offset 0x30
    // Indexes the line lengths. Type 3 also makes the AI replace its sampled speed ahead with 40.
    u8 type;           // offset 0x34
    // Ideal line section. AI multiplies the sampled width by 100 if the previous section's low bit is clear.
    u8 section;        // offset 0x35
    u8 pad36[6];
};

// The resource's header: its size and the size of the relocated segment.
struct ResHeader {
    // Version 30 requires 0x30 in this layout word. A mismatch releases the line even when the file is nonempty.
    u32 resSize;  // offset 0x0
    // Expected bytes per IdealPoint. The loader checks this stride before swapping any point records.
    u32 segSize;  // offset 0x4
};

// The resource as loaded and relocated (idealres.cpp's messages name it: "ideal: bad IdealLineRes version").
// IdealLineRes::start: first point of the point list (relocated on load); distance lookups, start slots begin there.
// IdealLineRes::ext: first of the extensions (types 0 and 2 ship); the swap, line time and road lines walk them.
struct IdealLineRes {
    // Uses type directly as an index into the four stored lengths.
    f32 Length(int type) const { return len[type]; }
    // Drops the fractional bits of total to size the obstacle index for one entry per line segment.
    int Count(void) const { return total >> 16; }  // points in the ring (total = count << 16)
    IdealPoint* Points(void) const { return points; }  // the ring's first point.

    // Version 30 requires segSize to match sizeof(IdealPoint) and resSize to equal 0x30.
    ResHeader hdr;       // offset 0x0
    f32 len[4];          // offset 0x8 (per point type)
    u32 total;           // offset 0x18 (16.16)
    // Base of the ideal point array. A packed position uses its upper 16 bits as the index into this array.
    IdealPoint* points;  // offset 0x1C
    IdealPoint* start;   // offset 0x20
    ResExt* ext;         // offset 0x24
    LineInfo* blips;     // offset 0x28: the line's tuning (lineinfo.cpp)
    // Number of relocation offsets. A swapping load swaps them, then swaps and rebases each word they point to.
    s32 nrelocs;         // offset 0x2C
    // Byte offsets to pointer words within the line. Fixup swaps each target word and adds the resource base.
    u32 relocs[1];       // offset 0x30
};

#endif
