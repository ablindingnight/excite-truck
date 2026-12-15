// Water pools (0x8029C1C4-0x8029EF70): the flat water plane, rippling 3D pools (a damped wave
// height field drawn as an environment-mapped strip mesh) and flat shallows, with wheel and body
// splashes from the cars. Names are guesses apart from the file names, value keys and messages.
// Talks to: efxman, partman, trkefx, model, mrender, world.
#include <string.h>
#include "game/common.h"
#include "game/efxman.h"
#include "game/res.h"
#include "game/trkefx.h"
#include "game/world.h"
#include "game/water.h"
#include "game/model.h"
#include "game/texture.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/tadds.h"
#include "game/moduletag.h"
#include "game/modelinfo.h"
#include "game/partparams.h"
#include "game/plainvec.h"
#include "game/vecmatrix.h"
#include <revolution/MTX/vec.h>
#include "macros.h"
#include <revolution/MTX.h>
#include <math.h>
#include "game/mathutil.h"
#include "game/sqrtf.h"
#include "game/vecmul.h"
#include "game/round.h"

struct WaterCar {
    Vec axes[3];  // offset 0x0
    Vec pos;      // offset 0x24
    u8 pad30[0x34 - 0x30];
    Vec vel;  // offset 0x34
    u8 pad40[0x50 - 0x40];
    f32 speed;  // offset 0x50
    u8 pad54[0x70 - 0x54];
    struct {
        Vec pos;  // offset 0x0
        u8 padC[0x2C - 0xC];
        u32 flags;  // offset 0x2C
        u8 pad30[0x3C - 0x30];
    } wheels[4];  // offset 0x70
};

// One car in the per-frame car list.
struct WaterCarEntry {
    WaterCar* car;  // offset 0x0
    u32 index;      // offset 0x4
    f32 dist;       // offset 0x8
    u8 active;      // offset 0xC
};

struct PoolDesc {
    f32 scale;      // offset 0x0
    f32 visc;       // offset 0x4
    f32 rate;       // offset 0x8
    f32 damping;    // offset 0xC
    f32 amount;     // offset 0x10
    f32 ripple_amplitude;      // offset 0x14
    u32 color;      // offset 0x18
    u8 minAlpha;    // offset 0x1C
    u8 maxAlpha;    // offset 0x1D
};

// Origin plus the in-plane right and up extents (x, z).
struct PoolGeom {
    ValVec3 origin;  // offset 0x0
    ValPoint right;  // offset 0xC
    ValPoint up;     // offset 0x14
};

struct PoolVtx {
    Vec pos;    // offset 0x0
    u32 color;  // offset 0xC
    f32 s;      // offset 0x10
    f32 t;      // offset 0x14
};

class WaterPool {
public:
    WaterPool(const PoolDesc* d, const PoolGeom* g, const char* tex);
    ~WaterPool(void);

    s16* buf;          // offset 0x0
    s16* cur;          // offset 0x4
    s16* prev;         // offset 0x8
    s32 nx;            // offset 0xC
    s32 ny;            // offset 0x10
    PoolDesc desc;     // offset 0x14
    f32 timer;         // offset 0x34
    Vec origin;        // offset 0x38
    f32 dxx;           // offset 0x44
    f32 dxz;           // offset 0x48
    f32 dyx;           // offset 0x4C
    f32 dyz;           // offset 0x50
    Vec center;        // offset 0x54
    f32 radius;        // offset 0x60
    Vec eye;           // offset 0x64
    PoolVtx* verts;    // offset 0x70
    s32 tex;           // offset 0x74
};

class WaterShallow {
public:
    WaterShallow(const PoolGeom* g, const char* tex);
    ~WaterShallow(void);

    Vec corners[4];  // offset 0x0
    Vec center;      // offset 0x30
    f32 radius;      // offset 0x3C
    s32 tex;         // offset 0x40
};

// The abstract editing interface. Retail's .data has its vtable (nine empty slots: every member is pure) right
// after WaterIface's, and nothing refers to it: the compiler emits it because this file once constructed a
// WaterIface (see WaterCreateEditIface below).
class IWaterIface {
public:
    virtual ~IWaterIface(void) = 0;
    virtual s32 Name(void) = 0;
    virtual s32 Data(void) = 0;
    virtual int Unk14(void) = 0;
    virtual void Unk18(void) = 0;
    virtual void Unk1C(void) = 0;
    virtual void Show(void) = 0;
    virtual void Hide(void) = 0;
    virtual u8 Shown(void) = 0;
};
inline IWaterIface::~IWaterIface(void) {}

// The water editing interface (only its destructor and accessors survive).
class WaterIface : public IWaterIface {
public:
    virtual ~WaterIface(void);
    virtual s32 Name(void) { return name; }
    virtual s32 Data(void) { return data; }
    virtual int Unk14(void) { return 0; }
    virtual void Unk18(void) { Begin(); }
    virtual void Unk1C(void) { End(); }
    virtual void Show(void) { shown = 1; }
    virtual void Hide(void) { shown = 0; }
    virtual u8 Shown(void) { return shown; }
    void Close(void);
    void Begin(void);
    void End(void);

    u8 pad4[0x10 - 0x4];
    s32 name;  // offset 0x10
    u8 pad14[0x64 - 0x14];
    s32 data;  // offset 0x64
    u8 shown;  // offset 0x68
};

extern "C" {
void AddBetaRacePuddle(const Vec* c, f32 radius);
s32 GetCarSecondLodModel(void* model);
void RegisterEfxCallback(void (*cb)(const WaterCarEntry* e, int n));
int EfxRandomInt(int lo, int hi);
void* CreateParticleSystem(void* params, const char* owner, const char* tex);
void DestroyParticleSystem(void* sys);
void EmitParticles(void* sys, const Vec* pos, const Vec* dir);
void EmitParticleTrail(void* sys, const Vec* pos, const Vec* dir, f32 angVel);
ModelInfo* GetModelInfo(s32 model);
void mrSetWaterWavePeriod(f32 a);
void mrSetWaterWaveAmplitude(f32 a);
const VecMatrix* GetCameraMatrix(void);
f32 GetDistanceToCamera(const Vec* point);
f32 GetSquaredDistanceToCamera(const Vec* point);
void BeginTexturedDrawWorld(s32 tex);
void EndTexturedDraw(void);
int BeginStripDraw(int n);
void AddStripDrawVertex(f32 x, f32 y, f32 z, f32 u, f32 v, u32 color, int idx);
void EndStripDraw(void);
int IsSphereOnScreen(const Vec* center, f32 radius);
}

// WaterFrame: vecmatrix.h's VecMatrix.
void* operator new(size_t size, const char* name);
void* operator new[](size_t size, const char* name);

extern void* gCarModels[];  // car models
extern f32 __float_epsilon[];    // FLT_EPSILON


static inline int InRange(f32 v, f32 lo, f32 hi) {
    int in = 0;
    if (v >= lo - __float_epsilon[0] && v <= hi + __float_epsilon[0]) {
        in = 1;
    }
    return in;
}

s32 gFlatWaterModel = -1;      // flat water model
WaterPool* gWaterPools[8];
WaterShallow* gWaterShallows[16];
s32 gWaterPoolCount;           // pool count
s32 gShallowWaterCount;           // shallow count
void* gSplashParticles;         // splash emitter
s32 lbl_8055F7FC;

// Editing interface hooks; dead-stripped from the game but their strings remain.
extern "C" void fn_8029C1C0(ValueNode* node, WaterIface* w) {
    GamePanic("water iface");
    GamePanic("Flat Water");
    node->GetReal("amplitude");
    node->GetReal("viscosity");
    node->GetReal("disturbance_rate");
    node->GetReal("disturbance_amount");
    node->GetReal("min_alpha");
    node->GetReal("max_alpha");
    FindTrackEffectNode("flat_water");
}

extern "C" void LoadFlatWaterModel(void);
extern "C" void UnloadFlatWaterModel(void);
extern "C" void CheckWaterPoolSpacing(void);
extern "C" void Load3DWaterPools(void);
extern "C" void Free3DWaterPools(void);
extern "C" void LoadShallowWater(void);
extern "C" void FreeShallowWater(void);
extern "C" void CreateWaterSplashParticles(void);
extern "C" void FreeWaterSplashParticles(void);
extern "C" void SplashCarInWater(WaterCar* car);
extern "C" void SplashCars(const WaterCarEntry* car_entry, int n);
extern "C" void fn_8029C3EC(void);

extern "C" {
int IsWaterPoolVisible(WaterPool* pool);
void GetWaterPoolSphere(WaterPool* pool, Vec* center, f32* radius);
void UpdateWaterPool(WaterPool* pool);
void DrawWaterPool(WaterPool* pool);
void SplashCarInPool(WaterPool* pool, const WaterCarEntry* car_entry);
void DrawWaterShallow(WaterShallow* shallow);
void SplashCarInShallow(WaterShallow* shallow, const WaterCarEntry* car_entry);
int IsWaterShallowVisible(WaterShallow* shallow);

void InitWaterPools(void) {
    lbl_8055F7FC = 0;
    LoadFlatWaterModel();
    Load3DWaterPools();
    LoadShallowWater();
    CreateWaterSplashParticles();
    CheckWaterPoolSpacing();
    if (HasWater() || gWaterPoolCount > 0 || gShallowWaterCount > 0) {
        RegisterEfxCallback(SplashCars);
    }
}

void FreeWaterPools(void) {
    FreeWaterSplashParticles();
    FreeShallowWater();
    Free3DWaterPools();
    UnloadFlatWaterModel();
    fn_8029C3EC();
}

void UpdateWaterPools(void) {
    if ((f32)__fabs(GetWorldFrameTime()) <= __float_epsilon[0]) {
        return;
    }
    for (int i = 0; i < gWaterPoolCount; i++) {
        UpdateWaterPool(gWaterPools[i]);
    }
}

void DrawWaterPools(void) {
    if (gFlatWaterModel != -1) {
        mrModelDraw(gFlatWaterModel);
    }
    WaterPool* best = 0;
    f32 bestDist = 0.0f;
    int i;
    for (i = 0; i < gWaterPoolCount; i++) {
        WaterPool* pool = gWaterPools[i];
        if (IsWaterPoolVisible(pool)) {
            Vec c;
            f32 r;
            GetWaterPoolSphere(pool, &c, &r);
            f32 d = GetDistanceToCamera(&c) - r;
            if (!best || d < bestDist) {
                best = pool;
                bestDist = d;
            }
        }
    }
    if (best) {
        DrawWaterPool(best);
    }
    for (int k = 0; k < gShallowWaterCount; k++) {
        if (IsWaterShallowVisible(gWaterShallows[k])) {
            DrawWaterShallow(gWaterShallows[k]);
        }
    }
}

}  // extern "C"

extern "C" void fn_8029C3EC(void) {}

WaterIface::~WaterIface(void) { Close(); }

/* Helper unproven: retail creates 0.9f, 0.05f and 0.1f right after the 0.0f of DrawWaterPools and before the literals of
   SplashCars, although their first users in the code are three later functions. An unused static function with
   those three literals was compiled here (the linker drops it; its constants stay in .sdata2). */
static f32 RippleDamp(f32 a, f32 b) {
    f32 d = 0.9f * a;
    d += 0.05f * b;
    return d + 0.1f;
}

extern "C" void SplashCars(const WaterCarEntry* car_entry, int n) {
    f32 far = 2500.0f;
    if ((f32)__fabs(GetWorldFrameTime()) <= __float_epsilon[0]) {
        return;
    }
    for (int i = 0; i < n; car_entry++, i++) {
        if (car_entry->dist < far && car_entry->car->speed > 2.5f && car_entry->active) {
            for (int j = 0; j < gWaterPoolCount; j++) {
                SplashCarInPool(gWaterPools[j], car_entry);
            }
            for (int j = 0; j < gShallowWaterCount; j++) {
                SplashCarInShallow(gWaterShallows[j], car_entry);
            }
            if (HasWater()) {
                SplashCarInWater(car_entry->car);
            }
        }
    }
}

extern "C" void LoadFlatWaterModel(void) {
    f32 period = 2.0f;
    f32 amplitude = 0.025f;
    const char* table = "flat_water";
    const char* model = "flatwtr.mod";
    if (ResourceExists(model)) {
        gFlatWaterModel = mrModelLoad(model, 0, 0);
    } else {
        gFlatWaterModel = -1;
    }
    ValueNode* node = FindTrackEffectNode(table);
    if (node) {
        period = node->GetReal("period");
        amplitude = node->GetReal("amplitude");
    }
    mrSetWaterWavePeriod(period);
    mrSetWaterWaveAmplitude(amplitude);
}

extern "C" void UnloadFlatWaterModel(void) {
    if (gFlatWaterModel != -1) {
        mrModelUnload(gFlatWaterModel);
    }
}

extern "C" void CheckWaterPoolSpacing(void) {
    for (int i = 0; i < gWaterPoolCount; i++) {
        Vec c;
        f32 r;
        GetWaterPoolSphere(gWaterPools[i], &c, &r);
        for (int j = i + 1; j < gWaterPoolCount; j++) {
            Vec c2;
            f32 r2;
            GetWaterPoolSphere(gWaterPools[j], &c2, &r2);
            if (PSVECDistance(&c, &c2) < r2 + (250.0f + r)) {
                GamePanic("water: pools are too close");
            }
        }
    }
}

extern "C" void Load3DWaterPools(void) {
    gWaterPoolCount = 0;
    ValueTable* table = TryLoadValueTable("water3d.val");
    if (table) {
        PoolDesc pool_desc;
        memset(&pool_desc, 0, sizeof(pool_desc));
        pool_desc.scale = 0.25f;
        pool_desc.visc = 0.0f;
        pool_desc.rate = 0.0f;
        pool_desc.damping = 0.9875f;
        pool_desc.amount = 0.05f;
        pool_desc.ripple_amplitude = 0.05f;
        pool_desc.color = -1;
        pool_desc.minAlpha = 0x20;
        pool_desc.maxAlpha = 0xE4;
        for (int i = 0; table->GetChild(i); i++) {
            if (gWaterPoolCount >= 8) {
                GamePanic("water: exceeded pool limit (%d)", 8);
            }
            ValueNode* node = table->GetChild(i);
            const char* tex = node->GetValue("texture_name");
            PoolGeom geometry;
            geometry.origin = node->GetVec3("origin");
            geometry.right = node->GetPoint("right");
            geometry.up = node->GetPoint("up");
            WaterPool* pool = new ("water pool") WaterPool(&pool_desc, &geometry, tex);
            gWaterPools[gWaterPoolCount] = pool;
            gWaterPoolCount++;
        }
        FreeValueTable(table);
    }
}

extern "C" void Free3DWaterPools(void) {
    for (int i = 0; i < gWaterPoolCount; i++) {
        delete gWaterPools[i];
    }
    gWaterPoolCount = 0;
}

extern "C" void LoadShallowWater(void) {
    gShallowWaterCount = 0;
    ValueTable* table = TryLoadValueTable("water2d.val");
    if (table) {
        for (int i = 0; table->GetChild(i); i++) {
            if (gShallowWaterCount >= 16) {
                GamePanic("water: exceeded shallow limit (%d)", 16);
            }
            ValueNode* node = table->GetChild(i);
            const char* tex = node->GetValue("texture_name");
            PoolGeom geometry;
            geometry.origin = node->GetVec3("origin");
            geometry.right = node->GetPoint("right");
            geometry.up = node->GetPoint("up");
            WaterShallow* shallow = new ("water shallow") WaterShallow(&geometry, tex);
            gWaterShallows[gShallowWaterCount] = shallow;
            gShallowWaterCount++;
        }
        FreeValueTable(table);
    }
}

extern "C" void FreeShallowWater(void) {
    for (int i = 0; i < gShallowWaterCount; i++) {
        delete gWaterShallows[i];
    }
    gShallowWaterCount = 0;
}

struct SplashColor {
    SplashColor(void) {}
    SplashColor(f32 red, f32 green, f32 blue) {
        r = red;
        g = green;
        b_ = blue;
    }
    f32 r;
    f32 g;
    f32 b_;
};

extern "C" void CreateWaterSplashParticles(void) {
    const char* tex = "splash.tex";
    f32 shading = 0.75f;
    ValueNode* node = FindTrackEffectNode("water");
    if (node) {
        tex = node->GetString("splash_texture", tex);
        shading = node->GetFloat("shading", shading);
    }
    if (HasWater() || gWaterPoolCount > 0 || gShallowWaterCount > 0) {
        PartParams particle_params;
        particle_params.type = 2;
        particle_params.maxParticles = 0x200;
        particle_params.maxLife = 0.75f;
        particle_params.spewRate = 0.75f;
        particle_params.spread = ValV3(1.0f, 1.0f, 1.0f);
        particle_params.velScale = ValV3(1.0f, 1.0f, 1.0f);
        particle_params.upKick = 0.5f;
        particle_params.gravity = 0.75f;
        particle_params.drag = 0.5f;
        particle_params.priority = 5;
        particle_params.shading = shading;
        particle_params.sizeConst = 0.75f;
        particle_params.sizeRamp = 0.25f;
        particle_params.alphaConst = 1.0f;
        particle_params.alphaRamp = -1.0f;
        particle_params.blueConst = 1.0f;
        particle_params.greenConst = 1.0f;
        particle_params.redConst = 1.0f;
        particle_params.angConst = 1.0f;
        gSplashParticles = CreateParticleSystem(&particle_params, "splash", tex);
    } else {
        gSplashParticles = 0;
    }
}

extern "C" void FreeWaterSplashParticles(void) {
    if (gSplashParticles) {
        DestroyParticleSystem(gSplashParticles);
        gSplashParticles = 0;
    }
}

// Helper name unproven: arguments read right to left, stores left to right.
static inline void SetPt(ValPoint* o, f32 x, f32 y) {
    o->x = x;
    o->y = y;
}
extern "C" void SplashCarInWater(WaterCar* car) {
    for (int i = 0; i < 4; i++) {
        if (car->wheels[i].flags & 8) {
            continue;
        }
        const Vec* wheel_pos = &car->wheels[i].pos;
        Vec p;
        MulVec(&p, wheel_pos, car->axes);
        p.x = p.x + car->pos.x;
        p.y = p.y + car->pos.y;
        p.z = p.z + car->pos.z;
        if (p.y > GetWaterHeight()) {
            continue;
        }
        p.y += 0.5f;
        f32 side = wheel_pos->x > 0.0f ? 1.0f : -1.0f;
        f32 kick = 0.2f + 0.1f * (car->speed * side);
        f32 up = 0.2f + 0.1f * car->speed;
        Vec v;
        v.x = car->vel.x + car->axes[0].x * kick;
        v.y = car->vel.y + car->axes[0].y * kick;
        v.z = car->vel.z + car->axes[0].z * kick;
        up = 5.0f < up ? 5.0f : up;
        ValPoint flat;
        TAddS(&v, &v, &car->axes[1], up);
        SetPt(&flat, car->vel.x, car->vel.z);
        f32 s = SqrtF(flat.x * flat.x + flat.y * flat.y);
        int n = (int)(0.25f * s) < 6 ? (int)(0.25f * s) : 6;
        for (int k = 0; k < n; k++) {
            Vec q = p;
            q.x = q.x + EfxRandomFloat(-0.5f, 0.5f);
            q.z = q.z + EfxRandomFloat(-0.5f, 0.5f);
            q.y = GetWaterHeight();
            f32 a = 2.0f < 0.125f * s ? 2.0f : 0.125f * s;
            Vec w = v;
            w.x = w.x + EfxRandomFloat(-a, a);
            w.y = 2.0f * EfxRandomFloat(0.0f, a);
            w.z = w.z + EfxRandomFloat(-a, a);
            f32 dir = wheel_pos->x > 0.0f ? 1.0f : -1.0f;
            EmitParticleTrail(gSplashParticles, &q, &w, -dir * EfxRandomFloat(0.0f, 3.1415927f));
        }
    }
}


static inline f32 Mag2(f32 x, f32 y) { return (f32)sqrt(x * x + y * y); }

WaterPool::WaterPool(const PoolDesc* pool_desc, const PoolGeom* geometry, const char* texName) {
    memset(&desc, 0, sizeof(desc));
    nx = 1.333f * Mag2(geometry->right.x, geometry->right.y);
    ny = 1.333f * Mag2(geometry->up.x, geometry->up.y);
    if (nx < 3 || ny < 3 || nx * ny > 0x200) {
        GamePanic("water: too small or too big (%dx%d)", nx, ny);
    }
    buf = new ("water mesh") s16[ny * (nx * 2)];
    memset(buf, 0, ny * (nx * 4));
    cur = buf;
    prev = buf + nx * ny;
    desc = *pool_desc;
    desc.color &= 0xFFFFFF;
    timer = 0.0f;
    origin.x = geometry->origin.x;
    origin.y = geometry->origin.y;
    origin.z = geometry->origin.z;
    f32 ix = 1.0f / (nx - 1);
    dxx = geometry->right.x * ix;
    dxz = geometry->right.y * ix;
    f32 iy = 1.0f / (ny - 1);
    dyx = geometry->up.x * iy;
    dyz = geometry->up.y * iy;
    SetVec(&center, geometry->origin.x + 0.5f * (geometry->right.x + geometry->up.x), geometry->origin.y, geometry->origin.z + 0.5f * (geometry->right.y + geometry->up.y));
    radius = PSVECDistance(&center, &origin);
    verts = new ("water vcache") PoolVtx[nx * 2];
    tex = LoadTextureByName(texName, 0);
    Vec c;
    Vec r;
    Vec u;
    r.x = geometry->right.x;
    r.y = 0.0f;
    r.z = geometry->right.y;
    u.x = geometry->up.x;
    u.y = 0.0f;
    u.z = geometry->up.y;
    TAddS(&c, &geometry->origin, &r, 0.5f);
    TAddS(&c, &c, &u, 0.5f);
    AddBetaRacePuddle(&c, radius);
}

// More editing interface hooks.
extern "C" void fn_8029D460(ValueNode* n, f32 theta, f32 x, f32 y) {
    GamePanic("theta %f", theta);
    GamePanic("origin %f %f", x, y);
    GamePanic("origin = (%0.2f, %0.2f), theta = %0.2f", x, y, theta);
    GamePanic("Unknown water command");
    GamePanic("water: tried to create editing interface in non-edit mode");
}

WaterPool::~WaterPool(void) {
    gxForgetTexture(tex);
    delete[] verts;
    delete[] buf;
}

extern "C" {

int IsWaterPoolVisible(WaterPool* pool) {
    f32 z = GetViewAspectScale(-1);
    z = z * z;
    f32 s = GetSquaredDistanceToCamera(&pool->center);
    s *= z;
    f32 lim = (250.0f + pool->radius) * (250.0f + pool->radius);
    int vis = 0;
    if (s < lim &&
        IsSphereOnScreen(&pool->center, pool->radius)) {
        vis = 1;
    }
    return vis;
}

void GetWaterPoolSphere(WaterPool* pool, Vec* center, f32* radius) {
    center->x = pool->center.x;
    center->y = pool->center.y;
    center->z = pool->center.z;
    *radius = pool->radius;
}

void AddWaterPoolHeight(WaterPool* pool, int x, int y, f32 amount);
void UpdateWaterSimulation(WaterPool* pool);
void SetPoolVertex(WaterPool* pool, PoolVtx* vertex, int x, int y);

void UpdateWaterPool(WaterPool* pool) {
    if (pool->timer >= 1.0f - __float_epsilon[0]) {
        f32 amount = EfxRandomFloat(-pool->desc.ripple_amplitude, pool->desc.ripple_amplitude);
        int y = EfxRandomInt(1, pool->ny - 2);
        int x = EfxRandomInt(1, pool->nx - 2);
        AddWaterPoolHeight(pool, x, y, amount);
        pool->timer = pool->timer + (pool->desc.amount - 1.0f);
    } else {
        pool->timer = pool->timer + pool->desc.amount;
    }
    UpdateWaterSimulation(pool);
}

/* Helper names unproven: one textured vertex (boostman.cpp has one like it), and one of the pool's. */
static inline void Vertex(const Vec& q, f32 u, f32 v, u32 color, int idx) { AddStripDrawVertex(q.x, q.y, q.z, u, v, color, idx); }

static inline void DrawVertex(const PoolVtx& v, int idx) { Vertex(v.pos, v.s, v.t, v.color, idx); }

void DrawWaterPool(WaterPool* pool) {
    int n = (pool->ny - 1) * (pool->nx * 2);
    int i;
    const VecMatrix* cam = GetCameraMatrix();
    pool->eye.x = cam->origin.x;
    pool->eye.y = cam->origin.y;
    pool->eye.z = cam->origin.z;
    BeginTexturedDrawWorld(pool->tex);
    if (BeginStripDraw(n)) {
        PoolVtx* rows[2];
        rows[0] = pool->verts;
        rows[1] = pool->verts + pool->nx;
        for (i = 0; i < pool->nx; i++) {
            SetPoolVertex(pool, &rows[0][i], i, 0);
        }
        for (int j = 1; j < pool->ny; j++) {
            for (i = 0; i < pool->nx; i++) {
                SetPoolVertex(pool, &rows[j & 1][i], i, j);
                DrawVertex(rows[1 - (j & 1)][i], i > 0);
                DrawVertex(rows[j & 1][i], i > 0);
            }
        }
        EndStripDraw();
    }
    EndTexturedDraw();
}

void SplashWheelInPool(WaterPool* pool, WaterCar* car, int wheel);
void SplashBodyInPool(WaterPool* pool, const Vec* position, const Vec* vel, f32 body_radius);

void SplashCarInPool(WaterPool* pool, const WaterCarEntry* car_entry) {
    if (Sq(car_entry->car->pos.x - pool->center.x) + Sq(car_entry->car->pos.z - pool->center.z) > Sq(pool->radius)) {
        return;
    }
    for (int w = 0; w < 4; w++) {
        if (!(car_entry->car->wheels[w].flags & 8)) {
            SplashWheelInPool(pool, car_entry->car, w);
        }
    }
    ModelInfo* info = GetModelInfo(GetCarSecondLodModel(car_entry->index < 8 ? gCarModels[car_entry->index] : 0));
    WaterCar* car = car_entry->car;
    Vec c;
    MulVec(&c, &info->center, car->axes);
    c.x = c.x + car->pos.x;
    c.y = c.y + car->pos.y;
    c.z = c.z + car->pos.z;
    SplashBodyInPool(pool, &c, &car_entry->car->vel, 0.8f * info->radius);
}

void CalculateWaterNormal(WaterPool* pool, Vec* normal, int x, int y) {
    if (x == 0 || x == pool->nx - 1 || y == 0 || y == pool->ny - 1) {
        normal->x = 0.0f;
        normal->y = 1.0f;
        normal->z = 0.0f;
        return;
    }
    int i = x + y * pool->nx;
    s16* h = pool->cur;
    f32 gx = (1.0f / 65535.0f) * (0.5f * (h[i - 1] - h[i + 1]));
    f32 gy = (1.0f / 65535.0f) * (0.5f * (h[x + (y - 1) * pool->nx] - h[x + (y + 1) * pool->nx]));
    normal->x = gx * pool->dxx + gy * pool->dyx;
    normal->y = (1.0f - Sq(gx)) + (1.0f - Sq(gy));
    normal->z = gx * pool->dxz + gy * pool->dyz;
    PSVECNormalize(normal, normal);
}

void SetPoolVertex(WaterPool* pool, PoolVtx* vertex, int x, int y) {
    s16 h = pool->cur[x + y * pool->nx];
    SetVec(&vertex->pos, pool->origin.x + x * pool->dxx + y * pool->dyx, pool->origin.y + (1.0f / 65535.0f) * (pool->desc.scale * h),
           pool->origin.z + x * pool->dxz + y * pool->dyz);
    Vec n;
    CalculateWaterNormal(pool, &n, x, y);
    Vec d;
    d.x = vertex->pos.x - pool->eye.x;
    d.y = vertex->pos.y - pool->eye.y;
    d.z = vertex->pos.z - pool->eye.z;
    f32 k = -2.0f * PSVECDotProduct(&n, &d);
    Vec r;
    r.x = d.x + n.x * k;
    r.y = d.y + n.y * k;
    r.z = d.z + n.z * k;
    PSVECNormalize(&r, &r);
    f32 m = 0.5f / (f32)sqrt(Sq(1.0f + r.y) + (Sq(r.x) + Sq(r.z)));
    vertex->s = 0.5f + r.x * m;
    vertex->t = 0.5f + r.z * m;
    vertex->color = pool->desc.color | (pool->desc.minAlpha + (int)((pool->desc.maxAlpha - pool->desc.minAlpha) * (1.0f - Sq(r.y)))) << 24;
}

void UpdateWaterSimulation(WaterPool* pool) {
    f32 damp = 0.9f + 0.1f * pool->desc.damping;
    f32 c = 4.5f * (1.0f - pool->desc.rate) * GetWorldFrameTime();
    c = c * c;
    f32 a = 2.0f - 4.0f * c;
    for (int y = 1; y < pool->ny - 1; y++) {
        for (int x = 1; x < pool->nx - 1; x++) {
            int i = x + y * pool->nx;
            s16* h = pool->cur;
            s16* previous_heights = pool->prev;
            const s16* center = &h[i];
            const s16 previous = previous_heights[i];
            const s16 height = *center;
            const s16 right = center[1];
            const s16 left = center[-1];
            const s16 belowHeight = h[x + (y + 1) * pool->nx];
            const s16 aboveHeight = h[x + (y - 1) * pool->nx];
            int sum = aboveHeight + left + right + belowHeight;
            f32 f = damp * (a * height + c * sum - previous);
            int v = MAX((int)f, -32768);
            previous_heights[i] = MIN(v, 32767);
        }
    }
    s16* t = pool->prev;
    pool->prev = pool->cur;
    pool->cur = t;
}

void AddWaterPoolHeight(WaterPool* pool, int x, int y, f32 amount) {
    s16* h = pool->cur;
    int i = x + y * pool->nx;
    int v = (int)(32767.0f * amount + h[i]);
    v = MAX(v, -32768);
    h[i] = MIN(v, 32767);
}


int IsPointInWaterPool(WaterPool* pool, const Vec* position) {
    int in = 0;
    ValPoint d;
    SetPt(&d, position->x - pool->origin.x, position->z - pool->origin.z);
    f32 v = Dot2D(d.x, d.y, pool->dyx, pool->dyz);
    f32 u = Dot2D(d.x, d.y, pool->dxx, pool->dxz);
    int inside = 0;
    if (InRange(u, 0.5f, pool->nx - 1.5f) && InRange(v, 0.5f, pool->ny - 1.5f)) {
        inside = 1;
    }
    if (inside) {
        if (position->y < pool->origin.y - 0.1f) {
            in = 1;
        }
    }
    return in;
}

/* Helper name unproven: o = a + b * k. */
static inline void MadPt(ValPoint* o, const ValPoint& a, const ValPoint& b, f32 k) {
    o->x = a.x + b.x * k;
    o->y = a.y + b.y * k;
}

void SplashBodyInPool(WaterPool* pool, const Vec* position, const Vec* vel, f32 body_radius) {
    Vec base;
    Vec pos;
    Vec w;
    ValPoint d;
    ValPoint v;
    ValPoint q;
    ValPoint dir;
    if (position->y - body_radius > pool->origin.y - 0.1f) {
        return;
    }
    SetPt(&d, position->x - pool->origin.x, position->z - pool->origin.z);
    SetPt(&v, vel->x, vel->z);
    f32 s2 = v.x * v.x + v.y * v.y;
    if (AbsFloat(s2) <= __float_epsilon[0]) {
        return;
    }
    f32 dy = position->y - pool->origin.y;
    f32 depth = sqrt(body_radius * body_radius - dy * dy);
    f32 speed = Mag2(v.x, v.y);
    f32 inv = 1.0f / speed;
    MadPt(&q, d, v, depth * inv);
    int gx = Round(Dot2D(q.x, q.y, pool->dxx, pool->dxz));
    int gy = Round(Dot2D(q.x, q.y, pool->dyx, pool->dyz));
    if (gx < 1 || gx >= pool->nx - 1 || gy < 1 || gy >= pool->ny - 1) {
        return;
    }
    pool->cur[gx + gy * pool->nx] = -32768;
    f32 dirx = v.y * inv;
    SetVec(&base, pool->origin.x + q.x, pool->origin.y + 0.25f, pool->origin.z + q.y);
    dir.x = dirx;
    dir.y = v.x * inv;
    f32 a = 2.0f < 0.125f * speed ? 2.0f : 0.125f * speed;
    int n = (int)(0.25f * speed) < 10 ? (int)(0.25f * speed) : 10;
    for (int k = 0; k < n; k++) {
        SetVec(&pos, base.x + dir.x * EfxRandomFloat(-0.5f, 0.5f), base.y, base.z + dir.y * EfxRandomFloat(-0.5f, 0.5f));
        SetVec(&w, v.x + dir.x * (4.0f * EfxRandomFloat(-a, a)), (3.0f < (0.1f * speed) ? 3.0f : (0.1f * speed)) + 2.0f * EfxRandomFloat(0.0f, a),
               v.y + dir.y * (4.0f * EfxRandomFloat(-a, a)));
        EmitParticles(gSplashParticles, &pos, &w);
    }
}

void SplashWheelInPool(WaterPool* pool, WaterCar* car, int wheel) {
    const Vec* wheel_pos = &car->wheels[wheel].pos;
    Vec at;
    MulVec(&at, wheel_pos, car->axes);
    at.x = at.x + car->pos.x;
    at.y = at.y + car->pos.y;
    at.z = at.z + car->pos.z;
    if (IsPointInWaterPool(pool, &at)) {
        at.y += 0.5f;
        f32 kick = 0.2f + 0.1f * (car->speed * (wheel_pos->x > 0.0f ? 1.0f : -1.0f));
        Vec v;
        v.x = car->vel.x + car->axes[0].x * kick;
        v.y = car->vel.y + car->axes[0].y * kick;
        v.z = car->vel.z + car->axes[0].z * kick;
        f32 up = 0.2f + 0.1f * car->speed;
        up = 5.0f < up ? 5.0f : up;
        v.x = v.x + car->axes[1].x * up;
        v.y = v.y + car->axes[1].y * up;
        v.z = v.z + car->axes[1].z * up;
        f32 dir = wheel_pos->x > 0.0f ? 1.0f : -1.0f;
        EmitParticleTrail(gSplashParticles, &at, &v, -dir * EfxRandomFloat(0.0f, 3.1415927f));
    }
}

}  // extern "C"

WaterShallow::WaterShallow(const PoolGeom* geometry, const char* texName) {
    Vec r;
    r.x = geometry->right.x;
    r.y = 0.0f;
    r.z = geometry->right.y;
    Vec u;
    u.x = geometry->up.x;
    u.y = 0.0f;
    u.z = geometry->up.y;
    corners[0].x = geometry->origin.x;
    corners[0].y = geometry->origin.y;
    corners[0].z = geometry->origin.z;
    corners[1].x = corners[0].x + r.x;
    corners[1].y = corners[0].y + r.y;
    corners[1].z = corners[0].z + r.z;
    corners[2].x = corners[0].x + u.x;
    corners[2].y = corners[0].y + u.y;
    corners[2].z = corners[0].z + u.z;
    corners[3].x = corners[1].x + u.x;
    corners[3].y = corners[1].y + u.y;
    corners[3].z = corners[1].z + u.z;
    Vec c;
    SetVec(&c, corners[0].x + 0.5f * (corners[3].x - corners[0].x), corners[0].y + 0.5f * (corners[3].y - corners[0].y),
           corners[0].z + 0.5f * (corners[3].z - corners[0].z));
    center = c;
    radius = PSVECDistance(&corners[0], &center);
    tex = LoadTextureByName(texName, 0);
}

WaterShallow::~WaterShallow(void) { gxForgetTexture(tex); }

extern "C" {

void DrawWaterShallow(WaterShallow* shallow) {
    BeginTexturedDrawWorld(shallow->tex);
    if (BeginStripDraw(4)) {
        Vec eye = GetCameraMatrix()->origin;
        Vec* corner = shallow->corners;
        for (int i = 0; i < ARRAY_SIZE(shallow->corners); i++, corner++) {
            Vec d;
            d.x = corner->x - eye.x;
            d.y = corner->y - eye.y;
            d.z = corner->z - eye.z;
            Vec r;
            SetVec(&r, d.x, -d.y, d.z);
            PSVECNormalize(&r, &r);
            f32 m = 0.5f / (f32)sqrt(Sq(1.0f + r.y) + (Sq(r.x) + Sq(r.z)));
            f32 t = 0.5f + r.z * m;
            f32 u = 0.5f + r.x * m;
            AddStripDrawVertex(corner->x, corner->y, corner->z, u, t, -1, i > 1);
        }
        EndStripDraw();
    }
    EndTexturedDraw();
}

void SplashWheelInShallow(WaterShallow* shallow, WaterCar* car, int wheel);

void SplashCarInShallow(WaterShallow* shallow, const WaterCarEntry* car_entry) {
    if (Sq(car_entry->car->pos.x - shallow->center.x) + Sq(car_entry->car->pos.z - shallow->center.z) > Sq(shallow->radius)) {
        return;
    }
    for (int w = 0; w < 4; w++) {
        if (!(car_entry->car->wheels[w].flags & 8)) {
            SplashWheelInShallow(shallow, car_entry->car, w);
        }
    }
}

int IsWaterShallowVisible(WaterShallow* shallow) {
    f32 far = 22500.0f;
    int vis = 0;
    if (GetSquaredDistanceToCamera(&shallow->center) < far && IsSphereOnScreen(&shallow->center, shallow->radius)) {
        vis = 1;
    }
    return vis;
}

int IsPointInShallowWater(WaterShallow* shallow, const Vec* position) {
    int in = 0;
    int inside = 0;
    if (InRange(position->x, MinF(shallow->corners[0].x, shallow->corners[3].x), MaxF(shallow->corners[0].x, shallow->corners[3].x)) &&
        InRange(position->z, MinF(shallow->corners[0].z, shallow->corners[3].z), MaxF(shallow->corners[0].z, shallow->corners[3].z))) {
        inside = 1;
    }
    if (inside) {
        if (position->y < shallow->corners[0].y - 0.1f) {
            in = 1;
        }
    }
    return in;
}

void SplashWheelInShallow(WaterShallow* shallow, WaterCar* car, int wheel) {
    const Vec* wheel_pos = &car->wheels[wheel].pos;
    Vec at;
    MulVec(&at, wheel_pos, car->axes);
    at.x = at.x + car->pos.x;
    at.y = at.y + car->pos.y;
    at.z = at.z + car->pos.z;
    if (IsPointInShallowWater(shallow, &at)) {
        at.y += 0.5f;
        f32 kick = 0.2f + 0.1f * (car->speed * (wheel_pos->x > 0.0f ? 1.0f : -1.0f));
        Vec v;
        v.x = car->vel.x + car->axes[0].x * kick;
        v.y = car->vel.y + car->axes[0].y * kick;
        v.z = car->vel.z + car->axes[0].z * kick;
        f32 up = 0.2f + 0.1f * car->speed;
        up = 5.0f < up ? 5.0f : up;
        v.x = v.x + car->axes[1].x * up;
        v.y = v.y + car->axes[1].y * up;
        v.z = v.z + car->axes[1].z * up;
        f32 dir = wheel_pos->x > 0.0f ? 1.0f : -1.0f;
        EmitParticleTrail(gSplashParticles, &at, &v, -dir * EfxRandomFloat(0.0f, 3.1415927f));
    }
}

}  // extern "C"

// Creates the editing interface. Dead-stripped from the game (no symbol, no code in retail), but it is why
// the abstract base's vtable is in .data and why Unk14's weak copy comes before Close in .text.
// Helper name unproven.
int WaterCreateEditIface(void) {
    WaterIface* w = new WaterIface;
    return w->Unk14();
}

void WaterIface::Close(void) {}

void WaterIface::Begin(void) {}

void WaterIface::End(void) {}
