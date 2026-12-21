#ifndef GAME_SKAGBAG_H
#define GAME_SKAGBAG_H

// Track-object spatial grid nodes and placement buckets (skagbag.cpp; used by groundvis and tedash).
#include "game/simplearray.h"

struct ObjList;
struct SetPlacer;

struct SkagPoint {
    SkagPoint(void);
    f32 x;         // offset 0x0
    f32 y;         // offset 0x4
    u16 id;        // offset 0x8
    u16 quad;      // offset 0xA
    ObjList* slots[6];  // offset 0xC

    void Place(const f32* pt, f32 size, f32 mid);
    void Unplace(f32* out, f32 size) const;
};

struct SkagBag : DynamicSimpleArray<SkagPoint> {
    void Scatter(SkagPoint* point, int j);
    SkagBag(ValueNode* node);
    SkagBag(SkagBag** src, ValueNode* node, int rad, s32** used);
};

extern "C" {
void LoadSkagBags(void);
void FreeSkagBags(void);
void ClearSkagOwnerFilter(void);
void SetSkagOwnerFilter(s32 owner);
void ResolveSkagGrids(SetPlacer* ctx);
SkagBag* GetSkagBag(s32* used, s16 x, s16 y, s16 rad, int owner);
}

#endif
