// Water pools (0x8029C1C4-0x8029EF70): the flat water plane, rippling 3D pools (a damped wave
// height field drawn as an environment-mapped strip mesh) and flat shallows, with wheel and body
// splashes from the cars. Names are guesses apart from the file names, value keys and messages.
#include "game/common.h"
#include "game/modelinfo.h"
#include "game/partparams.h"
#include "game/plainvec.h"
#include "game/vecmatrix.h"
#include <revolution/MTX/vec.h>
#include "macros.h"
#include <revolution/MTX.h>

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
    f32 unk14;      // offset 0x14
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
int ResourceExists(const char* name);
ValueTable* fn_80131810(const char* name);
void FreeValueTable(ValueTable* t);
void AddBetaRacePuddle(const Vec* c, f32 r);
f32 GetWorldFrameTime(void);
f32 GetViewAspectScale(s32 a);
s32 GetCarSecondLodModel(void* model);
void RegisterEfxCallback(void (*cb)(const WaterCarEntry* e, int n));
int EfxRandomInt(int lo, int hi);
f32 EfxRandomFloat(f32 lo, f32 hi);
void* CreateParticleSystem(void* desc, const char* name, const char* tex);
void DestroyParticleSystem(void* e);
void fn_8028E584(void* e, const Vec* p, const Vec* v);
void EmitParticleTrail(void* e, const Vec* p, const Vec* v, f32 spin);
ValueNode* FindTrackEffectNode(const char* name);
int fn_802BF4F0(void);
f32 fn_802BF590(void);
ModelInfo* fn_802C6C34(s32 model);
void mrModelUnload(s32 model);
s32 mrModelLoad(const char* name, s32 inst, const char* prefix);
void mrModelDraw(s32 model);
void fn_802C8230(f32 a);
void fn_802C8234(f32 a);
const VecMatrix* GetCameraMatrix(void);
f32 GetDistanceToCamera(const Vec* p);
f32 GetSquaredDistanceToCamera(const Vec* p);
void BeginTexturedDrawWorld(s32 tex);
void fn_802C8D74(void);
int BeginStripDraw(int n);
void fn_802C8E00(f32 x, f32 y, f32 z, f32 u, f32 v, u32 color, int idx);
void fn_802C8E48(void);
int IsSphereOnScreen(const Vec* c, f32 r);
s32 fn_802CAC28(const char* name, int flags);
void gxForgetTexture(s32 tex);
void fn_802E317C(const char* fmt, ...);
double sqrt(double x);
void* memset(void* dst, int c, size_t n);
}

// WaterFrame: vecmatrix.h's VecMatrix.
void* operator new(size_t size, const char* name);
void* operator new[](size_t size, const char* name);

extern void* lbl_80488648[];  // car models
extern f32 __float_epsilon[];    // FLT_EPSILON

static inline f32 Dot3(f32 ax, f32 bx, f32 ay, f32 by, f32 az, f32 bz) { return ax * bx + ay * by + az * bz; }

static inline void MulVec(Vec* out, const Vec* in, const Vec* m) {
    if (out == in) {
        f32 x = Dot3(in->x, m[0].x, in->y, m[1].x, in->z, m[2].x);
        f32 y = Dot3(in->x, m[0].y, in->y, m[1].y, in->z, m[2].y);
        f32 z = Dot3(in->x, m[0].z, in->y, m[1].z, in->z, m[2].z);
        out->x = x;
        out->y = y;
        out->z = z;
    } else {
        out->x = Dot3(in->x, m[0].x, in->y, m[1].x, in->z, m[2].x);
        out->y = Dot3(in->x, m[0].y, in->y, m[1].y, in->z, m[2].y);
        out->z = Dot3(in->x, m[0].z, in->y, m[1].z, in->z, m[2].z);
    }
}

static inline void SetVec(Vec* v, f32 x, f32 y, f32 z) {
    v->x = x;
    v->y = y;
    v->z = z;
}

static inline f32 Sq(f32 x) { return x * x; }
static inline f32 MinF(f32 a, f32 b) { return a < b ? a : b; }
static inline f32 MaxF(f32 a, f32 b) { return a > b ? a : b; }

static inline int InRange(f32 v, f32 lo, f32 hi) {
    int in = 0;
    if (v >= lo - __float_epsilon[0] && v <= hi + __float_epsilon[0]) {
        in = 1;
    }
    return in;
}

ModuleTag lbl_8055F7E8;
s32 lbl_8055CAA8 = -1;      // flat water model
WaterPool* gWaterPools[8];
WaterShallow* lbl_804B5030[16];
s32 gWaterPoolCount;           // pool count
s32 gShallowWaterCount;           // shallow count
void* gSplashParticles;         // splash emitter
s32 lbl_8055F7FC;

// Editing interface hooks; dead-stripped from the game but their strings remain.
extern "C" void fn_8029C1C0(ValueNode* n, WaterIface* w) {
    fn_802E317C("water iface");
    fn_802E317C("Flat Water");
    n->GetReal("amplitude");
    n->GetReal("viscosity");
    n->GetReal("disturbance_rate");
    n->GetReal("disturbance_amount");
    n->GetReal("min_alpha");
    n->GetReal("max_alpha");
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
extern "C" void fn_8029CD48(WaterCar* car);
extern "C" void fn_8029C450(const WaterCarEntry* e, int n);
extern "C" void fn_8029C3EC(void);

extern "C" {
int IsWaterPoolVisible(WaterPool* p);
void GetWaterPoolSphere(WaterPool* p, Vec* c, f32* r);
void UpdateWaterPool(WaterPool* p);
void DrawWaterPool(WaterPool* p);
void fn_8029D7D0(WaterPool* p, const WaterCarEntry* e);
void DrawWaterShallow(WaterShallow* s);
void SplashCarInShallow(WaterShallow* s, const WaterCarEntry* e);
int IsWaterShallowVisible(WaterShallow* s);

void InitWaterPools(void) {
    lbl_8055F7FC = 0;
    LoadFlatWaterModel();
    Load3DWaterPools();
    LoadShallowWater();
    CreateWaterSplashParticles();
    CheckWaterPoolSpacing();
    if (fn_802BF4F0() || gWaterPoolCount > 0 || gShallowWaterCount > 0) {
        RegisterEfxCallback(fn_8029C450);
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
    if (lbl_8055CAA8 != -1) {
        mrModelDraw(lbl_8055CAA8);
    }
    WaterPool* best = 0;
    f32 bestDist = 0.0f;
    int i;
    for (i = 0; i < gWaterPoolCount; i++) {
        WaterPool* p = gWaterPools[i];
        if (IsWaterPoolVisible(p)) {
            Vec c;
            f32 r;
            GetWaterPoolSphere(p, &c, &r);
            f32 d = GetDistanceToCamera(&c) - r;
            if (!best || d < bestDist) {
                best = p;
                bestDist = d;
            }
        }
    }
    if (best) {
        DrawWaterPool(best);
    }
    for (int k = 0; k < gShallowWaterCount; k++) {
        if (IsWaterShallowVisible(lbl_804B5030[k])) {
            DrawWaterShallow(lbl_804B5030[k]);
        }
    }
}

}  // extern "C"

extern "C" void fn_8029C3EC(void) {}

WaterIface::~WaterIface(void) { Close(); }

/* Helper unproven: retail creates 0.9f, 0.05f and 0.1f right after the 0.0f of DrawWaterPools and before the literals of
   fn_8029C450, although their first users in the code are three later functions. An unused static function with
   those three literals was compiled here (the linker drops it; its constants stay in .sdata2). */
static f32 RippleDamp(f32 a, f32 b) {
    f32 d = 0.9f * a;
    d += 0.05f * b;
    return d + 0.1f;
}

extern "C" void fn_8029C450(const WaterCarEntry* e, int n) {
    f32 far = 2500.0f;
    if ((f32)__fabs(GetWorldFrameTime()) <= __float_epsilon[0]) {
        return;
    }
    for (int i = 0; i < n; e++, i++) {
        if (e->dist < far && e->car->speed > 2.5f && e->active) {
            for (int j = 0; j < gWaterPoolCount; j++) {
                fn_8029D7D0(gWaterPools[j], e);
            }
            for (int j = 0; j < gShallowWaterCount; j++) {
                SplashCarInShallow(lbl_804B5030[j], e);
            }
            if (fn_802BF4F0()) {
                fn_8029CD48(e->car);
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
        lbl_8055CAA8 = mrModelLoad(model, 0, 0);
    } else {
        lbl_8055CAA8 = -1;
    }
    ValueNode* n = FindTrackEffectNode(table);
    if (n) {
        period = n->GetReal("period");
        amplitude = n->GetReal("amplitude");
    }
    fn_802C8230(period);
    fn_802C8234(amplitude);
}

extern "C" void UnloadFlatWaterModel(void) {
    if (lbl_8055CAA8 != -1) {
        mrModelUnload(lbl_8055CAA8);
    }
}

extern "C" void CheckWaterPoolSpacing(void) {
    WaterPool** p = gWaterPools;
    WaterPool** q;
    for (int i = 0; i < gWaterPoolCount; p++, i++) {
        Vec c;
        f32 r;
        GetWaterPoolSphere(*p, &c, &r);
        q = &gWaterPools[i + 1];
        for (int j = i + 1; j < gWaterPoolCount; q++, j++) {
            Vec c2;
            f32 r2;
            GetWaterPoolSphere(*q, &c2, &r2);
            if (PSVECDistance((const Vec*)&c, (const Vec*)&c2) < r2 + (250.0f + r)) {
                fn_802E317C("water: pools are too close");
            }
        }
    }
}

extern "C" void Load3DWaterPools(void) {
    gWaterPoolCount = 0;
    ValueTable* t = fn_80131810("water3d.val");
    if (t) {
        PoolDesc d;
        memset(&d, 0, sizeof(d));
        d.scale = 0.25f;
        d.visc = 0.0f;
        d.rate = 0.0f;
        d.damping = 0.9875f;
        d.amount = 0.05f;
        d.unk14 = 0.05f;
        d.color = -1;
        d.minAlpha = 0x20;
        d.maxAlpha = 0xE4;
        for (int i = 0; t->GetChild(i); i++) {
            if (gWaterPoolCount >= 8) {
                fn_802E317C("water: exceeded pool limit (%d)", 8);
            }
            ValueNode* n = t->GetChild(i);
            const char* tex = n->GetValue("texture_name");
            PoolGeom g;
            g.origin = n->GetVec3("origin");
            g.right = n->GetPoint("right");
            g.up = n->GetPoint("up");
            WaterPool* p = new ("water pool") WaterPool(&d, &g, tex);
            gWaterPools[gWaterPoolCount] = p;
            gWaterPoolCount++;
        }
        FreeValueTable(t);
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
    ValueTable* t = fn_80131810("water2d.val");
    if (t) {
        for (int i = 0; t->GetChild(i); i++) {
            if (gShallowWaterCount >= 16) {
                fn_802E317C("water: exceeded shallow limit (%d)", 16);
            }
            ValueNode* n = t->GetChild(i);
            const char* tex = n->GetValue("texture_name");
            PoolGeom g;
            g.origin = n->GetVec3("origin");
            g.right = n->GetPoint("right");
            g.up = n->GetPoint("up");
            WaterShallow* s = new ("water shallow") WaterShallow(&g, tex);
            lbl_804B5030[gShallowWaterCount] = s;
            gShallowWaterCount++;
        }
        FreeValueTable(t);
    }
}

extern "C" void FreeShallowWater(void) {
    for (int i = 0; i < gShallowWaterCount; i++) {
        delete lbl_804B5030[i];
    }
    gShallowWaterCount = 0;
}

struct SplashColor {
    SplashColor(void) {}
    SplashColor(f32 a, f32 b, f32 c) {
        r = a;
        g = b;
        b_ = c;
    }
    f32 r;
    f32 g;
    f32 b_;
};

extern "C" void CreateWaterSplashParticles(void) {
    const char* tex = "splash.tex";
    f32 shading = 0.75f;
    ValueNode* n = FindTrackEffectNode("water");
    if (n) {
        tex = n->GetString("splash_texture", tex);
        shading = n->GetFloat("shading", shading);
    }
    if (fn_802BF4F0() || gWaterPoolCount > 0 || gShallowWaterCount > 0) {
        PartParams e;
        e.type = 2;
        e.maxParticles = 0x200;
        e.maxLife = 0.75f;
        e.spewRate = 0.75f;
        e.spread = ValV3(1.0f, 1.0f, 1.0f);
        e.velScale = ValV3(1.0f, 1.0f, 1.0f);
        e.upKick = 0.5f;
        e.gravity = 0.75f;
        e.drag = 0.5f;
        e.priority = 5;
        e.shading = shading;
        e.sizeConst = 0.75f;
        e.sizeRamp = 0.25f;
        e.alphaConst = 1.0f;
        e.alphaRamp = -1.0f;
        e.blueConst = 1.0f;
        e.greenConst = 1.0f;
        e.redConst = 1.0f;
        e.angConst = 1.0f;
        gSplashParticles = CreateParticleSystem(&e, "splash", tex);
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

static inline f32 SqrtF(f32 v) { return (f32)sqrt(v); }

static inline void MadT(Vec* o, const Vec* a, const Vec* b, f32 s) {
    o->x = a->x + b->x * s;
    o->y = a->y + b->y * s;
    o->z = a->z + b->z * s;
}
// Helper name unproven: arguments read right to left, stores left to right.
static inline void SetVP(ValPoint* p, f32 x, f32 y) {
    p->x = x;
    p->y = y;
}
extern "C" void fn_8029CD48(WaterCar* car) {
    for (int i = 0; i < 4; i++) {
        if (car->wheels[i].flags & 8) {
            continue;
        }
        const Vec* wp = &car->wheels[i].pos;
        Vec p;
        MulVec(&p, wp, car->axes);
        p.x = p.x + car->pos.x;
        p.y = p.y + car->pos.y;
        p.z = p.z + car->pos.z;
        if (p.y > fn_802BF590()) {
            continue;
        }
        p.y += 0.5f;
        f32 side = wp->x > 0.0f ? 1.0f : -1.0f;
        f32 kick = 0.2f + 0.1f * (car->speed * side);
        f32 up = 0.2f + 0.1f * car->speed;
        Vec v;
        v.x = car->vel.x + car->axes[0].x * kick;
        v.y = car->vel.y + car->axes[0].y * kick;
        v.z = car->vel.z + car->axes[0].z * kick;
        up = 5.0f < up ? 5.0f : up;
        ValPoint flat;
        MadT(&v, &v, &car->axes[1], up);
        SetVP(&flat, car->vel.x, car->vel.z);
        f32 s = SqrtF(flat.x * flat.x + flat.y * flat.y);
        int n = (int)(0.25f * s) < 6 ? (int)(0.25f * s) : 6;
        for (int k = 0; k < n; k++) {
            Vec q = p;
            q.x = q.x + EfxRandomFloat(-0.5f, 0.5f);
            q.z = q.z + EfxRandomFloat(-0.5f, 0.5f);
            q.y = fn_802BF590();
            f32 a = 2.0f < 0.125f * s ? 2.0f : 0.125f * s;
            Vec w = v;
            w.x = w.x + EfxRandomFloat(-a, a);
            w.y = 2.0f * EfxRandomFloat(0.0f, a);
            w.z = w.z + EfxRandomFloat(-a, a);
            f32 dir = wp->x > 0.0f ? 1.0f : -1.0f;
            EmitParticleTrail(gSplashParticles, &q, &w, -dir * EfxRandomFloat(0.0f, 3.1415927f));
        }
    }
}


static inline f32 Mag2(f32 x, f32 y) { return (f32)sqrt(x * x + y * y); }

WaterPool::WaterPool(const PoolDesc* d, const PoolGeom* g, const char* texName) {
    memset(&desc, 0, sizeof(desc));
    nx = 1.333f * Mag2(g->right.x, g->right.y);
    ny = 1.333f * Mag2(g->up.x, g->up.y);
    if (nx < 3 || ny < 3 || nx * ny > 0x200) {
        fn_802E317C("water: too small or too big (%dx%d)", nx, ny);
    }
    buf = new ("water mesh") s16[ny * (nx * 2)];
    memset(buf, 0, ny * (nx * 4));
    cur = buf;
    s32 n = nx * ny;
    n <<= 1;
    prev = (s16*)((char*)buf + n);
    desc = *d;
    desc.color &= 0xFFFFFF;
    timer = 0.0f;
    origin.x = g->origin.x;
    origin.y = g->origin.y;
    origin.z = g->origin.z;
    f32 ix = 1.0f / (nx - 1);
    dxx = g->right.x * ix;
    dxz = g->right.y * ix;
    f32 iy = 1.0f / (ny - 1);
    dyx = g->up.x * iy;
    dyz = g->up.y * iy;
    SetVec(&center, g->origin.x + 0.5f * (g->right.x + g->up.x), g->origin.y, g->origin.z + 0.5f * (g->right.y + g->up.y));
    radius = PSVECDistance((const Vec*)&center, (const Vec*)&origin);
    verts = new ("water vcache") PoolVtx[nx * 2];
    tex = fn_802CAC28(texName, 0);
    Vec c;
    Vec r;
    Vec u;
    r.x = g->right.x;
    r.y = 0.0f;
    r.z = g->right.y;
    u.x = g->up.x;
    u.y = 0.0f;
    u.z = g->up.y;
    MadT(&c, (const Vec*)&g->origin, &r, 0.5f);
    MadT(&c, &c, &u, 0.5f);
    AddBetaRacePuddle(&c, radius);
}

// More editing interface hooks.
extern "C" void fn_8029D460(ValueNode* n, f32 t, f32 x, f32 y) {
    fn_802E317C("theta %f", t);
    fn_802E317C("origin %f %f", x, y);
    fn_802E317C("origin = (%0.2f, %0.2f), theta = %0.2f", x, y, t);
    fn_802E317C("Unknown water command");
    fn_802E317C("water: tried to create editing interface in non-edit mode");
}

WaterPool::~WaterPool(void) {
    gxForgetTexture(tex);
    delete[] verts;
    delete[] buf;
}

extern "C" {

int IsWaterPoolVisible(WaterPool* p) {
    f32 z = GetViewAspectScale(-1);
    z = z * z;
    f32 s = GetSquaredDistanceToCamera(&p->center);
    s *= z;
    f32 lim = (250.0f + p->radius) * (250.0f + p->radius);
    int vis = 0;
    if (s < lim &&
        IsSphereOnScreen(&p->center, p->radius)) {
        vis = 1;
    }
    return vis;
}

void GetWaterPoolSphere(WaterPool* p, Vec* c, f32* r) {
    c->x = p->center.x;
    c->y = p->center.y;
    c->z = p->center.z;
    *r = p->radius;
}

void AddWaterPoolHeight(WaterPool* p, int x, int y, f32 amount);
void UpdateWaterSimulation(WaterPool* p);
void SetPoolVertex(WaterPool* p, PoolVtx* v, int x, int y);

void UpdateWaterPool(WaterPool* p) {
    if (p->timer >= 1.0f - __float_epsilon[0]) {
        f32 amount = EfxRandomFloat(-p->desc.unk14, p->desc.unk14);
        int y = EfxRandomInt(1, p->ny - 2);
        int x = EfxRandomInt(1, p->nx - 2);
        AddWaterPoolHeight(p, x, y, amount);
        p->timer = p->timer + (p->desc.amount - 1.0f);
    } else {
        p->timer = p->timer + p->desc.amount;
    }
    UpdateWaterSimulation(p);
}

/* Helper name unproven. */
static inline void DrawWaterStrip(WaterPool* p, PoolVtx** rows, int j, int& i) {
    PoolVtx* a;
    PoolVtx* b;
    a = rows[j & 1];
    b = rows[1 - (j & 1)];
    for (i = 0; i < p->nx; i++) {
        SetPoolVertex(p, (PoolVtx*)((u8*)a + i * (int)sizeof(PoolVtx)), i, j);
        const PoolVtx& vertexBack = *(const PoolVtx*)((const u8*)b + i * (int)sizeof(PoolVtx));
        const f32 xBack = vertexBack.pos.x;
        const f32 vBack = vertexBack.t;
        const f32 uBack = vertexBack.s;
        fn_802C8E00(xBack, vertexBack.pos.y, vertexBack.pos.z, uBack, vBack, vertexBack.color, i > 0);
        const PoolVtx& vertexFront = *(const PoolVtx*)((const u8*)a + i * (int)sizeof(PoolVtx));
        const f32 xFront = vertexFront.pos.x;
        const f32 vFront = vertexFront.t;
        const f32 uFront = vertexFront.s;
        fn_802C8E00(xFront, vertexFront.pos.y, vertexFront.pos.z, uFront, vFront, vertexFront.color, i > 0);
    }
}

void DrawWaterPool(WaterPool* p) {
    int i = (p->ny - 1) * (p->nx * 2);
    const VecMatrix* cam = GetCameraMatrix();
    p->eye.x = cam->origin.x;
    p->eye.y = cam->origin.y;
    p->eye.z = cam->origin.z;
    BeginTexturedDrawWorld(p->tex);
    if (BeginStripDraw(i)) {
        PoolVtx* rows[2];
        PoolVtx* first = p->verts;
        rows[0] = first;
        rows[1] = first + p->nx;
        for (i = 0; i < p->nx; i++) {
            SetPoolVertex(p, (PoolVtx*)((u8*)first + i * (int)sizeof(PoolVtx)), i, 0);
        }
        PoolVtx** table = &rows[0];
        for (int j = 1; j < p->ny; j++) {
            DrawWaterStrip(p, table, j, i);
        }
        fn_802C8E48();
    }
    fn_802C8D74();
}

void SplashWheelInPool(WaterPool* p, WaterCar* car, int w);
void fn_8029E130(WaterPool* p, const Vec* at, const Vec* vel, f32 r);

void fn_8029D7D0(WaterPool* p, const WaterCarEntry* e) {
    f32 r2 = p->radius * p->radius;
    f32 dz = e->car->pos.z - p->center.z;
    f32 dx = e->car->pos.x - p->center.x;
    f32 xx = dx * dx;
    f32 zz = dz * dz;
    if (xx + zz > r2) {
        return;
    }
    for (int w = 0; w < 4; w++) {
        if (!(e->car->wheels[w].flags & 8)) {
            SplashWheelInPool(p, e->car, w);
        }
    }
    ModelInfo* m = fn_802C6C34(GetCarSecondLodModel(e->index < 8 ? lbl_80488648[e->index] : 0));
    WaterCar* car = e->car;
    Vec c;
    MulVec(&c, (Vec*)&m->center, car->axes);
    c.x = c.x + car->pos.x;
    c.y = c.y + car->pos.y;
    c.z = c.z + car->pos.z;
    fn_8029E130(p, &c, &e->car->vel, 0.8f * m->radius);
}

void CalculateWaterNormal(WaterPool* p, Vec* n, int x, int y) {
    if (x == 0 || x == p->nx - 1 || y == 0 || y == p->ny - 1) {
        n->x = 0.0f;
        n->y = 1.0f;
        n->z = 0.0f;
        return;
    }
    int i = x + y * p->nx;
    s16* h = p->cur;
    f32 gx = (1.0f / 65535.0f) * (0.5f * (h[i - 1] - h[i + 1]));
    f32 gy = (1.0f / 65535.0f) * (0.5f * (h[x + (y - 1) * p->nx] - h[x + (y + 1) * p->nx]));
    n->x = gx * p->dxx + gy * p->dyx;
    n->y = (1.0f - Sq(gx)) + (1.0f - Sq(gy));
    n->z = gx * p->dxz + gy * p->dyz;
    PSVECNormalize(n, n);
}

void SetPoolVertex(WaterPool* p, PoolVtx* v, int x, int y) {
    s16 h = p->cur[x + y * p->nx];
    SetVec(&v->pos, p->origin.x + x * p->dxx + y * p->dyx, p->origin.y + (1.0f / 65535.0f) * (p->desc.scale * h),
           p->origin.z + x * p->dxz + y * p->dyz);
    Vec n;
    CalculateWaterNormal(p, &n, x, y);
    Vec d;
    d.x = v->pos.x - p->eye.x;
    d.y = v->pos.y - p->eye.y;
    d.z = v->pos.z - p->eye.z;
    f32 k = -2.0f * PSVECDotProduct(&n, &d);
    Vec r;
    r.x = d.x + n.x * k;
    r.y = d.y + n.y * k;
    r.z = d.z + n.z * k;
    PSVECNormalize(&r, &r);
    f32 m = 0.5f / (f32)sqrt(Sq(1.0f + r.y) + (Sq(r.x) + Sq(r.z)));
    v->s = 0.5f + r.x * m;
    v->t = 0.5f + r.z * m;
    v->color = p->desc.color | (p->desc.minAlpha + (int)((p->desc.maxAlpha - p->desc.minAlpha) * (1.0f - Sq(r.y)))) << 24;
}

void UpdateWaterSimulation(WaterPool* p) {
    f32 damp = 0.9f + 0.1f * p->desc.damping;
    f32 c = 4.5f * (1.0f - p->desc.rate) * GetWorldFrameTime();
    c = c * c;
    f32 a = 2.0f - 4.0f * c;
    for (int y = 1; y < p->ny - 1; y++) {
        for (int x = 1; x < p->nx - 1; x++) {
            int i = x + y * p->nx;
            s16* h = p->cur;
            s16* o = p->prev;
            const s16* center = &h[i];
            const s16 previous = o[i];
            const s16 height = *center;
            const s16 right = center[1];
            const s16 left = center[-1];
            const s16 belowHeight = h[x + (y + 1) * p->nx];
            const s16 aboveHeight = h[x + (y - 1) * p->nx];
            int sum = aboveHeight + left + right + belowHeight;
            f32 f = damp * (a * height + c * sum - previous);
            int v = MAX((int)f, -32768);
            o[i] = MIN(v, 32767);
        }
    }
    s16* t = p->prev;
    p->prev = p->cur;
    p->cur = t;
}

void AddWaterPoolHeight(WaterPool* p, int x, int y, f32 amount) {
    s16* h = p->cur;
    int i = x + y * p->nx;
    int v = (int)(32767.0f * amount + h[i]);
    v = MAX(v, -32768);
    h[i] = MIN(v, 32767);
}

static inline f32 Dot2(f32 ax, f32 ay, f32 bx, f32 by) { return ax * bx + ay * by; }

static inline void SetPt(ValPoint* o, f32 x, f32 y) {
    o->x = x;
    o->y = y;
}

int IsPointInWaterPool(WaterPool* p, const Vec* at) {
    int in = 0;
    ValPoint d;
    SetPt(&d, at->x - p->origin.x, at->z - p->origin.z);
    f32 v = Dot2(d.x, d.y, p->dyx, p->dyz);
    f32 u = Dot2(d.x, d.y, p->dxx, p->dxz);
    int inside = 0;
    if (InRange(u, 0.5f, p->nx - 1.5f) && InRange(v, 0.5f, p->ny - 1.5f)) {
        inside = 1;
    }
    if (inside) {
        if (at->y < p->origin.y - 0.1f) {
            in = 1;
        }
    }
    return in;
}

static inline f32 AbsF(f32 v) { double a = __fabs(v); return a; }

// Helper name unproven.
static inline int NearestCell(f32 v) {
    return (int)(v < 0.0f ? v - 0.5f : 0.5f + v);
}

/* Helper name unproven: o = a + b * k. */
static inline void MadPt(ValPoint* o, const ValPoint& a, const ValPoint& b, f32 k) {
    o->x = a.x + b.x * k;
    o->y = a.y + b.y * k;
}

void fn_8029E130(WaterPool* p, const Vec* at, const Vec* vel, f32 r) {
    Vec base;
    Vec pos;
    Vec w;
    ValPoint d;
    ValPoint v;
    ValPoint q;
    ValPoint dir;
    if (at->y - r > p->origin.y - 0.1f) {
        return;
    }
    SetPt(&d, at->x - p->origin.x, at->z - p->origin.z);
    SetPt(&v, vel->x, vel->z);
    f32 s2 = v.x * v.x + v.y * v.y;
    if (AbsF(s2) <= __float_epsilon[0]) {
        return;
    }
    f32 dy = at->y - p->origin.y;
    f32 depth = sqrt(r * r - dy * dy);
    const f32 y = v.y;
    f32 speed = sqrt(v.x * v.x + y * y);
    f32 inv = 1.0f / speed;
    MadPt(&q, d, v, depth * inv);
    int gx = NearestCell(Dot2(q.x, q.y, p->dxx, p->dxz));
    int gy = NearestCell(Dot2(q.x, q.y, p->dyx, p->dyz));
    if (gx < 1 || gx >= p->nx - 1 || gy < 1 || gy >= p->ny - 1) {
        return;
    }
    p->cur[gx + gy * p->nx] = -32768;
    f32 dirx = v.y * inv;
    SetVec(&base, p->origin.x + q.x, p->origin.y + 0.25f, p->origin.z + q.y);
    dir.x = dirx;
    dir.y = v.x * inv;
    f32 a = 2.0f < 0.125f * speed ? 2.0f : 0.125f * speed;
    int n = (int)(0.25f * speed) < 10 ? (int)(0.25f * speed) : 10;
    for (int k = 0; k < n; k++) {
        SetVec(&pos, base.x + dir.x * EfxRandomFloat(-0.5f, 0.5f), base.y, base.z + dir.y * EfxRandomFloat(-0.5f, 0.5f));
        SetVec(&w, v.x + dir.x * (4.0f * EfxRandomFloat(-a, a)), (3.0f < (0.1f * speed) ? 3.0f : (0.1f * speed)) + 2.0f * EfxRandomFloat(0.0f, a),
               v.y + dir.y * (4.0f * EfxRandomFloat(-a, a)));
        fn_8028E584(gSplashParticles, &pos, &w);
    }
}

void SplashWheelInPool(WaterPool* p, WaterCar* car, int w) {
    const Vec* wp = &car->wheels[w].pos;
    Vec at;
    MulVec(&at, wp, car->axes);
    at.x = at.x + car->pos.x;
    at.y = at.y + car->pos.y;
    at.z = at.z + car->pos.z;
    if (IsPointInWaterPool(p, &at)) {
        at.y += 0.5f;
        f32 kick = 0.2f + 0.1f * (car->speed * (wp->x > 0.0f ? 1.0f : -1.0f));
        Vec v;
        v.x = car->vel.x + car->axes[0].x * kick;
        v.y = car->vel.y + car->axes[0].y * kick;
        v.z = car->vel.z + car->axes[0].z * kick;
        f32 up = 0.2f + 0.1f * car->speed;
        up = 5.0f < up ? 5.0f : up;
        v.x = v.x + car->axes[1].x * up;
        v.y = v.y + car->axes[1].y * up;
        v.z = v.z + car->axes[1].z * up;
        f32 dir = wp->x > 0.0f ? 1.0f : -1.0f;
        EmitParticleTrail(gSplashParticles, &at, &v, -dir * EfxRandomFloat(0.0f, 3.1415927f));
    }
}

}  // extern "C"

WaterShallow::WaterShallow(const PoolGeom* g, const char* texName) {
    Vec r;
    r.x = g->right.x;
    r.y = 0.0f;
    r.z = g->right.y;
    Vec u;
    u.x = g->up.x;
    u.y = 0.0f;
    u.z = g->up.y;
    corners[0].x = g->origin.x;
    corners[0].y = g->origin.y;
    corners[0].z = g->origin.z;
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
    radius = PSVECDistance((const Vec*)&corners[0], (const Vec*)&center);
    tex = fn_802CAC28(texName, 0);
}

WaterShallow::~WaterShallow(void) { gxForgetTexture(tex); }

extern "C" {

void DrawWaterShallow(WaterShallow* s) {
    BeginTexturedDrawWorld(s->tex);
    if (BeginStripDraw(4)) {
        Vec eye = GetCameraMatrix()->origin;
        Vec* c = s->corners;
        for (int i = 0; i < ARRAY_SIZE(s->corners); i++, c++) {
            Vec d;
            d.x = c->x - eye.x;
            d.y = c->y - eye.y;
            d.z = c->z - eye.z;
            Vec r;
            SetVec(&r, d.x, -d.y, d.z);
            PSVECNormalize(&r, &r);
            f32 m = 0.5f / (f32)sqrt(Sq(1.0f + r.y) + (Sq(r.x) + Sq(r.z)));
            f32 t = 0.5f + r.z * m;
            f32 u = 0.5f + r.x * m;
            fn_802C8E00(c->x, c->y, c->z, u, t, -1, i > 1);
        }
        fn_802C8E48();
    }
    fn_802C8D74();
}

void SplashWheelInShallow(WaterShallow* s, WaterCar* car, int w);

void SplashCarInShallow(WaterShallow* s, const WaterCarEntry* e) {
    f32 r2 = s->radius * s->radius;
    f32 dz = e->car->pos.z - s->center.z;
    f32 dx = e->car->pos.x - s->center.x;
    f32 xx = dx * dx;
    f32 zz = dz * dz;
    if (xx + zz > r2) {
        return;
    }
    for (int w = 0; w < 4; w++) {
        if (!(e->car->wheels[w].flags & 8)) {
            SplashWheelInShallow(s, e->car, w);
        }
    }
}

int IsWaterShallowVisible(WaterShallow* s) {
    f32 far = 22500.0f;
    int vis = 0;
    if (GetSquaredDistanceToCamera(&s->center) < far && IsSphereOnScreen(&s->center, s->radius)) {
        vis = 1;
    }
    return vis;
}

int IsPointInShallowWater(WaterShallow* s, const Vec* at) {
    int in = 0;
    int inside = 0;
    if (InRange(at->x, MinF(s->corners[0].x, s->corners[3].x), MaxF(s->corners[0].x, s->corners[3].x)) &&
        InRange(at->z, MinF(s->corners[0].z, s->corners[3].z), MaxF(s->corners[0].z, s->corners[3].z))) {
        inside = 1;
    }
    if (inside) {
        if (at->y < s->corners[0].y - 0.1f) {
            in = 1;
        }
    }
    return in;
}

void SplashWheelInShallow(WaterShallow* s, WaterCar* car, int w) {
    const Vec* wp = &car->wheels[w].pos;
    Vec at;
    MulVec(&at, wp, car->axes);
    at.x = at.x + car->pos.x;
    at.y = at.y + car->pos.y;
    at.z = at.z + car->pos.z;
    if (IsPointInShallowWater(s, &at)) {
        at.y += 0.5f;
        f32 kick = 0.2f + 0.1f * (car->speed * (wp->x > 0.0f ? 1.0f : -1.0f));
        Vec v;
        v.x = car->vel.x + car->axes[0].x * kick;
        v.y = car->vel.y + car->axes[0].y * kick;
        v.z = car->vel.z + car->axes[0].z * kick;
        f32 up = 0.2f + 0.1f * car->speed;
        up = 5.0f < up ? 5.0f : up;
        v.x = v.x + car->axes[1].x * up;
        v.y = v.y + car->axes[1].y * up;
        v.z = v.z + car->axes[1].z * up;
        f32 dir = wp->x > 0.0f ? 1.0f : -1.0f;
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
