#ifndef GAME_MODELINFO_H
#define GAME_MODELINFO_H
// Loaded "MODL" model resource (model.cpp): draw elements, surface lists, extras, and bounding
// sphere/box (used by carmodel, chunks, waterpool, and model).
#include "game/common.h"
#include "game/surf.h"
#include "game/valvec3.h"

struct TexNode;

// Indexed models store the triangle count where an NDL2 surface stores its vertex pointer.
struct IndexedSurface {
    // Surf::magic's word: GetModelDataTriCount reads it as surface.magic ('SIND' or 'NDL2'), never by this name.
    u32 magic;
    u8 pad4[0x1C];
    // Only SIND uses this count. All US model surfaces are NDL2, so the tree loader uses nverts minus two.
    s32 ntris;  // offset 0x20
};

union MPrim {
    Surf surface;           // NDL2
    IndexedSurface indexed; // SIND
};

// MSurfList entry with a type, texture name and texture nodes indexed by model instance.
struct MSurf {
    // Surface type used for queuing and texture selection. Type 7 gets a Z-only texture based on the first surface.
    u32 type;           // offset 0x0
    // Source texture name before instance remapping. Image references take it from the first surface in the list.
    char name[16];      // offset 0x4
    TexNode* tex[1];    // offset 0x14 (one per instance)
};

struct MSurfList {
    // Number of surface pointers in this list. The loader swaps it before relocating the individual pointers.
    s32 n;           // offset 0x0
    // Array of surface pointers. mrModelFixup swaps and relocates the array pointer and each entry.
    MSurf** surfs;   // offset 0x4
};

// A ModelInfo element that pairs a primitive with the surface list used to draw it.
struct MElem {
    // Bit number for the element mask. The light range pass tests for index 2 directly.
    s32 bit;          // offset 0x0
    // Flag 1 forwards the bone command. When clear, the render node gets 0xFFFFFFFF even for a supplied command.
    u32 flags;        // offset 0x4
    // Surface list relocated against the model base. Image lookup takes the name of its first surface.
    MSurfList* list;  // offset 0x8
    // Primitive record holding the element's Surf; byte-swapped and relocated from file offset in mrModelFixup.
    MPrim* prim;      // offset 0xC
};

// A tagged ModelInfo extra. The tag tells the reader how to interpret the data.
struct MExtra {
    // Extra type: 'MRJT' joints, 'MRBN' bones or 'SPHL' spheres (mrModelFixup panics on others); lookups match it.
    u32 tag;     // offset 0x0
    // Fixup swaps this size but follows the offset table to each extra and selects its handler by tag.
    u32 size;    // offset 0x4
    // Joint and bone counts use this word. In an SPHL extra the first sphere center starts here instead.
    s32 n;       // offset 0x8
};

// Model metadata referenced by gModelNodes. Groups the elements, surface
// lists and extra chunks with their counts and the model bounds.
// ModelInfo::lists: the nLists surface lists (fixup relocates them); instancing, release and type tests walk them.
// ModelInfo::nExtras: extras in use (swapped); tag lookups loop over them. Fixup takes counts < 16000 as swapped.
// ModelInfo::nLists: surface lists in use (swapped on load); fixup, instancing, release and type tests loop to it.
struct ModelInfo {
    s32 nElems;           // offset 0x0
    // The nElems element records: mrModelFixup turns the file offset into a pointer (swapped on the first load).
    MElem* elems;         // offset 0x4
    s32 nLists;           // offset 0x8
    MSurfList** lists;    // offset 0xC
    s32 nExtras;          // offset 0x10
    // The model loader relocates both the table and each extra pointer before dispatching on the extra's tag.
    MExtra** extras;      // offset 0x14
    // Exclusive upper bound on a new model instance index. A known model and index pair is reused before this check.
    s32 maxInst;          // offset 0x18
    // Bounding-sphere radius about center (swapped with it on load); culling, the car shadow and splash size use it.
    f32 radius;           // offset 0x1C
    // Bounding-sphere centre in model axes; draws move it into the frame to cull, shadows and splashes add it.
    ValVec3 center;         // offset 0x20
    f32 box[6];           // offset 0x2C: min x, max x, min y, max y, min z, max z
    // Matches the resource length in bytes for 2419 US models. Fixup swaps it but never uses it to find the elements.
    u32 pad44;
};

typedef ModelInfo* (*ModelLoader)(const char* name);

char* GetImageRefName(const MElem* elem);
s32 GetModelDataTriCount(const MPrim* model);
ModelInfo* LoadModelWithLoader(ModelLoader load, const char* name);

#endif
