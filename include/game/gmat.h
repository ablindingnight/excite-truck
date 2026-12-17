#ifndef GAME_GMAT_H
#define GAME_GMAT_H
#include "game/common.h"

struct GMat;
struct FanCell;

// The output index batch; the input cell has the separate FanCell layout.
struct GBatch {
    u16* idx;
    u16 used;
    u16 count;
    void Add(u16 v) {
        if (used < count) {
            idx[used++] = v;
        }
    }
};

extern "C" {
void InitGmat(void);
void FreeGroundMaterials(void);
void CreateGMaterial(ValueNode* node, ValueNode* tune);
s32 LoadTextureWithLoader(s32 (*load)(const char*), const char* name);
GMat* FindGMatByName(const char* name);
void ResetGMatGeometry(GMat* g);
int BeginGroundBatch(GMat* g, GBatch* out, FanCell* in, s16 layer);
void EndGroundBatch(GMat* g, FanCell* ctx, GBatch* batch, s16 layer, f32 alpha);
void DrawGMatLayers(GMat* g);
void GetGMatVertex(GMat* g, ValVec3* out, int vertex_index);
int GetLayerCount(GMat* g);
const char* GetGMatLayerName(GMat* g, int layer_index);
s32 GetGMatLayerSurface(GMat* g, int layer, int offroad);
}

#endif
