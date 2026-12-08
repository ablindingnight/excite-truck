// Terrain chunks (0x80202218-0x80202BE4): the track's terrain split into chunks from
// terchunk.val, streamed in a window around the nearest chunk to the camera, plus the far
// models. Names are guesses apart from the file names, keys and messages.
#include "game/common.h"
#include "game/mathutil.h"
#include "game/carbody.h"
#include "game/carinfo.h"
#include "game/raceopts.h"
#include <revolution/MTX/vec.h>

extern "C" {
int sprintf(char* buf, const char* fmt, ...);
double fmod(double x, double y);
void DebugPrint(const char* fmt, ...);  // debug print
int ResourceExists(const char* name);       // resource exists
ValueTable* LoadValueTable(const char* name);
void FreeValueTable(ValueTable* table);
s32 mrModelLoad(const char* name, int a, int b);
void mrModelUnload(s32 inst);
void mrModelDraw(s32 inst);
void BeginModelQueue(void);
void DrawAllTexPriorities(void);
void DrawModelWithMask(s32 inst, int a);
void DrawModelMasked(s32 inst, const ValMatrix* m, s32 color, int flags);
s32 fn_802C7A3C(f32 a, f32 b, f32 c);
int SwapCullMode(int mode);
int GetViewCount(void);
int GetCurrentViewIndex(void);
int GetViewTargetCar(int a);
f32 GetWorldTime(void);
void fn_801DCEF0(int a);
}

struct ModelPool;
struct ModelSlot;

extern "C" {
ModelPool* CreateModelPool(s32 count, s32 max, s32 slotSize);
void DeleteModelPool(ModelPool* p);
void fn_802CE4F4(ModelPool* p);
ModelSlot* AcquireModelSlot(ModelPool* p, const char* name, s32 arg);
void ReleaseModelSlot(ModelSlot* s);
s32 GetModelSlotInstance(ModelSlot* s);
void RequestModelSlot(ModelSlot* s, int a);
int GetModelSlotState(ModelSlot* s);
}

void* operator new[](size_t size, const char* tag);

// Camera: common.h's PlainValMatrix.
// CarInfo: game/carinfo.h.
extern "C" {
PlainValMatrix* GetCameraMatrix(void);
CarInfo* GetCarInfo(int i);
}

struct ChunkPos : ValVec3 {
    ChunkPos(void) {}
};

struct TerrainChunk {
    ChunkPos pos;     // offset 0x0
    ModelSlot* slot;  // offset 0xC
};

struct VisibleList {
    s32 insts[0x20];  // offset 0x0
    u32 count;        // offset 0x80
};

ModuleTag lbl_8055ECB0;
static inline u32 InitialFFFFWord() { return 0xFFFF0000u; }
extern const u32 lbl_8055ECB8 = InitialFFFFWord();
static UnkStatic123 lbl_804888B8;
static inline u32 Initial7FWord() { return 0x7F000000u; }
extern const u32 lbl_8055ECBC = Initial7FWord();
int lbl_8055B410 = 7;              // chunk window
int lbl_8055B414 = -1;             // forced chunk
int gTerrainChunkCount;                  // chunk count
TerrainChunk* gTerrainChunks;        // chunks
ModelPool* gTerrainChunkModels;           // chunk models
s32 gFarModel;                  // far model
s32 gFarModel2;                  // two-sided far model
int lbl_8055ECD4;                  // chunk window in replays
u8 lbl_8055ECD8;                   // terrain disabled
int lbl_8055ECDC;                  // prefetch chunk
u8 lbl_8055ECE0;                   // prefetch requested
int lbl_804888D0[4];               // nearest chunk per player
VisibleList gVisibleTerChunks;          // drawn chunk models
ValVec3 lbl_80488964;              // prefetch position

static inline void Identity(ValMatrix* m) {
    m->basis[0].x = 1.0f;
    m->basis[0].y = 0.0f;
    m->basis[0].z = 0.0f;
    m->basis[1].x = 0.0f;
    m->basis[1].y = 1.0f;
    m->basis[1].z = 0.0f;
    m->basis[2].x = 0.0f;
    m->basis[2].y = 0.0f;
    m->basis[2].z = 1.0f;
    m->origin.x = 0.0f;
    m->origin.y = 0.0f;
    m->origin.z = 0.0f;
}


extern "C" {

int GetTerChunkRange(void) { return GetViewCount() == 1 ? lbl_8055ECD4 : lbl_8055B410; }

s32 CreateFarModelInstance(const char* name) {
    s32 inst = -1;
    if (ResourceExists(name)) {
        inst = mrModelLoad(name, 0, 0);
    }
    return inst;
}

void fn_802022A0(s32* inst) {
    if (*inst != -1) {
        mrModelUnload(*inst);
        *inst = -1;
    }
}

int FindNearestTerChunk(const ValVec3* pos) {
    f32 best = 1e8f;
    int nearest = 0;
    for (int i = 0; i < gTerrainChunkCount; i++) {
        f32 d = PSVECSquareDistance((const Vec*)pos, (const Vec*)&gTerrainChunks[i].pos);
        if (d < best) {
            best = d;
            nearest = i;
        }
    }
    return nearest;
}

// The k-th chunk of the window of +-range chunks around center, walking in dir; -1 past the end.
int GetTerChunkInWindow(int center, int range, int dir, int k) {
    if (k >= gTerrainChunkCount) {
        return -1;
    }
    if (k >= range * 2 + 1) {
        return -1;
    }
    return (dir * (k - range) + (gTerrainChunkCount * 100 + center)) % gTerrainChunkCount;
}

ValVec3* fn_802023C8(void) { return &lbl_80488964; }

void InitTerrainChunks(void) {
    lbl_8055ECD4 = 7;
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
    lbl_8055B414 = -1;
    lbl_80488964.x = 0.0f;
    lbl_80488964.y = 0.0f;
    lbl_80488964.z = 0.0f;
    lbl_8055ECE0 = 0;
    lbl_8055ECDC = -1;
    for (int i = 0; i < 4; i++) {
        lbl_804888D0[i] = -1;
    }
    gVisibleTerChunks.count = 0;
}

void FreeTerChunks(void) {
    fn_802022A0(&gFarModel2);
    fn_802022A0(&gFarModel);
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

// Helper name/API boundary unproven: alias-safe transpose rotation, following carmodel MulVecT.
static inline void RotateChunkVector(ValVec3* out, const ValVec3* in, const PlainValMatrix* cam) {
    f32 x = Dot3(in->x, cam->basis[0].x, in->y, cam->basis[0].y, in->z, cam->basis[0].z);
    f32 y = Dot3(in->x, cam->basis[1].x, in->y, cam->basis[1].y, in->z, cam->basis[1].z);
    f32 z = Dot3(in->x, cam->basis[2].x, in->y, cam->basis[2].y, in->z, cam->basis[2].z);
    out->x = x;
    out->y = y;
    out->z = z;
}
void DrawTerChunks(void) {
    gVisibleTerChunks.count = 0;
    if (lbl_8055ECD8) {
        int lap = GetCarInfo(GetViewTargetCar(-1))->draw->hint;
        if (lap >= 0) {
            fn_801DCEF0(lap);
        }
        return;
    }
    if (gTerrainChunkCount == 0) {
        DrawTerrainFarModels();
        return;
    }
    PlainValMatrix* cam = GetCameraMatrix();
    int center = FindNearestTerChunk(&cam->origin);
    lbl_804888D0[GetCurrentViewIndex()] = center;
    TerrainChunk* next = &gTerrainChunks[(center + 1) % gTerrainChunkCount];
    ValVec3 v;
    v.x = next->pos.x - cam->origin.x;
    v.y = next->pos.y - cam->origin.y;
    v.z = next->pos.z - cam->origin.z;
    RotateChunkVector(&v, &v, cam);
    int dir = 1;
    if (v.z < 0.0f) {
        dir = -1;
    }
    int range = GetTerChunkRange();
    if (lbl_8055B414 >= 0) {
        range = 0;
        center = lbl_8055B414;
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

void UpdateTerrainChunkStreaming(void) {
    if (gTerrainChunkCount > 0) {
        lbl_8055ECDC = -1;
        if (lbl_8055ECE0) {
            ValVec3 p = *fn_802023C8();
            int center = FindNearestTerChunk(&p);
            lbl_8055ECDC = center;
            int range = GetTerChunkRange();
            int idx;
            for (int k = 0; (idx = GetTerChunkInWindow(center, range, 1, k)) >= 0; k++) {
                RequestModelSlot(gTerrainChunks[idx].slot, 0);
            }
        }
        lbl_8055ECE0 = 0;
        fn_802CE4F4(gTerrainChunkModels);
    }
}

void fn_802029FC(void) {
    f32 frac = (f32)fmod(GetWorldTime(), 1.0);
    s32 color = fn_802C7A3C(1.0f - frac, 0.0f, 50.0f);
    ValMatrix m;
    Identity(&m);
    for (int i = 0; i < (int)gVisibleTerChunks.count; i++) {
        DrawModelMasked(gVisibleTerChunks.insts[i], &m, color, 8);
    }
}

void fn_80202AD4(const ValVec3* pos) {
    lbl_80488964.x = pos->x;
    lbl_80488964.y = pos->y;
    lbl_80488964.z = pos->z;
    lbl_8055ECE0 = 1;
}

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

}  // extern "C"

