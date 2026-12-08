// trackmod.cpp emits the first (kept) TrackMod/TrackInst vtables: later units (fabric) then get linker-blanked zero
// copies, as in retail (FACTS WEAK-TABLE-FIRST-DEFINITION-WINS).
// Track model handlers (0x801F1C24-0x801F4CD8, "trackmod"): the per-type handlers ("TMH") for
// special track model objects: camera-facing sprites (point, axis and multi-angle facing), the sky
// cone mask, the sun and the lighting colours, rotators, cross-faders, flare sources, scrolling
// textures, the facing test and its per-frame instances. Objects are created by name; their data is
// byte-swapped on load. Names are guesses apart from the strings.
#include "game/common.h"
#include "game/tvtx.h"
#include <revolution/MTX/vec.h>
#include "game/math_types.h"
#include "game/vec3_init.h"
#include "game/plainvec.h"
#include "game/byteswap.h"
#include "game/mathutil.h"
#include "game/camframe34.h"
#include "game/vpos.h"

void* operator new(size_t size, const char* tag);
void* operator new[](size_t size, const char* tag);

typedef Vec3Storage TVec;

struct TFrame {
    PVec x;    // offset 0x0
    PVec y;    // offset 0xC
    PVec z;    // offset 0x18
    PVec pos;  // offset 0x24
};

struct TMtx {
    Mat3 r;   // offset 0x0
    f32 t[3];  // offset 0x24
};

struct TCam {
    u8 pad0[0x18];
    f32 dir[3];  // offset 0x18
    f32 pos[3];  // offset 0x24
};

// A track object instance handed to its handler.
#include "game/tobj.h"

struct TNode {
    TObj* obj;     // offset 0x0
    TNode* left;   // offset 0x4
    TNode* right;  // offset 0x8
};

extern "C" {
TCam* GetCameraMatrix(void);
void fn_802C7730(TFrame* f);
void mrModelDraw(void* model);
void* LoadTextureByName(const char* name, int a);
void gxForgetTexture(void* tex);
}

// Every handler's base (vtable slots 0x8-0x2C).
#include "game/trackmod.h"

#include "game/trackinst.h"
#include "game/clamp01.h"

struct Rot {
    Rot(void);
    s32 id;        // offset 0x0
    struct Position {
        Position(void);
        f32 values[3];
    } pos;         // offset 0x4
    const Mat3* rot;    // offset 0x10
    f32 speed;     // offset 0x14
};

class RotList : public TrackInst {
public:
    RotList(void);
    virtual ~RotList(void);
    virtual void Update(void* ctx);
    void Check(void);

    Rot* rots;  // offset 0x4
    s32 count;  // offset 0x8
};

struct XFade {
    f32 pos[3];    // offset 0x0
    void* model;   // offset 0xC
    f32 scale;     // offset 0x10
    f32 start;     // offset 0x14
    s32 id;        // offset 0x18
};

class XFadeList : public TrackInst {
public:
    void DrawFade(XFade** vis, int i);
public:
    XFadeList(void) { count = 0; }
    virtual void Update(void* ctx);
    virtual void Draw2(void* ctx);
    virtual int Kind(void);

    XFade fades[48];  // offset 0x4
    s32 count;        // offset 0x544
};

struct Scroll {
    void* model;  // offset 0x0
    s32 id;       // offset 0x4
    f32 u;        // offset 0x8
    f32 v;        // offset 0xC
};

class ScrollList : public TrackInst {
public:
    ScrollList(void) { count = 0; }
    virtual int Kind(void);
    virtual void Update(void* ctx);
    virtual void Draw2(void* ctx);

    Scroll scrolls[16];  // offset 0x4
    s32 count;           // offset 0x104
};

class FacingTestInst : public TrackInst {
public:
    FacingTestInst(u8* d, s32 i) {
        data = d;
        id = i;
    }
    virtual void Update(void* ctx);

    u8* data;  // offset 0x4
    s32 id;    // offset 0x8
};

class GenericTMH : public TrackMod {
public:
    virtual ~GenericTMH(void);
    virtual void Draw(TObj* list);
};

class AxisFacingTMH : public TrackMod {
public:
    virtual ~AxisFacingTMH(void);
    virtual void Draw(TObj* list);
    virtual void DrawTree(TNode* tree);
};

class PointFacingTMH : public TrackMod {
public:
    virtual ~PointFacingTMH(void);
    virtual void Draw(TObj* list);
};

class MultiFacingTMH : public TrackMod {
public:
    MultiFacingTMH(void) { tex = LoadTextureByName("turn.tex", 0); }
    virtual ~MultiFacingTMH(void);
    virtual void Draw(TObj* list);
    void DrawFacing(TObj* o);

    void* tex;  // offset 0x4
};

class SkyTMH : public TrackMod {
public:
    SkyTMH(void) {
        obj = 0;
        mtx.r.m[0][0] = 1.0f;
        mtx.r.m[0][1] = 0.0f;
        mtx.r.m[0][2] = 0.0f;
        mtx.r.m[1][0] = 0.0f;
        mtx.r.m[1][1] = 1.0f;
        mtx.r.m[1][2] = 0.0f;
        mtx.r.m[2][0] = 0.0f;
        mtx.r.m[2][1] = 0.0f;
        mtx.r.m[2][2] = 1.0f;
        mtx.t[0] = 0.0f;
        mtx.t[1] = 0.0f;
        mtx.t[2] = 0.0f;
        mode = 1;
    }
    virtual ~SkyTMH(void);
    virtual void Swap(TObj* o);
    virtual void Init(TObj* o);
    virtual void Draw(TObj* list);

    s32 visible;  // offset 0x4
    s32 mode;     // offset 0x8
    TMtx mtx;     // offset 0xC
    TObj* obj;    // offset 0x3C
};

class SunTMH : public TrackMod {
public:
    SunTMH(void) { color = 0; }
    virtual ~SunTMH(void);
    virtual void Swap(TObj* o);
    virtual void Init(TObj* o);
    virtual void Apply(void);
    virtual void Draw(TObj* list);
    void Default(void);

    f32 dir[3];  // offset 0x4
    u32 color;   // offset 0x10
};

class AmbientColorTMH : public TrackMod {
public:
    AmbientColorTMH(void) {
        color = 0;
        set = 0;
    }
    virtual ~AmbientColorTMH(void);
    virtual void Init(TObj* o);
    virtual void Apply(void);
    virtual void Draw(TObj* list);

    u8 set;     // offset 0x4
    u32 color;  // offset 0x8
};

class ShadowColorTMH : public TrackMod {
public:
    ShadowColorTMH(void) {
        color = 0;
        set = 0;
    }
    virtual ~ShadowColorTMH(void);
    virtual void Init(TObj* o);
    virtual void Swap(TObj* o);
    virtual void Apply(void);
    virtual void Draw(TObj* list);

    u8 set;     // offset 0x4
    u32 color;  // offset 0x8
};

class SunIntensityTMH : public TrackMod {
public:
    SunIntensityTMH(void) {
        value = 0.0f;
        set = 0;
    }
    virtual ~SunIntensityTMH(void);
    virtual void Swap(TObj* o);
    virtual void Init(TObj* o);
    virtual void Apply(void);
    virtual void Draw(TObj* list);

    u8 set;    // offset 0x4
    f32 value; // offset 0x8
};

class FogColorTMH : public TrackMod {
public:
    FogColorTMH(void) {
        color = 0;
        set = 0;
    }
    virtual ~FogColorTMH(void);
    virtual void Init(TObj* o);
    virtual void Swap(TObj* o);
    virtual void Apply(void);
    virtual void Draw(TObj* list);

    u8 set;     // offset 0x4
    u32 color;  // offset 0x8
};

// One rotating model (0x18).

class RotatorTMH : public TrackMod {
public:
    virtual ~RotatorTMH(void);
    RotatorTMH(void) { list = 0; }
    virtual void Swap(TObj* o);
    virtual void Draw(TObj* list);
    virtual void Add(void* scene, const TObj* o, s32 id);

    RotList* list;  // offset 0x4
};

class OptTerrainTMH : public TrackMod {
public:
    virtual ~OptTerrainTMH(void);
    virtual void Unk30(void);  // 0x30
    virtual void Swap(TObj* o);
    virtual void Draw(TObj* list);
    virtual void Link(int a, void* b, int c, void* d, int e);
};

// One cross-fading model (0x1C).

struct XFader {
    f32 pos[3];   // offset 0x0
    void* model;  // offset 0xC
    f32 scale;    // offset 0x10
    f32 start;    // offset 0x14
};

class XFaderTMH : public TrackMod {
public:
    XFaderTMH(void) {
        faders = 0;
        list = 0;
    }
    virtual ~XFaderTMH(void);
    virtual void Swap(TObj* o);
    virtual void Init(TObj* o);
    virtual void Draw(TObj* list);
    virtual void Add(void* scene, const TObj* o, s32 id);
    XFadeList* List(void* scene);
    bool HasFaders(void) const { return faders != 0; }

    XFader* faders;   // offset 0x4
    XFadeList* list;  // offset 0x8
};

class FlareSourceTMH : public TrackMod {
public:
    virtual ~FlareSourceTMH(void);
    virtual void Swap(TObj* o);
    virtual void Init(TObj* o);
    virtual void Draw(TObj* list);
};

class WaterTMH : public TrackMod {
public:
    virtual ~WaterTMH(void);
    virtual void Swap(TObj* o);
    virtual void Draw(TObj* list);
};

class ScrollingTMH : public TrackMod {
public:
    ScrollingTMH(void) { list = 0; }
    virtual ~ScrollingTMH(void);
    virtual void Draw(TObj* list);
    virtual void Add(void* scene, const TObj* o, s32 id);

    ScrollList* list;  // offset 0x4
};

class PinkTriangleTMH : public TrackMod {
public:
    virtual ~PinkTriangleTMH(void);
    virtual void Draw(TObj* list);
};

class FacingTestTMH : public TrackMod {
public:
    virtual ~FacingTestTMH(void);
    virtual void Draw(TObj* list);
    virtual void Add(void* scene, const TObj* o, s32 id);
};

// One scrolling-texture model (0x10).


ModuleTag lbl_8055EBF8;
u32 lbl_8055EC00 = ARGB(0xFF, 0xFF, 0, 0);
extern const f32 kTrackMinSunElevation = DegToRad(45.0f);  // lowest sun elevation

void Mat3RotY(Mat3* m, f32 a);
void Mat3Mul(Mat3* out, const Mat3* a, const Mat3* b);
f32 Dot(f32 a0, f32 b0, f32 a1, f32 b1, f32 a2, f32 b2);

extern "C" {
void SubtractVec3(TVec* out, const f32* a, const f32* b);
void CopyMatrix34(TMtx* m, TCam* c);
u32 PackRgba(int r, int g, int b, int a);
void CopyVec3(f32* dst, const f32* src);
void TransformPointByMtx(void* vtx, const PlainRVec3& p, TMtx* m);
void BeginTexturedDrawWorld(void* tex);
void fn_802C8DB8(void* vtx, int n, u16* idx, int ni);
void EndTexturedDraw(void);
double atan2(double y, double x);
double atan(double x);
double cos(double x);
double sin(double x);
double sqrt(double x);
double fmod(double x, double y);
f32 GetViewFov(int view);
void DrawModelMasked(void* model, void* mtx, s32 a, u32 mask);
void SetRenderLightColor(u32 color);
void DebugPrint(const char* fmt, ...);
void GamePanic(const char* fmt, ...);
s32* GetWeatherDef(void);
void SetSunColor(u32 color);
void SetRenderLightDirection(TVec* dir);
void SetSunFlareDirection(f32* dir);
void SetRenderAmbientColor(u32 color);
void SetShadowColor(u32 color);
void SetSunFlareIntensity(f32 v);
void SetFogColor(u32 color);
f32 GetWorldTime(void);
void DrawWholeModel(void* model, TMtx* m);
void AddMListObject(void* scene, TrackInst* inst);
void SetMListPieceVisible(void* a, int b, int c);
f32 GetDistanceToCamera(const void* p);
void SetDrawAlpha(f32 a);
void ResetTevAlpha(void);
void GetModelBox(void* model, f32* bounds);
ValueNode* FindTrackEffectNode(void* data);
void UpdateMatrixSlot(void* ctx, s32 id, TMtx* m);
int IsMListPieceVisible(void* ctx, s32 id);
void HideMListPiece(void* ctx, s32 id);
void* fn_802C7A3C(f32 u, f32 v, f32 w);
extern u16 lbl_802F9B20[6];
}




static inline void NegInto(PVec* o, const f32* v, f32 k) {
    o->x = v[0] * k;
    o->y = v[1] * k;
    o->z = v[2] * k;
}

extern "C" {
u8* fn_801F1CE8(TObj* o);
int IsFaceFacingCamera(const PlainValMatrix* d);
void DrawTrackModelTree(TNode* n);
void CopyTrackVertex(void* dst, const void* src);
void CopyVector3Components(f32* dst, const PlainRVec3& src);
f32 TrackAtan2(f32 y, f32 x);
void NormalizeVec3(TVec* v);
void fn_801F3E60(void);

// Billboard frame facing the camera, upright.
void CalculateBillboardFrame(TFrame* f) {
    TCam* cam = GetCameraMatrix();
    f->y.x = 0.0f;
    f->y.y = 1.0f;
    f->y.z = 0.0f;
    NegInto(&f->z, cam->dir, -1.0f);
    PSVECCrossProduct((const Vec*)&f->y, (const Vec*)&f->z, (Vec*)&f->x);
    if (PSVECDotProduct((const Vec*)&f->x, (const Vec*)&f->x) > 0.0001f) {
        PSVECNormalize((const Vec*)&f->x, (Vec*)&f->x);
    } else {
        f->x.x = 1.0f;
        f->x.y = 0.0f;
        f->x.z = 0.0f;
    }
    PSVECCrossProduct((const Vec*)&f->z, (const Vec*)&f->x, (Vec*)&f->y);
}

u8* fn_801F1CE8(TObj* o) { return (u8*)&o->d2C; }

// Whether the data's normal faces away from the camera.
int IsFaceFacingCamera(const PlainValMatrix* d) {
    PVec v;
    TCam* cam = GetCameraMatrix();
    f32 x = d->origin.x;
    f32 y = d->origin.y;
    f32 z = d->origin.z;
    v.x = x - cam->pos[0];
    v.y = y - cam->pos[1];
    v.z = z - cam->pos[2];
    return PSVECDotProduct(&v, &d->basis.z) < 0.0f;
}

TrackMod* CreateGenericTrackModifier(void) { return new ("Generic") GenericTMH; }

TrackMod* CreatePointFacingHandler(void) { return new ("PointFacing") PointFacingTMH; }

TrackMod* CreateAxisFacingTrackModifier(void) { return new ("AxisFacing") AxisFacingTMH; }

TrackMod* CreateSkyTrackModifier(void) { return new ("Sky") SkyTMH; }

TrackMod* CreateSunTMH(void) { return new ("Sun") SunTMH; }

TrackMod* CreateAmbientColorModifier(void) { return new ("AmbientColor") AmbientColorTMH; }

TrackMod* CreateShadowColorTrackModifier(void) { return new ("ShadowColor") ShadowColorTMH; }

TrackMod* CreateSunIntensityHandler(void) { return new ("SunIntensity") SunIntensityTMH; }

TrackMod* CreateFogColorHandler(void) { return new ("FogColor") FogColorTMH; }

TrackMod* CreateRotatorTrackModifier(void) { return new ("Rotator") RotatorTMH; }

TrackMod* CreateMultiFacingTrackModifier(void) { return new ("MultiFacing") MultiFacingTMH; }

TrackMod* CreateOptTerrain(void) { return new ("OptTerrain") OptTerrainTMH; }

TrackMod* CreateXfaderTrackModifier(void) { return new ("XFader") XFaderTMH; }

TrackMod* CreateFlareSource(void) { return new ("FlareSource") FlareSourceTMH; }

TrackMod* CreateWaterTrackModifier(void) { return new ("Water") WaterTMH; }

TrackMod* CreatePinkTriangleManager(void) { return new ("PinkTriangle") PinkTriangleTMH; }

TrackMod* CreateFacingTestTrackModifier(void) { return new ("FacingTest") FacingTestTMH; }

TrackMod* CreateScrollingTrackModifier(void) { return new ("Scrolling") ScrollingTMH; }
}

FacingTestTMH::~FacingTestTMH(void) {}

PinkTriangleTMH::~PinkTriangleTMH(void) {}

WaterTMH::~WaterTMH(void) {}

FlareSourceTMH::~FlareSourceTMH(void) {}

OptTerrainTMH::~OptTerrainTMH(void) {}

RotatorTMH::~RotatorTMH(void) {}

PointFacingTMH::~PointFacingTMH(void) {}

AxisFacingTMH::~AxisFacingTMH(void) {}

GenericTMH::~GenericTMH(void) {}

void GenericTMH::Draw(TObj* list) {
    for (; list; list = list->next) {
        mrModelDraw(list->model);
    }
}

void AxisFacingTMH::DrawTree(TNode* tree) {
    TFrame f;
    CalculateBillboardFrame(&f);
    fn_802C7730(&f);
    if (tree) {
        DrawTrackModelTree(tree->left);
        mrModelDraw(tree->obj->model);
        DrawTrackModelTree(tree->right);
    }
}

extern "C" inline void DrawTrackModelTree(TNode* n) {
    if (n) {
        DrawTrackModelTree(n->left);
        mrModelDraw(n->obj->model);
        DrawTrackModelTree(n->right);
    }
}

void AxisFacingTMH::Draw(TObj* list) {
    TFrame f;
    CalculateBillboardFrame(&f);
    fn_802C7730(&f);
    for (; list; list = list->next) {
        mrModelDraw(list->model);
    }
}

void PointFacingTMH::Draw(TObj* list) {
    TFrame f;
    CalculateBillboardFrame(&f);
    fn_802C7730(&f);
    for (; list; list = list->next) {
        mrModelDraw(list->model);
    }
}

MultiFacingTMH::~MultiFacingTMH(void) { gxForgetTexture(tex); }



// Which of the 32 facings of the billboard atlas looks at the camera.
static inline int FaceSeg(TObj* o, f32*& pos, TCam* cam) {
    TVec dir;
    int seg;
    pos = o->pos;
    SubtractVec3(&dir, pos, cam->pos);
    NormalizeVec3(&dir);
    seg = (int)(32.0f * (-TrackAtan2(dir.x, dir.z) / 6.2831855f));
    if (seg < 0) {
        seg += 32;
    }
    return seg;
}

// One facing sprite (inline member, name unproven). Its corner and base vectors are VPos temporaries passed by
// reference; as the loop body of an inline, their slots ascend in construction order as in retail.
inline void MultiFacingTMH::DrawFacing(TObj* o) {
    TCam* cam = GetCameraMatrix();
    TVtx base;
    TMtx m;
    TVtx v[4];
    int seg;
    f32 u0;
    f32 u1;
    f32 v0;
    f32 v1;
    f32* pos;
    seg = FaceSeg(o, pos, cam);
    u0 = 0.125f * (seg % 8);
    v0 = 0.25f * (seg / 8);
    u1 = 0.125f + u0;
    v1 = 0.25f + v0;
    CopyVector3Components(&base.pos.x, VPos(0.0f, 0.0f, 0.0f));
    base.u = u0;
    base.v = v0;
    base.color = PackRgba(0xFF, 0xFF, 0xFF, 0xFF);
    CopyTrackVertex(&v[0], &base);
    CopyTrackVertex(&v[1], &base);
    CopyTrackVertex(&v[2], &base);
    CopyTrackVertex(&v[3], &base);
    u16 idx[6] = {0, 1, 2, 2, 1, 3};
    v[3].u = u1;
    v[1].u = u1;
    v[3].v = v1;
    v[2].v = v1;
    CopyMatrix34(&m, cam);
    CopyVec3(m.t, pos);
    TransformPointByMtx(&v[0], VPos(-0.5f, 1.0f, 0.0f), &m);
    TransformPointByMtx(&v[1], VPos(0.5f, 1.0f, 0.0f), &m);
    TransformPointByMtx(&v[2], VPos(-0.5f, -1.0f, 0.0f), &m);
    TransformPointByMtx(&v[3], VPos(0.5f, -1.0f, 0.0f), &m);
    BeginTexturedDrawWorld(tex);
    fn_802C8DB8(v, 4, idx, 6);
    EndTexturedDraw();
}

void MultiFacingTMH::Draw(TObj* list) {
    for (; list; list = list->next) {
        DrawFacing(list);
    }
}

extern "C" {
void CopyTrackVertex(void* dst, const void* src) { *(TVtx*)dst = *(const TVtx*)src; }

void CopyVector3Components(f32* dst, const PlainRVec3& src) {
    dst[0] = src.x;
    dst[1] = src.y;
    dst[2] = src.z;
}

f32 TrackAtan2(f32 y, f32 x) { return atan2(y, x); }

void NormalizeVec3(TVec* v) { PSVECNormalize((const Vec*)v, (Vec*)v); }
}

SkyTMH::~SkyTMH(void) { obj = 0; }

void SkyTMH::Swap(TObj* o) {
    u32* words = (u32*)&o->d2C;
    for (int i = 0; i < 128; i++) {
        SwapWordB((u8*)&words[i]);
    }
}

void SkyTMH::Init(TObj* o) { obj = o; }

void SkyTMH::Draw(TObj* list) {
    TCam* cam;
    f32* c;
    f32* cone;
    f32 d;
    visible = 0;
    if (obj && mode) {
        cam = GetCameraMatrix();
        u32 mask;
        mtx.t[0] = cam->pos[0];
        mtx.t[1] = cam->pos[1];
        mtx.t[2] = cam->pos[2];
        cone = (f32*)&obj->d2C;
        if (mode == 1) {
            f32 half;
            u32 i;
            mask = 1;
            half = 0.5f * (1.25f * GetViewFov(-1));
            c = cone;
            for (i = 0; i < 32; i++, cone += 4, c += 4) {
                d = PSVECDotProduct((const Vec*)cam->dir, (const Vec*)cone);
                if (d > (f32)cos(half + c[3])) {
                    mask |= 1 << i;
                    visible++;
                }
            }
        } else {
            visible = 32;
            mask = -1;
        }
        DrawModelMasked(obj->model, &mtx, -1, mask);
    }
}

void SunTMH::Swap(TObj* o) {
    u8* d = fn_801F1CE8(o);
    SwapWordB(d);
    SwapWordB(d + 4);
    SwapWordB(d + 8);
    SwapWordB(d + 12);
}

SunTMH::~SunTMH(void) { SetRenderLightColor(-1); }

void SunTMH::Init(TObj* o) {
    u8* d = fn_801F1CE8(o);
    color = *(u32*)d;
    dir[0] = ((f32*)d)[1];
    dir[1] = ((f32*)d)[2];
    dir[2] = ((f32*)d)[3];
}


inline void SunTMH::Apply(void) {
    PVec d;
    f32 ny;
    f32 h;
    Default();
    if (*GetWeatherDef() == 1) {
        color = 0x75889B;
        dir[0] = 0.0f;
        dir[1] = 100.0f;
        dir[2] = 30.0f;
    }
    SetRenderLightColor(color);
    SetSunColor(color);
    NegInto(&d, dir, -1.0f);
    PSVECNormalize((const Vec*)&d, (Vec*)&d);
    h = sqrt(Sq(d.x) + Sq(d.z));
    f32 yy = d.y;
    ny = -yy;
    if ((f32)atan(ny / h) < kTrackMinSunElevation) {
        DebugPrint("trackmod: bad sun direction (%.0f < %.0f degrees); adjusting", 180.0f * (f32)atan(ny / h) / 3.1415927f,
                    180.0f * kTrackMinSunElevation / 3.1415927f);
        d.x *= (f32)cos(kTrackMinSunElevation) / h;
        d.y = -(f32)sin(kTrackMinSunElevation);
        d.z *= (f32)cos(kTrackMinSunElevation) / h;
    }
    ny = -d.y;
    DebugPrint("suntmh: sun envmap coords are %.3f %.3f", 0.5f + (1.0f / 3.46f) * -d.x / (1.0f + ny),
                0.5f + (1.0f / 3.46f) * -d.z / (1.0f + ny));
    SetRenderLightDirection((TVec*)&d);
}

/* Helper name unproven */
inline void SunTMH::Default(void) {
    if (color == 0) {
        color = 0xFDFEE7;
        dir[0] = 0.0f;
        dir[1] = 250.0f;
        dir[2] = -150.0f;
        DebugPrint("trackmod: track has no sun, making one up.");
    }
}

inline void SunTMH::Draw(TObj* list) { SetSunFlareDirection(dir); }

inline AmbientColorTMH::~AmbientColorTMH(void) {}

inline void AmbientColorTMH::Init(TObj* o) {
    u8* d = fn_801F1CE8(o);
    color = *(u32*)d;
    set = 1;
}

inline void AmbientColorTMH::Apply(void) {
    if (*GetWeatherDef() == 1) {
        SetRenderAmbientColor(0xFF646464);
    } else {
        SetRenderAmbientColor(0xFF909090);
    }
}

inline void AmbientColorTMH::Draw(TObj* list) { GamePanic("AmbientColorTMH: shouldn't draw!"); }

inline ShadowColorTMH::~ShadowColorTMH(void) {}

inline void ShadowColorTMH::Init(TObj* o) {
    u8* d = fn_801F1CE8(o);
    color = *(u32*)d;
    set = 1;
}

inline void ShadowColorTMH::Swap(TObj* o) {
    u8* d = fn_801F1CE8(o);
    SwapWordB(d);
    SwapWordB(d + 4);
    SwapWordB(d + 8);
    SwapWordB(d + 12);
}

inline void ShadowColorTMH::Apply(void) {
    if (set) {
        SetShadowColor(color);
    } else {
        SetShadowColor(0x80000000);
    }
}

inline void ShadowColorTMH::Draw(TObj* list) { GamePanic("ShadowColorTMH: shouldn't draw!"); }

inline SunIntensityTMH::~SunIntensityTMH(void) {}

inline void SunIntensityTMH::Swap(TObj* o) {
    u8* d = fn_801F1CE8(o);
    SwapWordB(d);
    SwapWordB(d + 4);
    SwapWordB(d + 8);
    SwapWordB(d + 12);
}

inline void SunIntensityTMH::Init(TObj* o) {
    u8* d = fn_801F1CE8(o);
    value = (u8)*(u32*)d / 255.0f;
    set = 1;
}

inline void SunIntensityTMH::Apply(void) {
    if (set) {
        SetSunFlareIntensity(value);
    } else {
        SetSunFlareIntensity(1.0f);
    }
}

inline void SunIntensityTMH::Draw(TObj* list) { GamePanic("SunIntensityTMH: shouldn't draw!"); }

inline FogColorTMH::~FogColorTMH(void) {}

inline void FogColorTMH::Init(TObj* o) {
    u8* d = fn_801F1CE8(o);
    color = *(u32*)d;
    set = 1;
}

inline void FogColorTMH::Swap(TObj* o) {
    u8* d = fn_801F1CE8(o);
    SwapWordB(d);
    SwapWordB(d + 4);
    SwapWordB(d + 8);
    SwapWordB(d + 12);
}

inline void FogColorTMH::Apply(void) {
    if (set) {
        SetFogColor(color);
    } else {
        SetFogColor(0xC9C9EB);
    }
}

inline void FogColorTMH::Draw(TObj* list) { GamePanic("FogColorTMH: shouldn't draw!"); }

inline void RotatorTMH::Swap(TObj* o) {
    u8* p = (u8*)o + 0x18;
    int i;
    for (i = 0; i < 3; i++, p += 12) {
        SwapWordB(p);
        SwapWordB(p + 4);
        SwapWordB(p + 8);
    }
    SwapWordB((u8*)&o->slot);
}

inline void RotatorTMH::Draw(TObj* list) {
    for (; list; list = list->next) {
        f32 a = list->d30 * GetWorldTime();
        CamFrame34 m;
        Mat3RotY((Mat3*)&m.rot, a);
        Mat3Mul((Mat3*)&m.rot, (Mat3*)&m.rot, &list->rot);
        CopyVec3(&m.pos.x, list->pos);
        DrawWholeModel(list->model, (TMtx*)&m);
    }
}


inline void RotatorTMH::Add(void* scene, const TObj* o, s32 id) {
    RotList* l;
    f32 speed;
    s32 rid;
    Rot* r;
    if (!list) {
        RotList* nl = new ("mlro") RotList;
        list = nl;
        AddMListObject(scene, nl);
    }
    l = list;
    speed = o->d30;
    rid = o->d2C;
    l->Check();
    r = &l->rots[l->count];
    r->id = rid;
    r->pos.values[0] = o->pos[0];
    r->pos.values[1] = o->pos[1];
    r->pos.values[2] = o->pos[2];
    r->rot = &o->rot;
    r->speed = speed;
    l->count++;
}

inline Rot::Position::Position(void) {}
inline Rot::Rot(void) {}

inline void OptTerrainTMH::Unk30(void) {}

inline void OptTerrainTMH::Swap(TObj* o) {
    u8* p = (u8*)&o->d2C;
    SwapWordB(p);
    o->d2C = 1 << (o->d2C - 1);
}

inline void OptTerrainTMH::Draw(TObj* list) {}

inline void OptTerrainTMH::Link(int a, void* b, int c, void* d, int e) {
    SetMListPieceVisible(b, c, 0);
    SetMListPieceVisible(d, e, 0);
}

// The release build compiles this destructor's debug report out, as in JSystem's JSUInputStream::~JSUInputStream
// (`if (!isGood()) OS_REPORT(...)`, tp): the inline test that is left is what keeps the destructor's own vtable store.
// Accessor name and the reported condition are unproven.
inline XFaderTMH::~XFaderTMH(void) {
    if (!HasFaders()) {
        // OS_REPORT(...): compiled out in the release build
    }
}

inline void XFaderTMH::Swap(TObj* o) {
    u8* p = (u8*)&o->d2C;
    for (int i = 0; i < 2; i++) {
        SwapWordB(p + i * 4);
    }
}

inline void XFaderTMH::Init(TObj* o) {}

inline void XFaderTMH::Draw(TObj* list) {
    for (; list; list = list->next) {
        s32 i = list->slot;
        if (i >= 0 && i < 48) {
            XFader* f = &faders[i];
            f32 d = GetDistanceToCamera(f);
            if (d > f->start) {
                SetDrawAlpha(Clamp01(f->scale * (d - f->start)));
                mrModelDraw(f->model);
                ResetTevAlpha();
            }
        }
    }
}

static inline f32 MidOf(f32 lo, f32 hi, f32 s) {
    f32 d = hi - lo;
    return lo + d * s;
}

inline void XFaderTMH::Add(void* scene, const TObj* o, s32 id) {
    XFadeList* l;
    XFade* f;
    f32 b[6];
    l = List(scene);
    if (l->count >= 48) {
        GamePanic("trackmod: exceeded xfader limit!");
    }
    f = &l->fades[l->count];
    GetModelBox(o->model, b);
    f->pos[0] = o->pos[0] + MidOf(b[0], b[1], 0.5f);
    f->pos[1] = o->pos[1] + MidOf(b[2], b[3], 0.5f);
    f->pos[2] = o->pos[2] + MidOf(b[4], b[5], 0.5f);
    f->model = o->model;
    f->scale = 1.0f / (*(const f32*)&o->d2C - o->d30);
    f->start = o->d30;
    l->fades[l->count].id = id;
    l->count++;
}

/* Helper name unproven */
inline XFadeList* XFaderTMH::List(void* scene) {
    if (!list) {
        XFadeList* nl = new ("xfaderMLO") XFadeList;
        list = nl;
        AddMListObject(scene, nl);
    }
    return list;
}

inline void FlareSourceTMH::Swap(TObj* o) {
    u8* p = (u8*)&o->d2C;
    for (int i = 0; i < 5; i++) {
        SwapWordB(p + i * 4);
    }
}

inline void FlareSourceTMH::Init(TObj* o) { GamePanic("trackmod: local flare sources not support"); }

inline void FlareSourceTMH::Draw(TObj* list) {}

inline void WaterTMH::Swap(TObj* o) {
    u8* p;
    int i;
    GamePanic("Water objects not currently supported");
    p = (u8*)&o->d2C;
    for (i = 0; i < 3; i++, p += 12) {
        SwapWordB(p);
        SwapWordB(p + 4);
        SwapWordB(p + 8);
    }
}

inline void WaterTMH::Draw(TObj* list) {}

inline ScrollingTMH::~ScrollingTMH(void) {}

inline void ScrollingTMH::Draw(TObj* list) {}

inline void ScrollingTMH::Add(void* scene, const TObj* o, s32 id) {
    ScrollList* l;
    Scroll* s;
    ValueNode* vn;
    u8* data = (u8*)&o->d2C;
    if (!list) {
        ScrollList* nl = new ("ScrollingMLO") ScrollList;
        list = nl;
        AddMListObject(scene, nl);
    }
    l = list;
    s = &l->scrolls[l->count];
    s->model = o->model;
    s->id = id;
    s->u = 0.0f;
    s->v = 0.0f;
    vn = FindTrackEffectNode(data);
    if (vn) {
        s->u = vn->GetReal("u_speed");
        s->v = vn->GetReal("v_speed");
    }
    l->count++;
}

inline void PinkTriangleTMH::Draw(TObj* list) {}

inline void FacingTestTMH::Draw(TObj* list) {
    for (; list; list = list->next) {
        void* model = list->model;
        if (IsFaceFacingCamera((const PlainValMatrix*)&list->d2C)) {
            mrModelDraw(model);
        }
    }
}

inline void FacingTestTMH::Add(void* scene, const TObj* o, s32 id) {
    u8* data = (u8*)&o->d2C;
    AddMListObject(scene, new ("mlfto") FacingTestInst(data, id));
}

inline RotList::~RotList(void) { delete[] rots; }

static inline void Mat3MulD(Mat3* out, const Mat3* l, const Mat3* r) {
    if (out == l || out == r) {
        f32 m00 = Dot(r->m[0][0], l->m[0][0], r->m[1][0], l->m[0][1], r->m[2][0], l->m[0][2]);
        f32 m10 = Dot(r->m[0][0], l->m[1][0], r->m[1][0], l->m[1][1], r->m[2][0], l->m[1][2]);
        f32 m20 = Dot(r->m[0][0], l->m[2][0], r->m[1][0], l->m[2][1], r->m[2][0], l->m[2][2]);
        f32 m01 = Dot(r->m[0][1], l->m[0][0], r->m[1][1], l->m[0][1], r->m[2][1], l->m[0][2]);
        f32 m11 = Dot(r->m[0][1], l->m[1][0], r->m[1][1], l->m[1][1], r->m[2][1], l->m[1][2]);
        f32 m21 = Dot(r->m[0][1], l->m[2][0], r->m[1][1], l->m[2][1], r->m[2][1], l->m[2][2]);
        f32 m02 = Dot(r->m[0][2], l->m[0][0], r->m[1][2], l->m[0][1], r->m[2][2], l->m[0][2]);
        f32 m12 = Dot(r->m[0][2], l->m[1][0], r->m[1][2], l->m[1][1], r->m[2][2], l->m[1][2]);
        f32 m22 = Dot(r->m[0][2], l->m[2][0], r->m[1][2], l->m[2][1], r->m[2][2], l->m[2][2]);
        out->m[0][0] = m00;
        out->m[1][0] = m10;
        out->m[2][0] = m20;
        out->m[0][1] = m01;
        out->m[1][1] = m11;
        out->m[2][1] = m21;
        out->m[0][2] = m02;
        out->m[1][2] = m12;
        out->m[2][2] = m22;
    } else {
        out->m[0][0] = Dot(r->m[0][0], l->m[0][0], r->m[1][0], l->m[0][1], r->m[2][0], l->m[0][2]);
        out->m[1][0] = Dot(r->m[0][0], l->m[1][0], r->m[1][0], l->m[1][1], r->m[2][0], l->m[1][2]);
        out->m[2][0] = Dot(r->m[0][0], l->m[2][0], r->m[1][0], l->m[2][1], r->m[2][0], l->m[2][2]);
        out->m[0][1] = Dot(r->m[0][1], l->m[0][0], r->m[1][1], l->m[0][1], r->m[2][1], l->m[0][2]);
        out->m[1][1] = Dot(r->m[0][1], l->m[1][0], r->m[1][1], l->m[1][1], r->m[2][1], l->m[1][2]);
        out->m[2][1] = Dot(r->m[0][1], l->m[2][0], r->m[1][1], l->m[2][1], r->m[2][1], l->m[2][2]);
        out->m[0][2] = Dot(r->m[0][2], l->m[0][0], r->m[1][2], l->m[0][1], r->m[2][2], l->m[0][2]);
        out->m[1][2] = Dot(r->m[0][2], l->m[1][0], r->m[1][2], l->m[1][1], r->m[2][2], l->m[1][2]);
        out->m[2][2] = Dot(r->m[0][2], l->m[2][0], r->m[1][2], l->m[2][1], r->m[2][2], l->m[2][2]);
    }
}

inline void RotList::Update(void* ctx) {
    for (int i = 0; i < count; i++) {
        Rot* r = &rots[i];
        TMtx m;
        f32 c;
        f32 s;
        f32 a = r->speed * GetWorldTime();
        c = cos(a);
        s = sin(a);
        m.r.m[0][0] = c;
        m.r.m[0][1] = 0.0f;
        m.r.m[0][2] = -s;
        m.r.m[1][0] = 0.0f;
        m.r.m[1][1] = 1.0f;
        m.r.m[1][2] = 0.0f;
        m.r.m[2][0] = s;
        m.r.m[2][1] = 0.0f;
        m.r.m[2][2] = c;
        Mat3MulD(&m.r, &m.r, r->rot);
        f32* pos = m.t;
        pos[0] = r->pos.values[0];
        pos[1] = r->pos.values[1];
        pos[2] = r->pos.values[2];
        UpdateMatrixSlot(ctx, r->id, &m);
    }
}
inline void XFadeList::Update(void* ctx) {}

inline void XFadeList::DrawFade(XFade** vis, int i) {
    XFade* f = vis[i];
    f32 d = GetDistanceToCamera(f);
    if (d > f->start) {
        SetDrawAlpha(Clamp01(f->scale * (d - f->start)));
        mrModelDraw(f->model);
        ResetTevAlpha();
    }
}

inline void XFadeList::Draw2(void* ctx) {
    XFade* vis[48];
    int n = 0;
    int i;
    for (i = 0; i < count; i++) {
        if (IsMListPieceVisible(ctx, fades[i].id)) {
            vis[n++] = &fades[i];
        }
    }
    for (i = 0; i < n; i++) {
        DrawFade(vis, i);
    }
}

inline int XFadeList::Kind(void) { return 4; }

inline int ScrollList::Kind(void) { return 3; }

inline void ScrollList::Update(void* ctx) {}

inline void ScrollList::Draw2(void* ctx) {
    f32 uv[2];
    f32 m[4][3];
    f32 t = GetWorldTime();
    m[0][0] = 1.0f;
    m[0][1] = 0.0f;
    m[0][2] = 0.0f;
    m[1][0] = 0.0f;
    m[1][1] = 1.0f;
    m[1][2] = 0.0f;
    m[2][0] = 0.0f;
    m[2][1] = 0.0f;
    m[2][2] = 1.0f;
    m[3][0] = 0.0f;
    m[3][1] = 0.0f;
    m[3][2] = 0.0f;
    for (int i = 0; i < count; i++) {
        if (IsMListPieceVisible(ctx, scrolls[i].id)) {
            f32 v = scrolls[i].v;
            f32 u = scrolls[i].u;
            uv[1] = v * t;
            uv[0] = u * t;
            f32 fv = fmod(uv[1], 1.0);
            DrawModelMasked(scrolls[i].model, (f32*)m, (s32)fn_802C7A3C(fmod(uv[0], 1.0), fv, 100000.0f), -1);
        }
    }
}

inline void FacingTestInst::Update(void* ctx) {
    if (IsMListPieceVisible(ctx, id) && !IsFaceFacingCamera((const PlainValMatrix*)data)) {
        HideMListPiece(ctx, id);
    }
}




static inline Rot* AllocateRotatorTable(const char* tag = "rotator tab") {
    return new (tag) Rot[16];
}

inline RotList::RotList(void) {
    rots = AllocateRotatorTable();
    count = 0;
}

/* Helper name unproven */
static inline void ReportRotatorLimit(const char* message = "trackmod: exceeded rotator limit") {
    GamePanic(message);
}

inline void RotList::Check(void) {
    if (count >= 16) {
        ReportRotatorLimit();
    }
}
