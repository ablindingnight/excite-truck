// Car models (0x801EC1D4-0x801EEFC8, carmodel.cpp): the drawable car bound to a racer's physics state -
// LOD models from "<car>.car/lod.val" (with mirror/shadow LODs and per-LOD wheel/rider flags), bone
// surfaces, the xray efx mesh, the four wheels and the cockpit gauges (speedometer, tachometer, oil,
// water, fuel, volt needles and the speedo slider). Car 0 draws every car each pass, the player's own
// car last. Names are guesses apart from the strings.
// DrawCarModels draws all eight.
// Talks to: animobj (base), wheelmod, drivmod, model, mrender, world, stuntpart.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/sunelev.h"
#include "game/halfblack.h"
#include "game/xraysusp.h"
#include "game/cardrawwheel.h"
#include "game/modelinfo.h"
#include "game/carmodel.h"
#include "game/racer.h"
#include "game/animobj.h"
#include "game/vecmatrix.h"
#include "game/racesetup.h"
#include "game/gamedb.h"
#include "game/units.h"
#include <revolution/MTX/mtxtypes.h>  // Vec
#include "game/strcopy.h"
#include <math.h>

extern "C" {
int sscanf(const char* s, const char* fmt, ...);
char* strchr(const char* s, int c);
f32 PSVECDotProduct(const void* a, const void* b);
f32 PSVECMag(const void* v);
}

void* operator new(size_t size, const char* tag);

#include "game/animslot.h"
#include "game/mathutil.h"

struct BoneFrame {
    VecMatrix frame;  // offset 0x0
    u32 mask;     // offset 0x30
};

// The racer's physics/animation state the model is bound to: the same 0xFA8 buffer as carbody.h's CarDrawState
// (CarBody::FillDrawState fills it). Distinct name for now; merge the two layouts later.
struct CarDrawState;
struct CarDrawView {
    VecMatrix frame;              // offset 0x0
    u8 pad30[4];
    f32 rpm;                  // offset 0x34
    f32 x38;                  // offset 0x38
    f32 wheelTurn;            // offset 0x3C
    f32 x40;                  // offset 0x40
    f32 x44;                  // offset 0x44
    u8 pad48[4];
    f32 speed;                // offset 0x4C
    u8 pad50[0x1E];
    u16 flags6E;              // offset 0x6E
    u8 pad70[0xC];
    CarDrawWheel wheels[4];     // offset 0x7C
    f32 x22C;                 // offset 0x22C
    u8 pad230[0x5C];
    f32 x28C;                 // offset 0x28C
    u8 pad290[0xC];
    u32 groupMask;            // offset 0x29C
    f32 waterTemp;            // offset 0x2A0
    u8 pad2A4[8];
    f32 oilTemp;              // offset 0x2AC
    f32 oilPressure;          // offset 0x2B0
    u8 pad2B4[4];
    f32 fuel;                 // offset 0x2B8
    u8 pad2BC[4];
    u32 flags2C0;             // offset 0x2C0
    u8 pad2C4[8];
    f32 alpha;                // offset 0x2CC
    f32 scale;                // offset 0x2D0
    f32 x2D4;                 // offset 0x2D4
    u8 pad2D8[8];
    Vec bones[162];           // offset 0x2E0
    s32 numBoneFrames;        // offset 0xA78
    BoneFrame boneFrames[18]; // offset 0xA7C
    Vec effect[32];           // offset 0xE24
    u8 padFA4[4];
    s32 carIndex;             // offset 0xFA8
};


// The racer description the model is built for.
#include "game/carres.h"
#include "game/strcat.h"
#include "game/vecmul.h"
#include "game/eventtype.h"

struct Joint;

// The car lighting colours (two packed colours and an alpha). Name unproven.
struct CarTint {
    u32 c0;     // offset 0x0
    u32 c1;     // offset 0x4
    f32 alpha;  // offset 0x8
};

struct BoneArg {
    s32 a;
    s32 b;
};

extern "C" {
Joint* CreateJoint(s32 model, const char* name, s32 a);
int ModelHasJoint(s32 model, const char* name);
void FreeJoint(Joint* bone);
void DrawJointModel(Joint* bone, const VecMatrix* f);
void SetJointRotationZ(Joint* bone, f32 angle);
s32 fn_801E7E2C(void);
s32 GetViewCar(s32 a);
f32 GetViewFov(s32 a);
f32 GetViewAspectScale(s32 a);
int fn_801E8954(s32 a);
int fn_801E897C(s32 a);
int fn_801E89A4(s32 a);
int fn_801E89C8(s32 a);
int GetGroundAt(void* a, Vec* p, Vec* n, s32* c);
void InitializeCarInfo(s32 index, int a, CarDef* d);
void SetCarDrawState(int idx, CarDrawState* draw);  // carinfo.cpp
void DrawXraySusp(XraySusp* p, CarDrawView* c, void** wheels);
void* CreateWheelMod(const char* cls, s32 index, int i);
void DeleteWheelMod(void* w);
void PoseWheelFromState(void* w, CarDrawWheel* s, const VecMatrix* f, f32 scale);
void DrawSpinningWheel(void* w, f32 spin, int mine);
void UpdateWheelSpin(void* w, f32 spin);
void DrawWheelShadowLod(void* w, f32 a, f32 b);
f32 GetTireRadius(void* w);
void* CreateDriverModel(const char* name, s32 model, s32 inst);
void FreeDriverModel(void* p);
void DrawDriverModel(void* p, CarDrawView* c, int a);
void* GetCarLayout(const char* name);
void DecrementLayoutReference(void* p);
void RegisterShadowCaster(CarModel* m);
void ApplyStuntFog(s32 index);
void RestoreStuntFog(void);
ValueTable* LoadValueTable(const char* name);
ValueTable* TryLoadValueTable(const char* name);
void FreeValueTable(ValueTable* t);
void WaitForResourceSet(const char* name);
int ResourceExists(const char* name);
int SyncOptionBool(int a, const char* name, u8* flag);
int SafeSprintf(char* buf, int n, const char* fmt, ...);
void* GetPhysMessagePhobs(void);
ModelInfo* GetModelInfo(s32 model);
void mrModelUnload(s32 model);
s32 mrModelLoad(const char* name, s32 inst, const char* prefix);
void DrawModelMasked(s32 model, const VecMatrix* f, s32 mat, u32 mask);
void DrawModelShadowVolume(s32 model, const VecMatrix* f, u32 mask, f32 t);
u32 ParseHexMask(const char* s);
s32 fn_802C7A34(int a, void* p, s32 n);
s32 fn_802C7A40(int a, void* p, s32 n, int b, BoneArg* c, int d);
const VecMatrix* GetCameraMatrix(void);
void ClearRenderScreen(int a);
f32 GetDistanceToCamera(const Vec* p);
f32 GetSquaredDistanceToCamera(const Vec* p);
void BeginTexturedDrawWithMatrix(s32 tex, const VecMatrix* f);
void EndTexturedDraw(void);
void fn_802C8DB8(void* v, int nv, u16* idx, int ni);
void SetupCameraProjection(f32 a, f32 b, f32 c);
u32 SetRenderAmbientColor(u32 c);
u32 SetRenderLightColor(u32 c);
f32 SetRenderLightScale(f32 a);
const Vec* GetLightDirection(void);
void MarkBoneMgrDirty(void);
void GamePanic(const char* fmt, ...);
}

extern f32 __float_epsilon[];  // FLT_EPSILON
extern u8 gSkipLeftoverMaskedDraw;

CarModel* gCarModels[8];
CarTint gCarLighting;

extern const f32 WheelTurnAngle;
extern const f32 gWheelTurnScale = WheelTurnAngle;
extern const s32 lbl_8055EBC0 = ARGB(0xFF, 0xFF, 0xFF, 0);
u8 gCarModelUpdateForced;
CarModel* gPlayerCarModel;  // the player's own car

u8 gAnimateCockpit = 1;      // draw the cockpit



static inline void MulVecT(Vec* out, const Vec* in, const Vec* m) {
    if (out == in) {
        f32 x = Dot3(in->x, m[0].x, in->y, m[0].y, in->z, m[0].z);
        f32 y = Dot3(in->x, m[1].x, in->y, m[1].y, in->z, m[1].z);
        f32 z = Dot3(in->x, m[2].x, in->y, m[2].y, in->z, m[2].z);
        out->x = x;
        out->y = y;
        out->z = z;
    } else {
        out->x = Dot3(in->x, m[0].x, in->y, m[0].y, in->z, m[0].z);
        out->y = Dot3(in->x, m[1].x, in->y, m[1].y, in->z, m[1].z);
        out->z = Dot3(in->x, m[2].x, in->y, m[2].y, in->z, m[2].z);
    }
}



static inline CarModel* CarAt(u32 i) { return i < 8 ? gCarModels[i] : 0; }

extern "C" {

void SetDefaultCarLighting(void) {
    gCarLighting.c0 = 0x00555766;
    gCarLighting.c1 = 0x00FFF5D9;
}

CarTint* GetCarLighting(void) { return &gCarLighting; }

u32* fn_801EC204(void) { return &gCarLighting.c1; }

#include "game/trigf.h"

void ParseGaugeDefinition(Gauge* g, ValueNode* n, s32 model, const char* name, f32 scale, f32 offset, const f32* src) {
    g->src = src;
    if (!n->Has(name)) {
        g->bone = 0;
        return;
    }
    f32 cx = 0.0f;
    f32 cy = 0.0f;
    if (sscanf(n->GetValue(name), "%f, %f", &cx, &cy) != 2) {
        GamePanic("%s: bad format", name);
    }
    g->bone = CreateJoint(model, name, -1);
    g->count = 0;
    for (; g->count < 8; g->count++) {
        char key[32];
        SafeSprintf(key, 32, "%s%d", name, g->count + 1);
        if (!n->Has(key)) {
            break;
        }
        GaugePair* p = &g->pairs[g->count];
        f32 x = 0.0f;
        f32 y = 0.0f;
        if (sscanf(n->GetValue(key), "%f %f,%f", &p->val, &x, &y) != 3) {
            GamePanic("gauge %s: bad format", key);
        }
        p->angle = Atan2F(x - cx, -(y - cy));
        p->val *= scale - offset;
        p->val += offset;
    }
    if (g->count < 2) {
        GamePanic("gauge %s: pair_count < 2", name);
    }
    int last = g->count - 1;
    g->min = g->pairs[0].val;
    g->max = g->pairs[last].val;
}

}  // extern "C"

Gauge::~Gauge(void) {
    if (bone) {
        FreeJoint(bone);
    }
}

extern "C" {

void DrawGauge(Gauge* g, const VecMatrix* f) {
    if (g->bone) {
        f32 lo = g->min;
        f32 hi = g->max;
        f32 v = *g->src;
        v = hi < v ? hi : v;
        v = v > lo ? v : lo;
        int i;
        for (i = 0; i < g->count - 2; i++) {
            if (g->pairs[i + 1].val > v) {
                break;
            }
        }
        GaugePair* a = &g->pairs[i];
        GaugePair* b = &g->pairs[i + 1];
        SetJointRotationZ(g->bone, -(a->angle + (b->angle - a->angle) * ((v - a->val) / (b->val - a->val))));
        DrawJointModel(g->bone, f);
    }
}

void SetupNeedleSliderFromNodes(NeedleSlider* s, ValueNode* n, const char* name, const f32* src, f32 scale, f32 offset) {
    s->src = src;
    ValueNode* c = n->FindChild(name);
    if (c) {
        ValVec3 p0 = c->GetVec3("val1");
        ValVec3 p1 = c->GetVec3("val2");
        p0.x = p0.x * scale - offset;
        p1.x = p1.x * scale - offset;
        p0.y *= 0.0254f;
        p1.y *= 0.0254f;
        p0.z *= 0.0254f;
        p1.z *= 0.0254f;
        s->ky = (p1.y - p0.y) / (p1.x - p0.x);
        s->kz = (p1.z - p0.z) / (p1.x - p0.x);
        s->by = p0.y - s->ky * p0.x;
        s->bz = p0.z - s->kz * p0.x;
    } else {
        s->bz = 0.0f;
        s->kz = 0.0f;
        s->by = 0.0f;
        s->ky = 0.0f;
    }
}

void CalculateSliderPosition(NeedleSlider* s, f32* y, f32* z) {
    *y = s->by + *s->src * s->ky;
    *z = s->bz + *s->src * s->kz;
}

}  // extern "C"

extern "C" {
void LoadCarModelDetails(CarModel* m, const char* name, s32 x, s32 inst, const char* dir);
void CreateCarWheels(CarModel* m, Racer* r);
void LoadXrayModelData(CarModel* m, Racer* r, const char* name, const char* dir);
void UnloadXrayModel(CarModel* m);
void DrawCarModels(CarModel* m, u32 pass);
}

CarModel::CarModel(Racer* r, const CarDef* d) {
    car = 0;
    index = r->index;
    if (index == 0) {
        SetDefaultCarLighting();
    }
    char buf[64];
    SafeStrCopy(buf, d->vehicleName, 64);
    StrNCat(buf, ".car", 64);
    WaitForResourceSet(buf);
    res = (CarRes*)GetCarLayout(d->vehicleName);
    InitializeCarInfo(r->index, 0, (CarDef*)d);
    models = drawModels;
    lods = lodTable;
    lodCount = &numLods;
    s32 driver = d->driver;
    s32 inst = driver >= 0 ? r->index : 0;
    char dir[64];
    SafeSprintf(dir, 64, "%s.car", d->vehicleName);
    LoadCarModelDetails(this, d->vehicleName, d->vehicle, inst, dir);
    CreateCarWheels(this, r);
    LoadXrayModelData(this, r, d->vehicleName, dir);
    s32 drv = d->driver;
    gCarModels[index] = this;
    r->lodModel = lodModels[1];
    s32 c = FindDriver(drv)->color;
    color = c;
    r->color = c;
    Bind((const char*)&r->tag);
    drawWheel = 1;
    if (r->tag == 'PCAR') {
        SyncOptionBool(1, "draw_player_wheel", &drawWheel);
    }
    if (r->tag == 'PCAR' && GetWorldRaceOpts()->type == kEventCrush) {
        gPlayerCarModel = this;
    }
}

CarModel::~CarModel(void) {
    UnloadXrayModel(this);
    int i;
    for (i = 0; i < numLods; i++) {
        drawModels[i] = -1;
        mrModelUnload(lodModels[i]);
    }
    for (i = 0; i < numShadows; i++) {
        mrModelUnload(shadows[i].model);
    }
    mrModelUnload(chassis);
    FreeJoint(wheelBone);
    FreeJoint(shiftLight);
    FreeDriverModel(rider);
    for (i = 0; i < 4; i++) {
        DeleteWheelMod(wheels[i]);
        wheels[i] = 0;
    }
    gCarModels[index] = 0;
    delete xraySusp;
    DecrementLayoutReference(res);
    res = 0;
    if (gPlayerCarModel == this) {
        gPlayerCarModel = 0;
    }
}

extern "C" {

int fn_801ECB60(CarModel* m) { return m->car->x2D4 > __float_epsilon[0]; }

void UpdateCarLodBasedOnDistance(CarModel* m) {
    f32 d = GetDistanceToCamera(&m->frame.origin);
    d *= GetViewAspectScale(-1);
    m->curLod = *m->lodCount - 1;
    for (int i = 0; i < *m->lodCount; i++) {
        if (d < m->lods[i].dist) {
            m->curLod = i;
            break;
        }
    }
    if (m->curLod < m->minLod) {
        m->curLod = m->minLod;
    }
    if (m->curLod >= *m->lodCount) {
        m->curLod = *m->lodCount - 1;
    }
    if (m->index == GetViewCar(-1)) {
        m->curLod = m->curLod > 1 ? 1 : m->curLod;
    }
}

f32 ApplyCarLightScale(CarModel* m) { return SetRenderLightScale(gCarLighting.alpha * m->car->alpha); }

int GetCarModelDrawPass(CarModel* m) {
    int r = 0;
    if (fn_801ECB60(m) || m == gPlayerCarModel) {
        r = 1;
    }
    return r;
}

void DrawCarRider(CarModel* m);
void DrawCarBoneSurfs(CarModel* m);
void DrawCarWheels(CarModel* m);
void fn_801ED354(CarModel* m);
void DrawCarXrayMesh(CarModel* m);

void DrawCarModels(CarModel* m, u32 pass) {
    if (m->index != 0) {
        return;
    }
    CarModel** p = gCarModels;
    for (int i = 0; *p && i < 8; p++, i++) {
        if (pass != GetCarModelDrawPass(*p)) {
            UpdateCarLodBasedOnDistance(*p);
        }
    }
    CarModel* mine = CarAt(GetViewCar(-1));
    CarModel* list[8];
    int n = 0;
    p = gCarModels;
    CarModel** q = list;
    for (int i = 0; *p && i < 8; p++, i++) {
        if (*p != mine) {
            *q++ = *p;
            n++;
        }
    }
    gCarLighting.alpha = SetRenderLightScale(1.0f);
    u32 c0 = SetRenderAmbientColor(gCarLighting.c0);
    u32 c1 = SetRenderLightColor(gCarLighting.c1);
    for (int i = 0; i < n; i++) {
        CarModel* c = list[i];
        u32 t = GetCarModelDrawPass(c);
        if (t != pass) {
            if (t) {
                ApplyStuntFog(c->index);
            }
            DrawCarRider(c);
            if (t) {
                RestoreStuntFog();
            }
        }
    }
    for (int i = 0; i < n; i++) {
        CarModel* c = list[i];
        u32 t = GetCarModelDrawPass(c);
        if (t != pass) {
            if (t) {
                ApplyStuntFog(c->index);
            }
            DrawCarBoneSurfs(c);
            if (t) {
                RestoreStuntFog();
            }
        }
    }
    for (int i = 0; i < n; i++) {
        CarModel* c = list[i];
        u32 t = GetCarModelDrawPass(c);
        if (t != pass) {
            if (t) {
                ApplyStuntFog(c->index);
            }
            DrawCarWheels(c);
            if (t) {
                RestoreStuntFog();
            }
        }
    }
    u32 t = GetCarModelDrawPass(mine);
    if (t != pass) {
        if (t) {
            ApplyStuntFog(mine->index);
        }
        fn_801ED354(mine);
        if (t) {
            RestoreStuntFog();
        }
    }
    SetRenderLightScale(gCarLighting.alpha);
    SetRenderLightColor(c1);
    SetRenderAmbientColor(c0);
}

void DrawCarRider(CarModel* m) {
    if (m->rider) {
        int hide = 0;
        if (m->lods[m->curLod].rider && !(m->car->flags2C0 & 0x100)) {
            hide = 1;
        }
        ApplyCarLightScale(m);
        DrawDriverModel(m->rider, m->car, hide);
    }
}

void DrawCarBoneSurfs(CarModel* m) {
    VecMatrix f;
    if (m->car->x22C < 0.01f) {
        return;
    }
    ApplyCarLightScale(m);
    BoneSurf* bs;
    int mirror = (GetWorldRaceOpts()->flags >> 1) & 1;
    for (int i = 0; i < m->numBoneSurfs; i++) {
        bs = &m->boneSurfs[i];
        u32 mask = m->car->groupMask & bs->mask;
        BoneArg arg;
        arg.a = m->color;
        arg.b = lbl_8055EBC0;
        if (FAbs(m->car->x28C) <= __float_epsilon[0]) {
            MarkBoneMgrDirty();
        }
        s32 h = fn_802C7A40(1, &m->car->bones[bs->first + 1], bs->last - bs->first, 1, &arg, 2);
        for (int j = 0; j < m->car->numBoneFrames; j++) {
            BoneFrame* bf = &m->car->boneFrames[j];
            if (bf->mask & mask) {
                if (mirror) {
                    f = bf->frame;
                    f.basis[0].x *= -1.0f;
                    f.basis[0].y *= -1.0f;
                    f.basis[0].z *= -1.0f;
                    DrawModelMasked(m->models[m->curLod], &f, h, bf->mask);
                } else {
                    DrawModelMasked(m->models[m->curLod], &bf->frame, h, bf->mask);
                }
                mask &= ~bf->mask;
            }
        }
        if (!gSkipLeftoverMaskedDraw) {
            if (mirror) {
                VecMatrix f;
                f = m->scaled;
                f.basis[0].x *= -1.0f;
                f.basis[0].y *= -1.0f;
                f.basis[0].z *= -1.0f;
                DrawModelMasked(m->models[m->curLod], &f, h, mask);
            } else {
                DrawModelMasked(m->models[m->curLod], &m->scaled, h, mask);
            }
        }
    }
    DrawCarXrayMesh(m);
}

void DrawCarWheels(CarModel* m) {
    ApplyCarLightScale(m);
    int mine = GetViewCar(-1) == m->index;
    for (int i = 0; i < 4; i++) {
        DrawSpinningWheel(m->wheels[i], m->car->wheels[i].spin, mine);
    }
}

void DrawCarXraySusp(CarModel* m);

void fn_801ED354(CarModel* m) {
    if (fn_801E8954(-1)) {
        DrawCarRider(m);
        DrawCarBoneSurfs(m);
        if (m->lods[m->curLod].noMirror) {
            for (int i = 0; i < 4; i++) {
                DrawSpinningWheel(m->wheels[i], m->car->wheels[i].spin, 1);
            }
        }
    } else if (fn_801E897C(-1) || gCarModelUpdateForced) {
        ApplyCarLightScale(m);
        for (int i = 0; i < 4; i++) {
            UpdateWheelSpin(m->wheels[i], m->car->wheels[i].spin);
        }
        DrawCarXraySusp(m);
    }
}

void DrawCarXrayMesh(CarModel* m) {
    if (m->xray != -1 && m->curLod <= 2) {
        CarDrawView* c = m->car;
        Vec v;
        MulVecT(&v, &GetCameraMatrix()->basis[0], c->frame.basis);
        Vec* e = &m->car->effect[m->facingPos];
        e->x = v.x;
        e->y = v.y;
        e->z = v.z;
        e = &m->car->effect[m->facingNeg];
        f32 neg = -1.0f;
        e->x = v.x * neg;
        e->y = v.y * neg;
        e->z = v.z * neg;
        s32 h = fn_802C7A34(1, &m->car->effect[1], m->xrayBones);
        if (m->curLod <= 1 && !(m->car->flags6E & 0x20)) {
            DrawModelMasked(m->xray, &m->scaled, h, m->suspGroup);
        } else {
            DrawModelMasked(m->xray, &m->frame, h, m->xrayMask);
        }
    }
}

}  // extern "C"

void CarModel::Draw(void) {
    DrawCarModels(this, 1);
}

void CarModel::vf24(void) {
    DrawCarModels(this, 0);
}

extern "C" void DrawDashboardOverlay(CarModel* m);

void CarModel::PostDraw(void) {
    if (index == GetViewCar(-1) && fn_801E89C8(-1)) {
        gCarLighting.alpha = SetRenderLightScale(car->alpha);
        DrawDashboardOverlay(this);
        SetRenderLightScale(gCarLighting.alpha);
    }
}

struct P2 {
    // The target copies these with lfd/stfd, so the class holds a double.
    union {
        f64 d;
        struct {
            union {
                f32 a;
                u32 ia;
            };
            union {
                f32 b;
                u32 ib;
            };
        };
    };
};

// Each vertex is built in a three-element local array and copied to its destination.
static inline void SetVtx(P2* v, f32 x, f32 y, f32 s, f32 t) {
    P2 vtx[3];
    vtx[0].a = x;
    vtx[0].b = y;
    vtx[1].a = 0.0f;
    vtx[1].ib = 0xFFFFFFFF;
    vtx[2].a = s;
    vtx[2].b = t;
    v[0] = vtx[0];
    v[1] = vtx[1];
    v[2] = vtx[2];
}

extern "C" {

static inline void OffsetDashboardFrame(VecMatrix& f) {
    Vec w;
    Vec off;
    off.x = -0.3f;
    off.y = 1.1f;
    off.z = 0.12f;
    MulVec(&w, &off, f.basis);
    f.origin.x = f.origin.x + w.x;
    f.origin.y = f.origin.y + w.y;
    f.origin.z = f.origin.z + w.z;
}

void DrawDashboardOverlay(CarModel* m) {
    SetupCameraProjection(0.1f, 20.0f, GetViewFov(-1));
    ClearRenderScreen(2);
    s32 tex = fn_801E7E2C();
    if (tex != -1) {
        VecMatrix f;
        P2 v[12] = {0};
        SetVtx(&v[0], -0.09f, -0.0225f, 0.0f, 0.25f);
        SetVtx(&v[3], 0.09f, -0.0225f, 1.0f, 0.25f);
        SetVtx(&v[6], 0.09f, 0.0225f, 1.0f, 0.0f);
        SetVtx(&v[9], -0.09f, 0.0225f, 0.0f, 0.0f);
        u16 idx[6] = {0, 3, 1, 1, 3, 2};
        f = m->frame;
        OffsetDashboardFrame(f);
        BeginTexturedDrawWithMatrix(tex, &f);
        fn_802C8DB8(v, 4, idx, 6);
        EndTexturedDraw();
    }
    if (!gAnimateCockpit) {
        DrawModelMasked(m->chassis, &m->frame, 0, 5);
    } else {
        Vec k;
        Vec b[23];
        int i;
        for (i = 0; i < 23; i++) {
            b[i].x = 0.0f;
            b[i].y = 0.0f;
            b[i].z = 0.0f;
        }
        k.x = 0.0f;
        k.y = 0.0254f;
        k.z = 0.127f;
        f32 s = m->car->x38;
        b[1].x = k.x * s;
        b[1].y = k.y * s;
        b[1].z = k.z * s;
        s = m->car->x40;
        b[2].x = k.x * s;
        b[2].y = k.y * s;
        b[2].z = k.z * s;
        s = 1.0f - m->car->x44;
        b[3].x = k.x * s;
        b[3].y = k.y * s;
        b[3].z = k.z * s;
        b[20] = b[1];
        b[21] = b[21];  // the target loads and rewrites both
        b[22] = b[22];
        CalculateSliderPosition(&m->speedoSlider, &b[4].x, &b[5].x);
        DrawModelMasked(m->chassis, &m->frame, fn_802C7A34(1, &b[1], 22), 0xFFFFFFFF);
        DrawModelMasked(m->models[1], &m->frame, 0, m->car->groupMask & 0xFFFDFF9F);
    }
    DrawGauge(&m->speedometer, &m->frame);
    DrawGauge(&m->tachometer, &m->frame);
    DrawGauge(&m->oilPressure, &m->frame);
    DrawGauge(&m->oilTemp, &m->frame);
    DrawGauge(&m->waterTemp, &m->frame);
    DrawGauge(&m->fuel, &m->frame);
    DrawGauge(&m->volts, &m->frame);
    if (m->car->flags6E & 2) {
        DrawJointModel(m->shiftLight, &m->frame);
    }
    if (m->drawWheel) {
        SetJointRotationZ(m->wheelBone, -gWheelTurnScale * m->car->wheelTurn);
        DrawJointModel(m->wheelBone, &m->frame);
    }
}

void DrawCarXraySusp(CarModel* m) { DrawXraySusp(m->xraySusp, m->car, m->wheels); }

}  // extern "C"

void CarModel::Set(const AnimSlot* s) {
    f32 k;
    int i;

    AnimObj::Set((const AnimSlot*)car);
    k = ((const CarDrawView*)s)->scale;
    scale = k;
    if (FAbs(k - 1.0f) <= __float_epsilon[0]) {
        scaled = frame;
    } else {

        scaled.origin = frame.origin;
        scaled.basis[0].x = frame.basis[0].x * k;
        scaled.basis[0].y = frame.basis[0].y * k;
        scaled.basis[0].z = frame.basis[0].z * k;
        scaled.basis[1].x = frame.basis[1].x * k;
        scaled.basis[1].y = frame.basis[1].y * k;
        scaled.basis[1].z = frame.basis[1].z * k;
        scaled.basis[2].x = frame.basis[2].x * k;
        scaled.basis[2].y = frame.basis[2].y * k;
        scaled.basis[2].z = frame.basis[2].z * k;
    }
    for (i = 0; i < 4; i++) {
        PoseWheelFromState(wheels[i], &car->wheels[i], &frame, scale);
    }
}

struct ShadowQuery {
    s16 flags;
    s32 hit;
};

void CarModel::DrawShadow(void) {
    f32 r = GetViewAspectScale(-1);
    f32 s = r * r;
    f32 scale = GetSquaredDistanceToCamera(&frame.origin);
    s = scale * s;
    int i = numShadows - 1;
    while (i >= 0 && s < shadows[i].dist * shadows[i].dist) {
        i--;
    }
    if (i < 0 || (index == GetViewCar(-1) && !fn_801E89A4(-1))) {
        return;
    }
    Vec p = frame.origin;
    ShadowQuery q;
    q.flags = Flags();
    Vec up;
    up.x = 0.0f;
    up.y = 1.0f;
    up.z = 0.0f;
    q.hit = 0;
    f32 k;
    f32 h;
    if (GetGroundAt(&q, &p, &up, &q.hit)) {
        f32 d = -PSVECDotProduct(&up, GetLightDirection());
        h = frame.origin.y - p.y;
        k = 1.0f / (0.1f > d ? 0.1f : d);
    } else {
        h = 0.0f;
        k = 1.5f;
    }
    DrawModelShadowVolume(shadows[i].model, &scaled, 0xFFFFFFFF, k * (h + shadowRadius));
    for (int j = 0; j < 4; j++) {
        DrawWheelShadowLod(wheels[j], s, h * k);
    }
}

extern "C" {

s32 GetCarSecondLodModel(CarModel* m) { return m->lodModels[1]; }

f32 GetWheelTireRadius(CarModel* m, int i) { return GetTireRadius(m->wheels[i]); }

void LoadCarModelDetails(CarModel* m, const char* name, s32 x, s32 inst, const char* dir) {
    char path[256];
    SafeSprintf(path, 256, "%s.car/lod.val", name);
    ValueTable* t = LoadValueTable(path);
    ValueNode* n;
    int k = 4;
    do {
        char key[64];
        SafeSprintf(key, 64, "detail%d", k + 1);
        n = t->FindChild(key);
        k--;
    } while (!n && k >= 0);
    if (!n) {
        GamePanic("Can't get detail table for %s", name);
    }
    ValueNode* use = (ValueNode*)t->FindChild(n->GetValue("use"));
    m->minLod = n->GetIntValue("min");
    n->GetFloat("scale");
    m->mirrorLod = n->GetIntValue("mirror");
    if (m->mirrorLod < m->minLod) {
        m->minLod = m->mirrorLod;
    }
    m->numLods = 0;
    char tex[256];
    SafeSprintf(tex, 256, "%s1.tex", name);
    use->GetString("base_tex", tex);
    use->GetString("base_texa", 0);
    char mdl[64];
    SafeSprintf(mdl, 64, "%s/%s", dir, use->GetValue("model"));
    for (;;) {
        char key[64];
        SafeSprintf(key, 64, "lod%d", m->numLods);
        if (!use->Has(key)) {
            break;
        }
        f32 dist = 0.0f;
        char mode[32] = "n";
        if (sscanf(use->GetValue(key), "%f %s", &dist, mode) != 2) {
            GamePanic("Lod table %s: bad value %s", name, use->GetValue(key));
        }
        char* y = strchr(mode, 'y');
        LodEntry* e = &m->lods[m->numLods];
        e->dist = dist;
        e->noMirror = y != 0;
        m->numLods++;
    }
    if (m->mirrorLod >= m->numLods) {
        m->mirrorLod = m->numLods - 1;
    }
    if (t->HasChild("shadow")) {
        ValueNode* sh = t->FindChild("shadow");
        const char* sm = sh->GetValue("model");
        int i;
        for (i = 0; i < 16; i++) {
            char key[16];
            SafeSprintf(key, 16, "lod%d", i);
            char p[64];
            SafeSprintf(p, 64, "%s.car/%s%d.mod", name, sm, i + 1);
            if (!sh->Has(key) || !ResourceExists(p)) {
                break;
            }
            m->shadows[i].model = mrModelLoad(p, 0, dir);
            m->shadows[i].dist = sh->GetFloat(key);
        }
        m->numShadows = i;
        if (i > 0) {
            ModelInfo* mi = GetModelInfo(m->shadows[0].model);
            m->shadowRadius = mi->radius + PSVECMag(&mi->center);
            RegisterShadowCaster(m);
        } else {
            m->shadowRadius = 0.0f;
        }
    } else {
        m->numShadows = 0;
    }
    FreeValueTable(t);
    char cm[32];
    SafeSprintf(cm, 32, "%sc.mod", mdl);
    if (!ResourceExists(cm)) {
        SafeSprintf(cm, 32, "%s0.mod", mdl);
    }
    for (int i = 0; i < m->numLods; i++) {
        char p[64];
        SafeSprintf(p, 64, "%s%d.mod", mdl, i);
        m->lodModels[i] = mrModelLoad(p, inst, dir);
        m->drawModels[i] = m->lodModels[i];
        m->lods[i].rider = ModelHasJoint(m->lodModels[i], "neck") || ModelHasJoint(m->lodModels[i], "butt");
        m->lods[i].wheels = ModelHasJoint(m->lodModels[i], "wheel");
    }
    s32 m1 = m->lodModels[1];
    m->chassis = mrModelLoad(cm, inst, dir);
    m->wheelBone = CreateJoint(m->chassis, "wheel", -1);
    m->shiftLight = CreateJoint(m->chassis, "shift_light", -1);
    m->rider = CreateDriverModel(name, m1, inst);
    const char* xm = use->GetString("xray_model", "xray.mod");
    m->xraySusp = new ("xray_model") XraySusp(xm);
    char bp[256];
    SafeSprintf(bp, 256, "%s.car/bone.mvl", name);
    if (!ResourceExists(bp)) {
        SafeSprintf(bp, 256, "%s.car/bone.val", name);
    }
    m->numBoneSurfs = 0;
    BoneSurf* bs;
    ValueTable* bt = LoadValueTable(bp);
    bs = m->boneSurfs;
    u32 all = 0;
    for (int i = 0;; i++) {
        char key[256];
        SafeSprintf(key, 256, "bonesurf_%d", i + 1);
        if (!bt->HasChild(key)) {
            break;
        }
        ValueNode* b = bt->FindChild(key);
        m->numBoneSurfs = i + 1;
        bs->first = b->GetIntValue("first_bone");
        bs->last = b->GetIntValue("last_bone");
        bs->mask = ParseHexMask(b->GetValue("group_mask"));
        all |= bs->mask;
        bs++;
    }
    m->boneSurfs[0].mask |= ~all & 1;
    if (m->numBoneSurfs == 0) {
        m->numBoneSurfs = 1;
        m->boneSurfs[0].mask = 0xFFFFFFFF;
        m->boneSurfs[0].first = 0;
        m->boneSurfs[0].last = m->res->numBones;
    }
    FreeValueTable(bt);
}

void CreateCarWheels(CarModel* m, Racer* r) {
    for (int i = 0; i < 4; i++) {
        int front = i == 0 || i == 1;
        const char* cls;
        if (front) {
            cls = m->res->values->FindChild("Front")->GetValue("wheel_class");
        } else {
            cls = m->res->values->FindChild("Rear")->GetValue("wheel_class");
        }
        m->wheels[i] = CreateWheelMod(cls, m->index, i);
        r->wheelSize[i] = GetTireRadius(m->wheels[i]);
    }
}

void LoadXrayModelData(CarModel* m, Racer* r, const char* name, const char* dir) {
    char p[256];
    SafeSprintf(p, 256, "%s.car/efxmesh.val", name);
    ValueTable* t = TryLoadValueTable(p);
    if (t && t->HasChild("boneset")) {
        ValueNode* b = t->FindChild("boneset");
        char mp[256];
        SafeSprintf(mp, 256, "%s.car/%s", name, b->GetValue("model_name"));
        m->xray = mrModelLoad(mp, 0, dir);
        m->facingPos = b->GetIntValue("facing_pos");
        m->facingNeg = b->GetIntValue("facing_neg");
        m->xrayBones = b->GetIntValue("num_bones");
        if (b->Has("group_mask")) {
            m->suspGroup = ParseHexMask(b->GetValue("group_mask"));
        } else {
            m->suspGroup = 0xFFFFFFFF;
        }
        m->xrayMask = 1 << b->GetIntValue("suspension_group");
        SafeSprintf(r->xrayMesh, 32, "%s.car/%s", name, b->GetValue("mesh_name"));
        FreeValueTable(t);
    } else {
        m->xray = -1;
        m->xrayBones = 0;
        r->xrayMesh[0] = 0;
    }
}

void UnloadXrayModel(CarModel* m) {
    if (m->xray != -1) {
        mrModelUnload(m->xray);
        m->xray = -1;
    }
}

f32 gVoltGaugeValue = 12.3f;  // battery volts

void InitializeDashboardGauges(CarModel* m, u8* data) {
    m->car = (CarDrawView*)(data + m->offset);
    SetCarDrawState(m->index, (CarDrawState*)m->car);  // CarDrawView = carbody.h CarDrawState
    ValueNode* ch = m->res->values->FindChild("Chassis");
    ParseGaugeDefinition(&m->volts, ch, m->chassis, "volt_gauge", 1.0f, 0.0f, &gVoltGaugeValue);
    ParseGaugeDefinition(&m->speedometer, ch, m->chassis, "speedometer", Mph(1.0f), Mph(0.0f), &m->car->speed);
    SetupNeedleSliderFromNodes(&m->speedoSlider, ch, "speedo_slider", &m->car->speed, Mph(1.0f), Mph(0.0f));
    ParseGaugeDefinition(&m->tachometer, ch, m->chassis, "tachometer", 1.0f, 0.0f, &m->car->rpm);
    ParseGaugeDefinition(&m->oilPressure, ch, m->chassis, "oil_pressure_gauge", 1.0f, 0.0f, &m->car->oilPressure);
    ParseGaugeDefinition(&m->oilTemp, ch, m->chassis, "oil_temp_gauge", FToK(1.0f), FToK(0.0f), &m->car->oilTemp);
    ParseGaugeDefinition(&m->waterTemp, ch, m->chassis, "water_temp_gauge", FToK(1.0f), FToK(0.0f), &m->car->waterTemp);
    ParseGaugeDefinition(&m->fuel, ch, m->chassis, "fuel_gauge", 1.0f, 0.0f, &m->car->fuel);
}

/* Helper name unproven: unused, so MWCC drops it but keeps its strings in .data */
static void CarTexName(char* buf, const char* name, int i) {
    SafeSprintf(buf, 64, "white.tex");
    SafeSprintf(buf, 64, "%s%2.2d.tga", name, i);
}

void InitAllDashboardGauges(void) {
    u8* data = (u8*)GetPhysMessagePhobs();
    CarModel* m;
    for (u32 i = 0; (m = CarAt(i)) != 0; i++) {
        InitializeDashboardGauges(m, data);
    }
}

}  // extern "C"

PlayerCarModel::PlayerCarModel(Racer* r, CarDef* d) : CarModel(r, d) {}

PlayerCarModel::~PlayerCarModel(void) {}

void PlayerCarModel::Set(const AnimSlot* s) {
    CarModel* src = gCarModels[((const CarDrawView*)s)->carIndex];
    models = src->lodModels;
    lods = src->lodTable;
    lodCount = &src->numLods;
    CarModel::Set(s);
}

int PlayerCarModel::vf28(void) { return 1; }

extern const f32 WheelTurnAngle = 60.0f * 0.017453292f;
