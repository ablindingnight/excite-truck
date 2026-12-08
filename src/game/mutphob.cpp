// Mutable physics objects (0x801D32D0-0x801D4734): the chunks a scripted-object event (soevent) knocks off
// an object. A pool of rigid bodies, each with one inline collision shape (sphere, tube, hinged tube or a
// box bounded by a sphere) set up from a "phob_config" (inline or by name from trk_sobj.val or
// race.res/sobj.val). A chunk lives "max_life" seconds and is then parked below the world (y -1000);
// a hinged chunk instead swings back to its rest pose and is parked once it is upright again and no
// car is touching it. Names are guesses apart from the strings.
#include "game/common.h"
#include "game/phobconfig.h"
#include <revolution/MTX/vec.h>
// MutPhob builds its shape through the inline constructors, so this unit emits the root shape table (weak, 0xC).
// The linker keeps its bytes without the relocation: the 12 zero bytes behind __vt__7MutPhob (they are not three
// pure slots; MutPhob is a concrete class with 19 slots). FACTS 2026-11-17 "zero blocks".
#define COLLSHAPE_BASE_DECL
#include "game/collshape.h"
#include "game/rvec.h"
#include "game/rmtx.h"
#include "game/collvol.h"
#include "game/rigid.h"
#include "game/shapes.h"
#include "game/mathutil.h"
#include "game/tscale.h"

extern "C" {
int strcasecmp(const char* a, const char* b);
double sqrt(double x);
ValueTable* TryLoadValueTable(const char* name);
void FreeValueTable(ValueTable* table);
void fn_801796CC(u8 type, const void* data, u32 n);
void SetStaticCollEnabled(void* obj, int a);
int GetSurfaceTypeId(const char* name);  // surface type by name
void GamePanic(const char* fmt, ...);  // fatal: print, then exit() -> PPCHalt (never returns)
}


extern f32 gPhysicsTime;    // time
extern f32 gPhysicsTickAlpha;    // tick alpha
extern f32 __float_epsilon[];  // FLT_EPSILON

struct RPacket;
struct BodyDesc;
class CollVolume;


static inline int IsCar(const CollVolume* o) {
    u32 t = o->type;
    int r = 0;
    if (t == 'CAR ' || t == 'PCAR' || t == 'ACAR' || t == 'NCAR') {
        r = 1;
    }
    return r;
}

struct HitMsg {
    RVec3 pos;   // offset 0x0
    RVec3 vel;   // offset 0xC
    s16 surf;    // offset 0x18
    s32 effect;  // offset 0x1C
};

enum {
    MP_SPHERE,
    MP_TUBE,
    MP_HINGED,
    MP_CUBE,
};

// The render state, written at the body's offset in the frame buffer.
struct MutPose {
    RMtx mtx;    // offset 0x0
    s16 hint;    // offset 0x30
    s32 model;   // offset 0x34
    s32 mask;    // offset 0x38
    s32 unk3C;   // offset 0x3C
};

class MutPhob : public RigidBody {
public:
    virtual void Init(BodyDesc* d);
    virtual ~MutPhob(void);
    virtual void Reset(void);
    virtual void Update(void);
    virtual void vf28(u8* buf);
    virtual s32 vf2C(RPacket* p);
    virtual void vf30(f32 t, RPacket* a, const RPacket* b, s32* na, s32* nb);
    virtual s32 vf34(RPacket* p);
    virtual int vf44(void);
    virtual void OnHit(const RVec3* f, const RVec3* at, int kind, void* c);
    s32 model;        // offset 0x1EC
    s32 mask;         // offset 0x1F0
    RMtx home;        // offset 0x1F4
    f32 time;         // offset 0x224
    void* src;        // offset 0x228: the scripted object
    CollVolume* car;  // offset 0x22C: the car that hit a hinged chunk
    s32 kind;         // offset 0x230
    f32 maxLife;      // offset 0x234
    s32 effect;       // offset 0x238
    u32 shapeType;    // offset 0x23C
    f32 shapeRadius;  // offset 0x240
    CollShape* shape; // offset 0x244
    u8 shapeBuf[0x54];  // offset 0x248
};

ModuleTag lbl_8055E938;
s32 lbl_8055E940;  // chunks in the pool
MutPhob* lbl_804421D8[64];

extern "C" {

MutPhob* GetFreeOrOldestMutPhob(void);
void PlaceChunkWithSettings(MutPhob* p, int model, int mask, const RMtx* xf, const RVec3* offset, const PhobConfig* c, void* src);
void ResetPhysicsState(MutPhob* p);
void InitializePhobShape(MutPhob* p, const PhobConfig* c);
void SwingMutPhobUpright(MutPhob* p, f32 now);
int ParseMutPhobType(const char* name);

void fn_801D32D0(void) { lbl_8055E940 = 0; }

void fn_801D32DC(void) {}

MutPhob* SpawnMutPhob(int model, int mask, const RMtx* xf, const RVec3* offset, const PhobConfig* c, void* src) {
    MutPhob* p = GetFreeOrOldestMutPhob();
    PlaceChunkWithSettings(p, model, mask, xf, offset, c, src);
    return p;
}

void LoadPhobConfig(PhobConfig* c, ValueNode* t) {
    c->maxLife = t->GetFloat("max_life");
    c->mass = t->GetFloat("mass");
    c->mx = t->GetFloat("mx");
    c->my = t->GetFloat("my");
    c->mz = t->GetFloat("mz");
    c->spring = t->GetFloat("spring", 1.5f * (9.81f * c->mass / 0.03f));
    c->friction = t->GetFloat("friction", 1.0f);
    if (t->Has("surf_type")) {
        c->surf = GetSurfaceTypeId(t->GetValue("surf_type"));
    } else {
        c->surf = 100;
    }
    c->groundTest = t->GetBool("ground_test", 1);
    c->effect = t->GetInt("effect_id", -1);
    int kind = ParseMutPhobType(t->GetValue("type"));
    c->kind = kind;
    switch (kind) {
    case MP_SPHERE:
        c->a = t->GetFloat("rad");
        break;
    case MP_TUBE:
        c->a = t->GetFloat("rad");
        c->b = t->GetFloat("len");
        break;
    case MP_HINGED:
        c->a = t->GetFloat("rad");
        c->b = t->GetFloat("hit");
        break;
    case MP_CUBE:
        c->a = t->GetFloat("len");
        break;
    default:
        GamePanic("mut_phob: invalid type %d", kind);
        break;
    }
}

void LoadPhobConfigByName(PhobConfig* c, const char* name) {
    const char* files[2] = {"trk_sobj.val", "race.res/sobj.val"};
    for (u32 i = 0; i < 2; i++) {
        ValueTable* t = (ValueTable*)TryLoadValueTable(files[i]);
        if (t) {
            if (t->HasChild(name)) {
                LoadPhobConfig(c, t->FindChild(name));
                FreeValueTable((ValueTable*)t);
                return;
            }
            FreeValueTable((ValueTable*)t);
        }
    }
    GamePanic("mut_phob: could not find config '%s'", name);
}

// A free chunk, or else the oldest one (parked first).
MutPhob* GetFreeOrOldestMutPhob(void) {
    MutPhob* oldest = 0;
    f32 t = 0.0f;
    for (int i = 0; i < lbl_8055E940; i++) {
        if (!lbl_804421D8[i]->vf44()) {
            return lbl_804421D8[i];
        }
        if (!oldest || lbl_804421D8[i]->time < t) {
            oldest = lbl_804421D8[i];
            t = oldest->time;
        }
    }
    ResetPhysicsState(oldest);
    return oldest;
}

}  // extern "C"

int MutPhob::vf44(void) { return model != -1; }

struct MutKind {
    const char* name;
    s32 kind;
};

extern "C" int ParseMutPhobType(const char* name) {
    MutKind kinds[4] = {
        {"sphere", MP_SPHERE},
        {"tube", MP_TUBE},
        {"hinged", MP_HINGED},
        {"cube", MP_CUBE},
    };
    for (u32 i = 0; i < 4; i++) {
        if (!strcasecmp(name, kinds[i].name)) {
            return kinds[i].kind;
        }
    }
    GamePanic("mut_phob: invalid type '%s'", name);
    return 0;
}

MutPhob::~MutPhob(void) {
    nSub = 0;
    SetActive(0);
    radius = 0.0f;
}

void MutPhob::Init(BodyDesc* d) {
    RigidBody::Init(d);
    shape = (CollShape*)shapeBuf;
    new (shape) SphereShape(this, &mtx, 1.0f, 1.0f, 1.0f, RVec3(0.0f, 0.0f, 0.0f));
    AddShape(shape);
    b1E8 = 1;
    lbl_804421D8[lbl_8055E940] = this;
    lbl_8055E940++;
}

void MutPhob::Reset(void) {
    model = -1;
    mask = -1;
    time = 0.0f;
    src = 0;
    car = 0;
    shapeType = 0;
    SetActive(1);
    new (shape) SphereShape(this, &mtx, 1.0f, 1.0f, 1.0f, RVec3(0.0f, 0.0f, 0.0f));
    home.pos.z = 0.0f;
    SetActive(0);
    f32 one = 1.0f;  // keeps 0.0 in f1 and 1.0 in f2, as in the target
    home.rot.x.Set(one, 0.0f, 0.0f);
    home.rot.y.Set(0.0f, 1.0f, 0.0f);
    home.rot.z.Set(0.0f, 0.0f, 1.0f);
    home.pos.Set(0.0f, -1000.0f, 0.0f);
    offset = RVec3(0.0f, 0.0f, 0.0f);
    CollVolume::vf20();
    mtx = home;
    CollVolume::Transform();
    RigidBody::Reset();
}

void MutPhob::Update(void) {
    f32 now = gPhysicsTime;
    if (kind == MP_HINGED) {
        RigidBody::Update();
        SwingMutPhobUpright(this, now);
    } else if (now < time + maxLife) {
        RigidBody::Update();
        vel.x *= 1.0f - 0.01f * 0.016683351f;
        vel.y *= 1.0f - 0.01f * 0.016683351f;
        vel.z *= 1.0f - 0.01f * 0.016683351f;
        avel.x *= 1.0f - 0.01f * 0.016683351f;
        avel.y *= 1.0f - 0.01f * 0.016683351f;
        avel.z *= 1.0f - 0.01f * 0.016683351f;
    } else {
        ResetPhysicsState(this);
        nImp = 0;
    }
}


static inline void LerpMtx(RMtx* out, const RMtx* a, const RMtx* b, f32 t) {
    f32* d = (f32*)out;
    const f32* x = (const f32*)a;
    const f32* y = (const f32*)b;
    for (int i = 0; i < 12; i++, d++, x++, y++) {
        *d = Lerp(*x, *y, t);
    }
}

void MutPhob::vf28(u8* buf) {
    MutPose* p = (MutPose*)(buf + a8);
    if ((f32)__fabs(gPhysicsTickAlpha - 1.0f) <= __float_epsilon[0]) {
        p->mtx = world;
    } else {
        RMtx m;
        LerpMtx(&m, &prev, &world, gPhysicsTickAlpha);
        p->mtx = m;
    }
    p->hint = hint[0];
    p->model = model;
    p->mask = mask;
    p->unk3C = 0;
}

void MutPhob::OnHit(const RVec3* f, const RVec3* at, int k, void* c) {
    RigidBody::OnHit(f, at, k, c);
    RigidBody* o = (RigidBody*)c;
    if (effect > 0 && o) {
        HitMsg m;
        m.pos = *at;
        m.vel = o->vel;
        m.surf = o->hint[0];
        m.effect = effect;
        fn_801796CC(10, &m, 0x20);
    }
    if (kind == MP_HINGED && car != o && o && IsCar(o)) {
        car = o;
        SetActive(0);
    }
}

extern "C" {

// Places chunk 'p' at 'xf' with the settings in 'c'.
void PlaceChunkWithSettings(MutPhob* p, int model, int mask, const RMtx* xf, const RVec3* offset, const PhobConfig* c, void* src) {
    p->model = model;
    p->mask = mask;
    p->home = *xf;
    p->time = gPhysicsTime;
    p->src = src;
    p->car = 0;
    p->kind = c->kind;
    p->maxLife = c->maxLife;
    p->effect = c->effect;
    p->SetMass(c->mass, c->mx, c->my, c->mz);
    InitializePhobShape(p, c);
    p->offset = *offset;
    p->CollVolume::vf20();
    p->mtx = *xf;
    p->CollVolume::Transform();
}

// Parks chunk 'p' below the world.
void ResetPhysicsState(MutPhob* p) {
    if (p->kind == MP_HINGED && p->src) {
        SetStaticCollEnabled(p->src, 1);
    }
    p->home.pos.z = 0.0f;
    p->vel.Set(0.0f, 0.0f, 0.0f);
    p->avel.Set(0.0f, 0.0f, 0.0f);
    p->force.Set(0.0f, 0.0f, 0.0f);
    p->torque.Set(0.0f, 0.0f, 0.0f);
    p->accel.Set(0.0f, 0.0f, 0.0f);
    p->aaccel.Set(0.0f, 0.0f, 0.0f);
    p->home.rot.x.Set(1.0f, 0.0f, 0.0f);
    p->home.rot.y.Set(0.0f, 1.0f, 0.0f);
    p->home.rot.z.Set(0.0f, 0.0f, 1.0f);
    p->home.pos.Set(0.0f, -1000.0f, 0.0f);
    p->offset = RVec3(0.0f, 0.0f, 0.0f);
    p->CollVolume::vf20();
    p->mtx = p->home;
    p->CollVolume::Transform();
    p->SetActive(0);
    p->model = -1;
}

// Sets up the chunk's collision shape.
static inline f32 SumSquares(f32 a, f32 b) {
    f32 aa = a * a;
    f32 bb = b * b;
    return aa + bb;
}

void InitializePhobShape(MutPhob* p, const PhobConfig* c) {
    RVec3 center(0.0f, 0.0f, 0.0f);
    switch (c->kind) {
    case MP_SPHERE:
        p->shapeType = 0x53504852;
        p->shapeRadius = c->a;
        new (p->shape) SphereShape(p, &p->mtx, c->spring, c->friction, c->a, center);
        break;
    case MP_TUBE:
        p->shapeType = 'TUBE';
        p->shapeRadius = sqrt(c->a * c->a + (0.5f * c->b) * (0.5f * c->b));
        new (p->shape) TubeShape(p, &p->mtx, c->spring, c->friction, c->a, 0.5f * c->b - c->a);
        break;
    case MP_HINGED:
        p->shapeType = 'TUBE';
        p->shapeRadius = sqrt(SumSquares(c->a, c->b));
        new (p->shape) TubeShape(p, &p->mtx, c->spring, c->friction, c->a, c->b);
        break;
    case MP_CUBE: {
        f32 h = 0.5f * c->a;
        p->shapeType = 0x53504852;
        p->shapeRadius = h;
        new (p->shape) BoxSphereShape(&p->mtx, &center, p, c->spring, c->friction, 1.0f, h, h, h);
        break;
    }
    default:
        GamePanic("mut_phob: invalid type %d", c->kind);
        break;
    }
    p->shape->SetSurface(c->surf);
    p->b1E9 = c->groundTest;
    p->SetActive(1);
}


// A hinged chunk swings back upright; parked when it is and no car is near.
void SwingMutPhobUpright(MutPhob* p, f32 now) {
    f32 d = PSVECDotProduct((const Vec*)&p->mtx.rot.z, (const Vec*)&p->home.rot.z);
    if (now < p->time + p->maxLife || d < 0.99f ||
        (p->car && PSVECSquareDistance((const Vec*)&p->car->mtx.pos, (const Vec*)&p->home.pos) < (1.0f + p->shapeRadius) * (1.0f + p->shapeRadius))) {
        RVec3 axis;
        PSVECCrossProduct((const Vec*)&p->mtx.rot.z, (const Vec*)&p->home.rot.z, (Vec*)&axis);
        p->vel.Set(0.0f, 0.0f, 0.0f);
        f32 k = d - 0.25f;
        k = (0.0f < k) ? 0.0f : k;
        k = 0.9f + k;
        k = (0.0f > k) ? 0.0f : k;
        p->avel.x *= k;
        p->avel.y *= k;
        p->avel.z *= k;
        TAddSTo(&p->avel, &axis, 0.2f);
        p->mtx.pos = p->home.pos;
        p->CollVolume::Transform();
    } else {
        ResetPhysicsState(p);
    }
}

}  // extern "C"

s32 MutPhob::vf2C(RPacket* p) { return 0; }

void MutPhob::vf30(f32 t, RPacket* a, const RPacket* b, s32* na, s32* nb) {
    *nb = 0;
    *na = 0;
}

s32 MutPhob::vf34(RPacket* p) { return 0; }
