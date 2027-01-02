// Far terrain in Excite Race, Challenge, Versus, Tutorial and replays. All eight terchunk.val files have
// chunklist count 0. The distant scenery here comes from farmodel.mod and farmodel_2.mod where present.
// 1. World setup loads the two models independently. DrawTerChunks draws the first with culling reversed in
//    mirror mode, then the second with no culling. World teardown unloads them.
// 2. With one view, world.cpp saves the followed truck's position for prefetch. UpdateTerrainChunkStreaming
//    runs but does nothing. The request stays set until the next InitTerrainChunks.
// 3. DrawVisibleTerChunks makes a texture scroll command but has no chunk instances to draw.
// Unused: the moving window of chunk models and the disabled-terrain branch.
// Talks to: world, groundvis, partemit, model, res, bonemgr.
#include "game/mem.h"
#include <stdio.h>
#include "game/common.h"
#include "game/modelpool.h"
#include "game/res.h"
#include "game/world.h"
#include "game/model.h"
#include "game/mrender.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/plainvec.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/menu.h"
#include "game/halfblack.h"
#include "game/mathutil.h"
#include "game/carbody.h"
#include "game/carinfo.h"
#include "game/raceopts.h"
#include <revolution/MTX/vec.h>
#include <math.h>
#include "game/vec3_inl.h"
#include "game/heightfld.h"
#include "game/terchunk.h"

struct BoneCmd;


// CarInfo: game/carinfo.h.

struct TerrainChunk {
    // Unused: "chunk<i>" from terchunk.val; the nearest one to the camera centres the drawn window.
    ValV3 pos;     // offset 0x0
    // Unused: the pooled slot for "trk<i>.mo0", requested while the chunk is in the window.
    ModelSlot* slot;  // offset 0xC
};

struct VisibleList {
    // Unused: model instances DrawTerChunks drew this frame, for DrawVisibleTerChunks' scrolling pass.
    s32 insts[0x20];  // offset 0x0
    // Always 0: reset each DrawTerChunks, and no chunk is ever drawn (terchunk.val counts are all 0).
    u32 count;        // offset 0x80
};

int gMultiViewTerChunkRange = 7;              // chunk window
int gForcedTerChunk = -1;             // forced chunk; only InitTerrainChunks sets it (to -1)
int gTerrainChunkCount;                  // chunk count
TerrainChunk* gTerrainChunks;        // chunks
ModelPool* gTerrainChunkModels;           // chunk models
s32 gFarModel;                  // far model
s32 gFarModel2;                  // two-sided far model
int gSingleViewTerChunkRange;                  // chunk window with one view
u8 gTerChunksDisabled;                   // Never set. Would skip chunk and far model draws.
int gTerChunkPrefetch;                  // prefetch chunk; nothing reads it
u8 gTerChunkPrefetchRequested;                   // prefetch requested
int gNearestTerChunks[4];               // nearest chunk per view; nothing reads it
VisibleList gVisibleTerChunks;          // drawn chunk models
ValVec3 gTerChunkPrefetchPos;              // prefetch position


// Unused: both view ranges are 7. Only a nonempty chunk list would need a range.
int GetTerChunkRange(void) { return GetViewCount() == 1 ? gSingleViewTerChunkRange : gMultiViewTerChunkRange; }

// Loads the far model if the resource exists. Returns -1 if missing.
s32 CreateFarModelInstance(const char* name) {
    s32 inst = -1;
    if (ResourceExists(name)) {
        inst = mrModelLoad(name, 0, 0);
    }
    return inst;
}

// Unloads a far terrain model and resets its handle to -1 if it was loaded.
void UnloadTerChunkModel(s32* inst) { UnloadModelHandle(inst); }

// Unused: find the nearest chunk below squared distance 1e8, defaulting to index 0.
int FindNearestTerChunk(const ValVec3* pos) {
    f32 best = 1e8f;
    int nearest = 0;
    for (int i = 0; i < gTerrainChunkCount; i++) {
        f32 d = PSVECSquareDistance(pos, &gTerrainChunks[i].pos);
        if (d < best) {
            best = d;
            nearest = i;
        }
    }
    return nearest;
}

// Unused: walk the circular window in dir, stopping at its width or the chunk count, whichever comes first.
int GetTerChunkInWindow(int center, int range, int dir, int k) {
    if (k >= gTerrainChunkCount) {
        return -1;
    }
    if (k >= range * 2 + 1) {
        return -1;
    }
    return (dir * (k - range) + (gTerrainChunkCount * 100 + center)) % gTerrainChunkCount;
}

// Unused: would supply the followed truck's saved position so the game could load nearby terrain chunks.
// All eight terrain chunk lists are empty, so the streaming update skips that step.
ValVec3* GetTerChunkPrefetchPos(void) { return &gTerChunkPrefetchPos; }

// Read chunklist count, load the far models and reset prefetch and draw state. With count zero the chunk
// array and model pool stay null.
void InitTerrainChunks(void) {
    gSingleViewTerChunkRange = 7;
    ValueTable* table = LoadValueTable("terchunk.val");
    ValueNode* list = table->FindChild("chunklist");
    gTerrainChunkCount = list->GetIntValue("count");
    if (gTerrainChunkCount > 0) {
        gTerrainChunks = new ("terchunk") TerrainChunk[gTerrainChunkCount];
        gTerrainChunkModels = CreateModelPool(gTerrainChunkCount, 0x20, 0x20000);
        for (int i = 0; i < gTerrainChunkCount; i++) {
            TerrainChunk* c = &gTerrainChunks[i];
            char key[0x20];
            sprintf(key, "chunk%d", i);
            const ValVec3& v = list->GetVec3(key);
            c->pos.x = v.x;
            c->pos.y = v.y;
            c->pos.z = v.z;
            char name[0x20];
            sprintf(name, "trk%d.mo0", i);
            c->slot = AcquireModelSlot(gTerrainChunkModels, name, 0);
        }
    } else {
        gTerrainChunks = NULL;
        gTerrainChunkModels = NULL;
    }
    FreeValueTable(table);
    gFarModel = CreateFarModelInstance("farmodel.mod");
    if (gFarModel != -1) {
        DebugPrint("terchunk: has farmodel");
    }
    gFarModel2 = CreateFarModelInstance("farmodel_2.mod");
    if (gFarModel2 != -1) {
        DebugPrint("terchunk: has two-sided farmodel");
    }
    gForcedTerChunk = -1;
    gTerChunkPrefetchPos.x = 0.0f;
    gTerChunkPrefetchPos.y = 0.0f;
    gTerChunkPrefetchPos.z = 0.0f;
    gTerChunkPrefetchRequested = 0;
    gTerChunkPrefetch = -1;
    for (int i = 0; i < 4; i++) {
        gNearestTerChunks[i] = -1;
    }
    gVisibleTerChunks.count = 0;
}

// Unload the far models and clear both counts. The chunk cleanup loops have no work.
void FreeTerChunks(void) {
    UnloadTerChunkModel(&gFarModel2);
    UnloadTerChunkModel(&gFarModel);
    for (int i = 0; i < gTerrainChunkCount; i++) {
        ReleaseModelSlot(gTerrainChunks[i].slot);
    }
    if (gTerrainChunkCount > 0) {
        DeleteModelPool(gTerrainChunkModels);
        gTerrainChunkModels = NULL;
        delete[] gTerrainChunks;
        gTerrainChunks = NULL;
    }
    gTerrainChunkCount = 0;
    gVisibleTerChunks.count = 0;
}

// Draws farmodel.mod with cull mode 2 (1 in mirror mode), then farmodel_2.mod with cull mode 0, each
// through its own model queue, and puts the cull mode back.
void DrawTerrainFarModels(void) {
    RaceOpts* f = GetWorldRaceOpts();
    int mode = 2;
    if ((f->flags >> 1) & 1) {
        mode = 1;
    }
    mode = SwapCullMode(mode);
    if (gFarModel != -1) {
        BeginModelQueue();
        mrModelDraw(gFarModel);
        DrawAllTexPriorities();
    }
    SwapCullMode(0);
    if (gFarModel2 != -1) {
        BeginModelQueue();
        mrModelDraw(gFarModel2);
        DrawAllTexPriorities();
    }
    SwapCullMode(mode);
}

// Clear the drawn list and draw the far models. Unused: the fallback needs gTerChunksDisabled set, and
// the camera window below needs a positive chunk count.
void DrawTerChunks(void) {
    gVisibleTerChunks.count = 0;
    if (gTerChunksDisabled) {
        int ground_hint = GetCarInfo(GetViewTargetCar(-1))->draw->hint;
        if (ground_hint >= 0) {
            OnHeightfieldFallback(ground_hint);
        }
        return;
    }
    if (gTerrainChunkCount == 0) {
        DrawTerrainFarModels();
        return;
    }
    ValMatrix* cam = GetCameraMatrix();
    int center = FindNearestTerChunk(&cam->pos);
    gNearestTerChunks[GetCurrentViewIndex()] = center;
    TerrainChunk* next = &gTerrainChunks[(center + 1) % gTerrainChunkCount];
    ValVec3 v;
    InverseTransformPoint(&v, next->pos, cam);
    int dir = 1;
    if (v.z < 0.0f) {
        dir = -1;
    }
    int range = GetTerChunkRange();
    if (gForcedTerChunk >= 0) {
        range = 0;
        center = gForcedTerChunk;
    }
    int idx;
    for (int k = 0; (idx = GetTerChunkInWindow(center, range, dir, k)) >= 0; k++) {
        TerrainChunk* c = &gTerrainChunks[idx];
        RequestModelSlot(c->slot, 0);
        s32 inst = GetModelSlotInstance(c->slot);
        if (inst != -1) {
            DrawModelWithMask(inst, -13);
            if (gVisibleTerChunks.count < 0x20) {
                gVisibleTerChunks.insts[gVisibleTerChunks.count++] = inst;
            }
        }
    }
    DrawTerrainFarModels();
}

// Runs but does nothing with count zero, even when a prefetch has been requested.
void UpdateTerrainChunkStreaming(void) {
    if (gTerrainChunkCount > 0) {
        gTerChunkPrefetch = -1;
        if (gTerChunkPrefetchRequested) {
            ValVec3 p = *GetTerChunkPrefetchPos();
            int center = FindNearestTerChunk(&p);
            gTerChunkPrefetch = center;
            int range = GetTerChunkRange();
            int idx;
            for (int k = 0; (idx = GetTerChunkInWindow(center, range, 1, k)) >= 0; k++) {
                RequestModelSlot(gTerrainChunks[idx].slot, 0);
            }
        }
        gTerChunkPrefetchRequested = 0;
        UpdateModelPool(gTerrainChunkModels);
    }
}

// Make a scroll command from world time. The loop has no drawn chunks to apply it to.
void DrawVisibleTerChunks(void) {
    f32 frac = (f32)fmod(GetWorldTime(), 1.0);
    s32 scrollCmd = (s32)mrCreateTextureScrollCommand(1.0f - frac, 0.0f, 50.0f);
    ValMatrix m;
    m.Identity();
    for (int i = 0; i < (int)gVisibleTerChunks.count; i++) {
        DrawModelMasked(gVisibleTerChunks.insts[i], &m, scrollCmd, 8);
    }
}

// Replace the saved position and leave the request set (see top).
void RequestTerChunkPrefetch(const ValVec3* pos) {
    gTerChunkPrefetchPos = *pos;
    gTerChunkPrefetchRequested = 1;
}

// Unused: the interlude player never reaches this check. An empty list would return 0.
int CountLoadingTerChunks(void) {
    if (gTerrainChunkCount > 0) {
        int n = 0;
        for (int i = 0; i < gTerrainChunkCount; i++) {
            if (GetModelSlotState(gTerrainChunks[i].slot) == 1) {
                n++;
            }
        }
        return n;
    }
    return 0;
}

