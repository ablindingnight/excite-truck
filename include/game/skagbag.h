#ifndef GAME_SKAGBAG_H
#define GAME_SKAGBAG_H

// Ground object positions shared across terrain detail levels. Each point has one list slot per material.
#include "game/simplearray.h"

struct ObjList;
struct SetPlacer;

// Placement point in a SkagBag. Stores coordinates, an ID, a quadrant field
// and six object-list pointers resolved through the set placer.
struct SkagPoint {
    SkagPoint(void);
    // After Place, the step from the cell centre toward corner quad (from Scatter's 0-2 point); y goes toward quad + 1.
    f32 x;         // offset 0x0
    // After Place, the step toward corner quad + 1 (Scatter's random 0-2 before); DrawNode offsets the object by it.
    f32 y;         // offset 0x4
    // Point ID kept when copying a point between bags. Used for all six object lists and passed on when drawing.
    u16 id;        // offset 0x8
    // Quadrant 0 to 3 chosen by Place. Ground drawing uses this corner for x and the next corner modulo four for y.
    u16 quad;      // offset 0xA
    // One object list per ground material (6), from the set placer by id (ResolveBag); a null slot places nothing.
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
