#ifndef GAME_UMAT_H
#define GAME_UMAT_H
// Track ground materials, road textures and the shared settings from umat.val.
#include "game/common.h"

struct UMatTex {
    // One of four road texture names. A missing numbered key falls back to road_tex. Also names the active decal slot.
    const char* name;  // offset 0x0
    // Road texture handle retained for release. Ground shutdown forgets each valid handle and resets it to -2.
    s32 tex;           // offset 0x4
};

// The random size of one kind of ground object.
struct ObjScale {
    // Lower random scale bound. Dragging caps it at max before applying the 0.05 floor.
    f32 min;   // offset 0x0
    // Upper random scale bound. Dragging caps it at 10 before applying min as the floor.
    f32 max;   // offset 0x4
    // Cleared after randomizing 16 entries. Only the unused terrain editor can request a fresh batch on the next draw.
    u8 dirty;  // offset 0x8
};

// What the terrain editor (tedash) can change of one kind of ground object.
struct ObjItem {
    // Unused terrain editor. Would borrow the placement name for both the object list and the selected item label.
    const char* name;  // offset 0x0
    // Unused terrain editor. Points to the placement weight, adjusted by half the drag delta and clamped to 0-128.
    s32* density;      // offset 0x4
    // Points into the placer. Editing either scale bound marks that same range dirty.
    ObjScale* scale;   // offset 0x8
};

struct GMat;
struct SetPlacer;
// A named ground set with a material, a placer, four road texture slots and a sky model.
struct UMat {
    void Free(void);

    // Name from the material node. Both the graphics material and the set placer are looked up by this string.
    const char* name;  // offset 0x0
    // Material found by set name. Supplies active ground layers and surface types. The editor dropdown is unused.
    GMat* material;            // offset 0x4
    // Ground set changes resolve grids with this placer, found by material name. Drawing uses the active set's placer.
    SetPlacer* set_placer;            // offset 0x8
    // Four road textures. Each road_tex1 through road_tex4 name falls back to road_tex and supplies a decal name.
    UMatTex road[4];   // offset 0xC
    // Sky model instance for this material, or -1 if no model loaded. SetSkyOrDefault receives either value.
    s32 sky;           // offset 0x2C
};

ValueTable* LoadTableWithLoader(ValueTable* (*loader)(const char*), const char* name);
void LoadUmat(void);
void FreeUMats(void);
void LoadUMats(void);
UMat* GetUMat(u32 i);
ValueNode* GetUMatGlobalParams(void);

#endif
