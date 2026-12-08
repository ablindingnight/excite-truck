// Car effects manager (0x8028777C-0x802888D8): drives the per-car effect subsystems (init,
// reset, update, draw), keeps a per-frame snapshot of every car's state and a distance-sorted
// car list for the effect callbacks, reads each car's efx.val, and owns the effects random
// number generator. Names are guesses apart from the allocation tags and messages.
#include "game/common.h"
#include "game/blendpair.h"
#include "game/vecmatrix.h"
#include "game/carinfo.h"
#include "macros.h"
#include <revolution/MTX.h>
#include "game/tscale.h"
#include "game/mathutil.h"

class ValueNodeV {
public:
    virtual const char* GetName(void);
    virtual int Has(const char* key);
    virtual int GetPair(int index, const char** key, const char** value);
    virtual const char* GetValue(const char* key);
    virtual const char* GetString(const char* key, const char* def);
    virtual s32 GetIntValue(const char* key);
    virtual s32 GetInt(const char* key, s32 def);
    virtual f32 GetFloat(const char* key);
    virtual f32 GetFloat(const char* key, f32 def);
    virtual s32 GetIntValue2(const char* key);
    virtual int GetBool(const char* key, int def);
    virtual ValVec3 GetVec3(const char* key);
    virtual ValVec3 GetVec3Or(const char* key, ValVec3 def);
};

class EfxTable {
public:
    virtual ValueNodeV* Find(const char* name);
    virtual void Unk0C(void);
    virtual int Has(const char* name);
};

// One car's effect description: its efx.val table and exhaust nodes.
struct EfxInfo {
    EfxInfo(void);
    ~EfxInfo(void);
    EfxTable* node;   // offset 0x0
    void* ex[8];      // offset 0x4
    s32 n;            // offset 0x24
};

struct EfxWheel {
    Vec pos;    // offset 0x0
    Vec v0C;    // offset 0xC
    Vec v18;    // offset 0x18
    f32 f24;    // offset 0x24
    f32 f28;    // offset 0x28
    s32 i2C;    // offset 0x2C
    u8 b30;     // offset 0x30
    f32 f34;    // offset 0x34
    s32 i38;    // offset 0x38
};

// EfxMtx: vecmatrix.h's VecMatrix.
// Per-frame snapshot of a car for the effects.
struct EfxCar {
    EfxCar(void);
    VecMatrix m;        // offset 0x0
    s16 hint;        // offset 0x30
    Vec vel;         // offset 0x34
    Vec dir;         // offset 0x40
    f32 height;      // offset 0x4C
    f32 speed;       // offset 0x50
    f32 f54;         // offset 0x54
    f32 boost;       // offset 0x58
    s32 state;       // offset 0x5C
    s32 i60;         // offset 0x60
    s32 i64;         // offset 0x64
    u32 flags;       // offset 0x68
    s32 i6C;         // offset 0x6C
    EfxWheel wheels[4];  // offset 0x70
};

struct EfxEntry {
    EfxCar* car;  // offset 0x0
    s32 index;    // offset 0x4
    f32 dist;     // offset 0x8
    u8 active;    // offset 0xC
};

typedef void (*EfxCallback)(const EfxEntry* e, int n);

struct EfxGlobals {
    EfxCar* cars;  // offset 0x0
    s32 count;     // offset 0x4
    u8 flag;       // offset 0x8
};

struct PhysWheel {
    Vec pos;   // offset 0x0
    Vec v0C;   // offset 0xC
    Vec v18;   // offset 0x18
    u8 pad24[0x30 - 0x24];
    f32 f30;   // offset 0x30
    u8 pad34[0x38 - 0x34];
    f32 f38;   // offset 0x38
    u8 pad3C[0x60 - 0x3C];
    s32 i60;   // offset 0x60
    u8 b64;    // offset 0x64
    s32 i68;   // offset 0x68
};

struct PhysCar {
    u8 pad0[0x30];
    s16 hint;  // offset 0x30
    u8 pad32[0x38 - 0x32];
    f32 f38;   // offset 0x38
    u8 pad3C[0x64 - 0x3C];
    f32 f64;   // offset 0x64
    u8 pad68[0x6E - 0x68];
    u16 bits;  // offset 0x6E
    Vec vel;   // offset 0x70
    PhysWheel wheels[4];  // offset 0x7C
    u8 pad22C[0x28C - 0x22C];
    f32 f28C;  // offset 0x28C
    u8 pad290[0x298 - 0x290];
    s32 i298;  // offset 0x298
    s32 i29C;  // offset 0x29C
    u8 pad2A0[0x2D4 - 0x2A0];
    f32 f2D4;  // offset 0x2D4
    s32 i2D8;  // offset 0x2D8
};

struct EfxDriver {
    u8 b0;       // offset 0x0
    u8 pad1[7];
    PhysCar* phys;  // offset 0x8
};

struct EfxModel {
    u8 pad0[4];
    VecMatrix m;    // offset 0x4
    u8 pad34[0x3EC - 0x34];
    s32 i3EC;    // offset 0x3EC
};

// CarInfo: game/carinfo.h (GetCarInfo; was a local CarDef view).

struct EfxShort {
    EfxShort(s16 v) { x = v; }
    s16 x;
};

class Viewer {
public:
    virtual ~Viewer(void);  // 0x08 (the arena master GameMode: slot 0 is its destructor)
    virtual void v0C(void);
    virtual void v10(void);
    virtual void v14(void);
    virtual void v18(void);
    virtual void v1C(void);
    virtual void v20(void);
    virtual void v24(void);
    virtual void v28(void);
    virtual void v2C(void);
    virtual void v30(void);
    virtual void v34(void);
    virtual void v38(void);
    virtual void v3C(void);
    virtual void v40(void);
    virtual void v44(void);
    virtual void Draw(void);
};

extern "C" {
Viewer* GetGameMode(void);
void fn_801B8820(void);
void fn_801B8834(void);
void DrawTutorial3D(void);
int ResourceExists(const char* name);
EfxTable* LoadValueTable(const char* name);
void FreeValueTable(EfxTable* t);
void CopyWithUnderscores(char* buf, int size, const char* s);
void DrawBoostAreas(void);
int FindJointMatrixByName(s32 model, const char* name, void** out);
int fn_801E7DF0(int a);
f32 GetWorldFrameTime(void);
int GetViewCount(void);
const VecMatrix* GetViewCamera(int view);
int GetViewCar(int view);
f32 GetViewAspectScale(int view);
int fn_801E8954(int view);
int GetHumanPlayerCount(void);
CarInfo* GetCarInfo(int i);
EfxDriver* GetCarInfoByIndex(int i);
s32 GetCarSecondLodModel(void* model);
f32 GetWheelTireRadius(void* model, int wheel);
void GamePanic(const char* fmt, ...);
int sprintf(char* buf, const char* fmt, ...);
void* memset(void* dst, int c, size_t n);
void qsort(void* base, size_t n, size_t size, int (*cmp)(const void*, const void*));
double sqrt(double x);

void InitializeSparkEffects(void);
void UninstallEventHandlersAndFreeMemory(void);
void ResetSparkSystems(void);
void UpdateSparkSystems(void);
void DrawSparkEffects(int mode);
void DrawAllSystems(void);
void InitSkidMarks(void);
void ShutdownSkidMarks(void);
void ResetSkidMarks(void);
void fn_8028CF64(void);
void DrawSkidMarks(void);
void ResetParticleGlobals(void);
void SortParticleSystems(void);
void InitParticleManager(void);
void ResetAllItems(void);
void ResetParticleTime(void);
void UpdateParticleSystems(void);
void DrawParticleSystems(int mode);
void InitializeSmokeSystems(void);
void CleanUpSmokeEffects(void);
void fn_80288A1C(int mode);
void fn_80288A20(void);
void InitializeSunFlare(void);
void FreeSunFlare(void);
void HideSunFlares(void);
void ClearChunkSystems(void);
void InitChunkSpins(void);
void fn_80292618(void);
void fn_8029261C(void);
void ResetChunkSystems(void);
void UpdateSpinRotations(void);
void DrawAllChunkSystems(void);
void InitializeCarLights(void);
void FreeCarLights(void);
void fn_80294CC0(void);
void fn_80294CC4(void);
void fn_80294CC8(int mode);
void fn_8029605C(void);
void fn_80296060(void);
void fn_80296064(void);
void InitShadowVolumes(void* a);
void FreeShadowVolumes(void);
void fn_80297980(void);
void fn_80297ED4(void);
void InitializeFireSystems(void);
void ReleaseFireResources(void);
void ResetFireEffects(void);
void DrawFireEffects(int mode);
void UpdateFireEffects(void);
void InitWaterPools(void);
void FreeWaterPools(void);
void UpdateWaterPools(void);
void DrawWaterPools(void);
void LoadLineTexture(void);
void ForgetLineTexture(void);
void InitializeParticleEffects(void);
void CleanupParticleEffects(void);
void fn_8029F124(void);
void UpdateParticleEmitters(void);
void DrawScreenTints(void);
void InitializeFenceArray(void);
void CleanupFenceResources(void);
void fn_802A0B50(void);
void DrawFences(void);
void InitSFLine(void);
void FreeSFLine(void);
void DrawSFLine(void);
void fn_802A1584(void);
void InitializeTerrainTrails(void);
void UninstallEventHandlers(void);
void ResetTerrainTrails(void);
void UpdateTerrainTrails(void);
void DrawTerrainTrails(int mode);
void InitializeWeatherEffects(void);
void ShutdownPrecip(void);
void ResetRainEffects(void);
void UpdatePrecip(void);
void LoadUiFontAndMapGems(void);
void FreeCarTags(void);
void fn_802A7C64(void);
void DrawCarTags(void);
void LoadBirdFlocks(void);
void FreeFlocks(void);
void InitBirdFlocks(void);
void UpdateFlocks(void);
void DrawBirds(void);
void ResetLapStates(void);
void InitializeStuntEffects(void);
void FreeStuntParts(void);
void ResetStuntParts(void);
void UpdateStuntParts(f32 dt);
void fn_802AB6D0(void);
void DrawAllStuntParts(void);
void ResetArtTiming(void);
void ClearArtAnims(void);
void InitTrackEffectTables(void);
void FreeTrackEffectTables(void);
}

void* operator new[](size_t size, const char* name);

extern void* gCarModels[];  // car models
extern f32 __float_epsilon[];    // FLT_EPSILON


ModuleTag lbl_8055F6A8;
static const u16 lbl_8055F6B0 = BlendPair(GX_BL_ONE, GX_BL_ZERO);
static const u16 lbl_8055F6B2 = BlendPair(GX_BL_SRCALPHA, GX_BL_INVSRCALPHA);
static const u16 lbl_8055F6B4 = BlendPair(GX_BL_SRCALPHA, GX_BL_ONE);
extern const f32 lbl_8055F6B8 = DegToRad(45.0f);
u8 lbl_8055F6BC;
s32 gEfxCallbackCount;      // callback count
EfxInfo* gEfxCarTable;
u32 gEfxRandomSeed;      // random seed
EfxGlobals gEfxCars;
EfxEntry gEfxEntries[8];
EfxCallback gEfxCallbacks[16];

extern "C" {

void fn_8028777C(void* a) {}

void InitEfxSystems(void* a) {
    gEfxCallbackCount = 0;
    InitTrackEffectTables();
    ResetParticleGlobals();
    ClearChunkSystems();
    InitShadowVolumes(a);
    fn_80297ED4();
    fn_8029605C();
    ResetArtTiming();
}

void ShutdownEfxSystems(void) {
    ClearArtAnims();
    FreeShadowVolumes();
    fn_8029261C();
    InitParticleManager();
    FreeTrackEffectTables();
}

void InitializeEfxCars(void* a);
void LoadPlayerCarEffects(void);
void SetRandomSeed(u32 seed);

void LoadAllEffects(void* a) {
    fn_8028777C(a);
    InitializeEfxCars(a);
    LoadPlayerCarEffects();
    LoadBirdFlocks();
    InitializeSmokeSystems();
    InitializeTerrainTrails();
    InitializeSparkEffects();
    InitSkidMarks();
    InitializeCarLights();
    InitializeFireSystems();
    InitWaterPools();
    LoadLineTexture();
    InitChunkSpins();
    InitializeFenceArray();
    InitSFLine();
    InitializeWeatherEffects();
    InitializeSunFlare();
    LoadUiFontAndMapGems();
    InitializeParticleEffects();
    InitializeStuntEffects();
    SortParticleSystems();
    lbl_8055F6BC = fn_801E7DF0(0) > 1;
    SetRandomSeed(0);
}

void FreeEfxCarTable(void);
void FreeEfxCars(void);

void ExecuteEffectFunctions(void) {
    FreeStuntParts();
    CleanupParticleEffects();
    FreeCarTags();
    FreeSunFlare();
    ShutdownPrecip();
    FreeSFLine();
    CleanupFenceResources();
    fn_80292618();
    ForgetLineTexture();
    FreeWaterPools();
    fn_80296064();
    ReleaseFireResources();
    FreeCarLights();
    ShutdownSkidMarks();
    UninstallEventHandlersAndFreeMemory();
    UninstallEventHandlers();
    CleanUpSmokeEffects();
    FreeFlocks();
    FreeEfxCarTable();
    FreeEfxCars();
}

void ResetCarEffects(void) {
    InitBirdFlocks();
    ResetAllItems();
    ResetFireEffects();
    ResetSparkSystems();
    ResetSkidMarks();
    HideSunFlares();
    fn_80294CC0();
    fn_80296060();
    fn_8029F124();
    ResetChunkSystems();
    ResetTerrainTrails();
    ResetRainEffects();
    fn_802A7C64();
    ResetStuntParts();
    ResetLapStates();
    SetRandomSeed(0);
}

void fn_80287974(void) { ResetParticleTime(); }

void fn_80287978(void) { UpdateParticleSystems(); }

void UpdateEfxCarData(void);
void SortEfxCars(void);
void RunEfxCallbacks(void);
void fn_802885C0(void);

void UpdateAllEfx(void) {
    UpdateEfxCarData();
    UpdateFlocks();
    UpdateFireEffects();
    fn_80288A20();
    UpdateTerrainTrails();
    UpdateSparkSystems();
    fn_8028CF64();
    fn_80297980();
    fn_80294CC4();
    UpdateWaterPools();
    UpdateParticleEmitters();
    UpdateSpinRotations();
    fn_802A0B50();
    UpdatePrecip();
    UpdateStuntParts(GetWorldFrameTime());
    SortEfxCars();
    RunEfxCallbacks();
    fn_802885C0();
}

void fn_802879E4(int mode) {
    if (mode == 1) {
        if (lbl_8055F6BC) {
            DrawSkidMarks();
        }
    } else {
        DrawSkidMarks();
        DrawFences();
        fn_801B8820();
        DrawTutorial3D();
        DrawBirds();
        fn_802AB6D0();
    }
}

void fn_80287A34(int) {
    DrawBoostAreas();
    DrawSFLine();
    GetGameMode()->Draw();
}

void DrawAllEfx(int mode) {
    if (mode != 1 || lbl_8055F6BC) {
        fn_80294CC8(mode);
        fn_801B8834();
        fn_802A1584();
        DrawWaterPools();
        DrawSparkEffects(mode);
        DrawParticleSystems(mode);
        fn_80288A1C(mode);
        DrawTerrainTrails(mode);
        DrawFireEffects(mode);
        DrawScreenTints();
        DrawCarTags();
        DrawAllStuntParts();
    }
}

void DrawEfxSystems(int) {
    DrawAllChunkSystems();
    DrawAllSystems();
}

s32 GetEfxCarCount(void) { return gEfxCars.count; }

EfxCar* GetEfxCar(s32 i) { return &gEfxCars.cars[i]; }

void RegisterEfxCallback(EfxCallback cb) {
    int n = gEfxCallbackCount;
    gEfxCallbacks[n] = cb;
    gEfxCallbackCount = n + 1;
}

u32 NextEfxRandom(void);

u32 EfxRandom(void) { return NextEfxRandom(); }

u32 EfxRandomMod(u32 n) { return EfxRandom() % n; }

int EfxRandomInt(int lo, int hi) { return lo + EfxRandomMod(hi - lo); }

f32 EfxRandomFloat(f32 lo, f32 hi) {
    u32 r = NextEfxRandom() & 0x1FFFF;
    f32 d = hi - lo;
    return lo + d * (r / 131071.0f);
}

}  // extern "C"

EfxInfo::EfxInfo(void) {
    node = 0;
    memset(ex, 0, sizeof(ex));
    n = 0;
}

EfxInfo::~EfxInfo(void) {
    if (node) {
        FreeValueTable(node);
        node = 0;
    }
}

extern "C" {

void SetupExhaustEffects(EfxInfo* e, s32 model, u32 flags);

void LoadEffectFile(EfxInfo* e, const char* car, s32 model, u32 flags) {
    char buf[64];
    sprintf(buf, "%s.car/efx.val", car);
    if (ResourceExists(buf)) {
        e->node = LoadValueTable(buf);
    }
    SetupExhaustEffects(e, model, flags);
}

void SetupExhaustEffects(EfxInfo* e, s32 model, u32 flags) {
    const char* fmt = (flags & 0x100000) ? "exhaust%d_20" : "exhaust%d";
    char buf[32];
    for (e->n = 0; e->n < 8; e->n++) {
        sprintf(buf, fmt, e->n + 1);
        if (!FindJointMatrixByName(model, buf, &e->ex[e->n])) {
            break;
        }
    }
}

int CheckEffectKeyExists(EfxInfo* e, const char* key) {
    char buf[64];
    CopyWithUnderscores(buf, 64, key);
    if (e->node) {
        return e->node->Has(buf);
    }
    return 0;
}

ValueNodeV* FindEffectNode(EfxInfo* e, const char* key) {
    char buf[64];
    CopyWithUnderscores(buf, 64, key);
    return e->node->Find(buf);
}

ValVec3 GetEffectNodeVector(const EfxInfo* e, const char* node, const char* key) {
    if (!e->node || !e->node->Find(node)) {
        GamePanic("efx: this model doesn't support '%s'", node);
    }
    return e->node->Find(node)->GetVec3(key);
}

ValVec3 GetNodeVector3(const EfxInfo* e, const char* node, const char* key, ValVec3 def) {
    if (!e->node || !e->node->Find(node)) {
        GamePanic("efx: this model doesn't support '%s'", node);
    }
    return e->node->Find(node)->GetVec3Or(key, def);
}

void* fn_80288060(EfxInfo* e, int i) { return e->ex[i]; }

int FindEfxCarJoint(EfxInfo* e, const char* name, void** out) {
    u32 idx = e - gEfxCarTable;
    return FindJointMatrixByName(GetCarSecondLodModel(idx < 8 ? gCarModels[idx] : 0), name, out);
}

void LoadPlayerCarEffects(void) {
    int n = GetHumanPlayerCount();
    gEfxCarTable = new ("efx car tab") EfxInfo[n];
    for (int i = 0; i < GetHumanPlayerCount(); i++) {
        CarInfo* d = GetCarInfo(i);
        s32 model = GetCarSecondLodModel((u32)i < 8 ? gCarModels[i] : 0);
        LoadEffectFile(&gEfxCarTable[i], d->setup.paint, model, d->setup.flags);
    }
}

void FreeEfxCarTable(void) {
    delete[] gEfxCarTable;
    gEfxCarTable = 0;
}

EfxInfo* GetEffectInfo(s32 i) { return &gEfxCarTable[i]; }

void InitializeEfxCars(void* a) {
    gEfxCars.cars = new ("EfxCarInfo tab") EfxCar[GetHumanPlayerCount()];
    gEfxCars.count = GetHumanPlayerCount();
    gEfxCars.flag = 0;
    memset(gEfxCars.cars, 0, gEfxCars.count * sizeof(EfxCar));
}

}  // extern "C"

EfxCar::EfxCar(void) {}

extern "C" {

void FreeEfxCars(void) {
    delete[] gEfxCars.cars;
    gEfxCars.cars = 0;
    gEfxCars.count = 0;
    gEfxCars.flag = 0;
}

void UpdateEfxCarData(void) {
    EfxCar* c = gEfxCars.cars;
    gEfxCars.flag = 0;
    for (int i = 0; i < gEfxCars.count; c++, i++) {
        EfxDriver* d = GetCarInfoByIndex(i);
        PhysCar* phys = d->phys;
        EfxModel* model = (EfxModel*)((u32)i < 8 ? gCarModels[i] : 0);
        c->m = model->m;
        c->hint = phys->hint;
        c->vel.x = phys->vel.x;
        c->vel.y = phys->vel.y;
        c->vel.z = phys->vel.z;
        if (!((f32)__fabs(PSVECDotProduct(&phys->vel, &phys->vel)) <= __float_epsilon[0])) {
            TScale(&c->dir, &phys->vel, 1.0f / (f32)sqrt(PSVECDotProduct(&phys->vel, &phys->vel)));
        } else {
            c->dir.x = 0.0f;
            c->dir.y = 0.0f;
            c->dir.z = 0.0f;
        }
        c->height = phys->f2D4;
        c->speed = phys->f64;
        c->f54 = phys->f38;
        c->boost = phys->f28C;
        c->state = phys->i298;
        c->i60 = phys->i29C;
        c->i64 = phys->i2D8;
        c->i6C = model->i3EC;
        u32 flags = d->b0 != 0;
        int all = 1;
        for (int j = 0; j < 4; j++) {
            c->wheels[j].pos.x = phys->wheels[j].pos.x;
            c->wheels[j].pos.y = phys->wheels[j].pos.y;
            c->wheels[j].pos.z = phys->wheels[j].pos.z;
            c->wheels[j].v0C.x = phys->wheels[j].v0C.x;
            c->wheels[j].v0C.y = phys->wheels[j].v0C.y;
            c->wheels[j].v0C.z = phys->wheels[j].v0C.z;
            c->wheels[j].v18.x = phys->wheels[j].v18.x;
            c->wheels[j].v18.y = phys->wheels[j].v18.y;
            c->wheels[j].v18.z = phys->wheels[j].v18.z;
            c->wheels[j].f24 = phys->wheels[j].f30;
            c->wheels[j].f28 = phys->wheels[j].f38;
            c->wheels[j].i2C = phys->wheels[j].i60;
            c->wheels[j].b30 = phys->wheels[j].b64;
            c->wheels[j].i38 = phys->wheels[j].i68;
            c->wheels[j].f34 = GetWheelTireRadius(model, j);
            all = all && phys->wheels[j].b64;
        }
        if (all) {
            flags |= 2;
        }
        u16 bits = phys->bits;
        if (bits & 0x40) {
            flags |= 4;
        }
        if (bits & 0x20) {
            flags |= 8;
        }
        c->flags = flags;
    }
}

void fn_802885C0(void) {}

int CompareEfxEntries(const void* a, const void* b) {
    return 128.0f * (((const EfxEntry*)a)->dist - ((const EfxEntry*)b)->dist);
}

void SortEfxCars(void) {
    int carOf[4];
    VecMatrix cams[4];
    int i;
    int n = GetViewCount();
    for (i = 0; i < n; i++) {
        cams[i] = *GetViewCamera(i);
        carOf[i] = GetViewCar(i);
    }
    for (i = 0; i < gEfxCars.count; i++) {
        EfxCar* c = GetEfxCar(i);
        const Vec* pos = &c->m.origin;
        f32 s = GetViewAspectScale(0);
        s *= s;
        f32 best = PSVECSquareDistance(pos, &cams[0].origin);
        best *= s;
        int vis = 0;
        if (i != carOf[0] || fn_801E8954(0)) {
            vis = 1;
        }
        for (int v = 1; vis && v < n; v++) {
            s = GetViewAspectScale(v);
            s *= s;
            f32 d = PSVECSquareDistance(pos, &cams[v].origin);
            d *= s;
            best = MIN(best, d);
            vis = 0;
            if (i != carOf[v] || fn_801E8954(v)) {
                vis = 1;
            }
        }
        EfxEntry* e = &gEfxEntries[i];
        e->car = c;
        e->index = i;
        e->dist = best;
        e->active = vis;
    }
    qsort(gEfxEntries, gEfxCars.count, sizeof(EfxEntry), CompareEfxEntries);
}

void RunEfxCallbacks(void) {
    for (int i = 0; i < gEfxCallbackCount; i++) {
        gEfxCallbacks[i](gEfxEntries, gEfxCars.count);
    }
}

void SetRandomSeed(u32 seed) { gEfxRandomSeed = seed; }

u32 NextEfxRandom(void) {
    gEfxRandomSeed = (gEfxRandomSeed * 0x12B9B0A1 + 0x1CCE8AC1) & 0x7FFFFFFF;
    return gEfxRandomSeed;
}

}  // extern "C"
