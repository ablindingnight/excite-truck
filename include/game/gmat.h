#ifndef GAME_GMAT_H
#define GAME_GMAT_H
// Declares GBatch and the multi-layer ground material API for building and drawing terrain surface batches.
// Implemented by gmat.cpp; used by groundvis, objplace, tedash, tree, umat, and xlobj.
#include "game/common.h"

struct GMat;
struct FanCell;

// The output index batch; the input cell has the separate FanCell layout.
struct GBatch {
    u16* idx;  // The first word holds the number of indices that follow it. InitGroundBatch reserves it with Add(0).
    u16 used;  // Includes the count word. EndGroundBatch returns 24 minus used entries to the block.
    // Capacity of 24 slots including the count in slot zero. Add ignores writes when full.
    u16 count;
    // Appends one index and increments used if there is room, otherwise leaves the batch unchanged.
    void Add(u16 v) {
        if (used < count) {
            idx[used++] = v;
        }
    }
};

void InitGmat(void);
void FreeGroundMaterials(void);
void CreateGMaterial(ValueNode* node, ValueNode* tune);
s32 LoadTextureWithLoader(s32 (*load)(const char*), const char* name);
GMat* FindGMatByName(const char* name);
void ResetGMatGeometry(GMat* g);
int BeginGroundBatch(GMat* g, GBatch* out, FanCell* in, s16 half);
void EndGroundBatch(GMat* g, FanCell* ctx, GBatch* batch, s16 half, f32 alpha);
void DrawGMatLayers(GMat* g);
void GetGMatVertex(GMat* g, ValVec3* out, int vertex_index);
int GetLayerCount(GMat* g);
const char* GetGMatLayerName(GMat* g, int layer_index);
s32 GetGMatLayerSurface(GMat* g, int layer, int offroad);

#endif
