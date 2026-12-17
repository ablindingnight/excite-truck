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
GMat* FindGMatByName(const char* name);
s32 GetGMatLayerSurface(GMat* g, int layer, int offroad);
}

extern "C" int BeginGroundBatch(GMat* g, GBatch* out, FanCell* in, s16 layer);

extern "C" void EndGroundBatch(GMat* g, FanCell* ctx, GBatch* batch, s16 layer, f32 alpha);

#ifdef __cplusplus
extern "C" {
#endif
s32 LoadTextureWithLoader(s32 (*load)(const char*), const char* name);
#ifdef __cplusplus
}
#endif


#ifdef __cplusplus
extern "C" {
#endif
void CreateGMaterial(ValueNode* node, ValueNode* tune);
void DrawGMatLayers(GMat* g);
void FreeGroundMaterials(void);
const char* GetGMatLayerName(GMat* g, int layer_index);
void GetGMatVertex(GMat* g, ValVec3* out, int vertex_index);
int GetLayerCount(GMat* g);
void InitGmat(void);
void ResetGMatGeometry(GMat* g);
#ifdef __cplusplus
}
#endif

#endif
