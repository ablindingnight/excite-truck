#ifndef GAME_RESEXT_H
#define GAME_RESEXT_H

#include "game/common.h"

// An extension block chained off an ideal-line resource (idealres.cpp byte-swaps them by type; aiskill reads a
// float out of one, FindIdealLineExtType0 finds it; xlobj draws the road lines of type 2). The payload is by type.
struct XPoint {
    // Road cell X from a type 2 line extension. Its lowest set bit selects the grid size for insertion.
    s16 x;    // offset 0x0
    // Second grid coordinate of the road object. The world position comes separately from the decoded line sample.
    s16 y;    // offset 0x2
    // Packed line position supplying the road object's location, tangent and distance for texture wrapping.
    s32 idx;  // offset 0x4
};

// Typed extension linked from IdealLineRes. Its payload can be read as words,
// floats or a point table with a count, cell size and width.
struct ResExt {
    // Selects the swap routine. Type 1 supplies the ideal line offset. Unknown types call GamePanic on swap.
    u32 type;      // offset 0x0
    // Next ideal line extension. The type 2 search starts at the head if the previous entry has no successor.
    ResExt* next;  // offset 0x4
    union {
        // Type 0 payload: data[0] (80 in all 66 that ship), fdata[1] the line time. No type 1 or 3 ships.
        u32 data[1];   // offset 0x8
        // GetCarRaceLineTime reads fdata[1] from the first type 0 extension and returns 60 if none exists.
        f32 fdata[1];
        struct {           // type 2: a line on the road
            // Type 2: road points in this grid (five per line, cells 64 to 4); swaps and racing-line adds loop to it.
            s32 count;     // offset 0x8
            // Grid cell size (64, 32, 16, 8 or 4 for a line's five grids); swapped on load, never read after.
            u32 cellSize;  // offset 0xC
            // Road line width (15 in 64 of 66 gridded lines, 30 or 35 in two); the first grid's sets u scale 1 / w.
            f32 width;     // offset 0x10
            // The count road points: cell x, y and a packed line position; AddRacingLine places a road object at each.
            XPoint pts[1]; // offset 0x14
        };
    };
};

#endif
