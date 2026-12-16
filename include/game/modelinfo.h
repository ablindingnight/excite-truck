#ifndef GAME_MODELINFO_H
#define GAME_MODELINFO_H
// A loaded "MODL" model resource (model.cpp: LoadModelInfo loads one by name, GetModelInfo by index): its draw
// elements, surface lists, extras, bounding sphere and box. One declaration for every unit (port ODR work,
// 2026-11-16; carmodel/waterpool radius+center and chunks count/texs were views). Names unproven.
#include "game/common.h"
#include "game/surf.h"
#include "game/valvec3.h"

struct TexNode;

// Indexed models store the triangle count where an NDL2 surface stores its vertex pointer.
struct IndexedSurface {
    u32 magic;
    u8 pad4[0x1C];
    s32 ntris;  // offset 0x20
};

union MPrim {
    Surf surface;           // NDL2
    IndexedSurface indexed; // SIND
};

struct MSurf {
    u32 type;           // offset 0x0
    char name[16];      // offset 0x4
    TexNode* tex[1];    // offset 0x14 (one per instance)
};

struct MSurfList {
    s32 n;           // offset 0x0
    MSurf** surfs;   // offset 0x4
};

struct MElem {
    s32 bit;          // offset 0x0
    u32 flags;        // offset 0x4
    MSurfList* list;  // offset 0x8
    MPrim* prim;      // offset 0xC
};

struct MExtra {
    u32 tag;     // offset 0x0
    u32 size;    // offset 0x4
    s32 n;       // offset 0x8
};

struct ModelInfo {
    s32 nElems;           // offset 0x0
    MElem* elems;         // offset 0x4
    s32 nLists;           // offset 0x8
    MSurfList** lists;    // offset 0xC
    s32 nExtras;          // offset 0x10
    MExtra** extras;      // offset 0x14
    s32 maxInst;          // offset 0x18
    f32 radius;           // offset 0x1C
    ValVec3 center;         // offset 0x20
    f32 box[6];           // offset 0x2C
    u32 pad44;
};

typedef ModelInfo* (*ModelLoader)(const char* name);
extern "C" ModelInfo* LoadModelWithLoader(ModelLoader load, const char* name);
extern "C" char* GetImageRefName(const MElem* elem);
extern "C" s32 GetModelDataTriCount(const MPrim* model);

#endif
