#ifndef GAME_SKAGBAG_H
#define GAME_SKAGBAG_H

// Track-object spatial grid nodes and placement buckets (skagbag.cpp; used by groundvis and tedash).
#include "game/simplearray.h"

struct ObjList;
struct SetPlacer;

// Placement point in a SkagBag. Stores coordinates, an ID, a quadrant field
// and six object-list pointers resolved through the set placer.
struct SkagPoint {
    SkagPoint(void);
    f32 x;         // offset 0x0
    f32 y;         // offset 0x4
    // Point ID kept when copying a point between bags. Used for all six object lists and passed on when drawing.
    u16 id;        // offset 0x8
    // Quadrant 0 to 3 chosen by Place. Ground drawing uses this corner for x and the next corner modulo four for y.
    u16 quad;      // offset 0xA
    ObjList* slots[6];  // offset 0xC

    void Place(const f32* pt, f32 size, f32 mid);
    void Unplace(f32* out, f32 size) const;
};

// Dynamic array of SkagPoint entries used by the ground renderer. LoadSkagBags
// builds the root bags in gSkagBagTable for the grid.
struct SkagBag : DynamicSimpleArray<SkagPoint> {
    void Scatter(SkagPoint* point, int j);
    SkagBag(ValueNode* node);
    SkagBag(SkagBag** src, ValueNode* node, int rad, s32** used);
};

void LoadSkagBags(void);
void FreeSkagBags(void);
void ClearSkagOwnerFilter(void);
void SetSkagOwnerFilter(s32 owner);
void ResolveSkagGrids(SetPlacer* ctx);
SkagBag* GetSkagBag(s32* used, s16 x, s16 y, s16 rad, int owner);

#endif
