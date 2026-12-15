// Mutable physics objects (0x801D32D0-0x801D4734): the chunks a scripted-object event (soevent) knocks off
// an object. A pool of rigid bodies, each with one inline collision shape (sphere, tube, hinged tube or a
// box bounded by a sphere) set up from a "phob_config" (inline or by name from trk_sobj.val or
// race.res/sobj.val). A chunk lives "max_life" seconds and is then parked below the world (y -1000);
// a hinged chunk instead swings back to its rest pose and is parked once it is upright again and no
// car is touching it. Names are guesses apart from the strings.
// The oldest chunk is reused when the pool is full. Talks to: rigid, collvol, sphcoll, surftype, eve.
#include <string.h>
#include "game/common.h"
#include "game/phystask.h"
#include "game/surftype.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/phobconfig.h"
#include <revolution/MTX/vec.h>
#include <math.h>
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
void SetStaticCollEnabled(void* obj, int enabled);
}


extern f32 gPhysicsTime;    // time
extern f32 gPhysicsTickAlpha;    // tick alpha
extern f32 __float_epsilon[];  // FLT_EPSILON

struct RPacket;
struct BodyDesc;
class CollVolume;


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
    ValMatrix mtx;    // offset 0x0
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
    virtual void FillDrawState(u8* buf);
    virtual s32 GetPacketSize(const RPacket* p);
    virtual void ApplyPackets(f32 t, const RPacket* a, const RPacket* b, s32* na, s32* nb);
    virtual s32 FillPacket(RPacket* p);
    virtual int IsActive(void);
    virtual void OnHit(const RVec3* f, const RVec3* at, int hit_kind, void* c);
    s32 model;        // offset 0x1EC
    s32 mask;         // offset 0x1F0
    ValMatrix home;        // offset 0x1F4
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

s32 gMutPhobCount;  // chunks in the pool
MutPhob* gMutPhobs[64];

extern "C" {

MutPhob* GetFreeOrOldestMutPhob(void);
void PlaceChunkWithSettings(MutPhob* chunk, int model, int mask, const ValMatrix* xf, const RVec3* offset, const PhobConfig* config, void* src);
void ParkMutPhob(MutPhob* chunk);
void InitializePhobShape(MutPhob* chunk, const PhobConfig* config);
void SwingMutPhobUpright(MutPhob* chunk, f32 now);
int ParseMutPhobType(const char* name);

void ClearMutPhobs(void) { gMutPhobCount = 0; }

void MutPhobEnd(void) {}

MutPhob* SpawnMutPhob(int model, int mask, const ValMatrix* xf, const RVec3* offset, const PhobConfig* config, void* src) {
    MutPhob* chunk = GetFreeOrOldestMutPhob();
    PlaceChunkWithSettings(chunk, model, mask, xf, offset, config, src);
    return chunk;
}

void LoadPhobConfig(PhobConfig* config, ValueNode* node) {
    config->maxLife = node->GetFloat("max_life");
    config->mass = node->GetFloat("mass");
    config->mx = node->GetFloat("mx");
    config->my = node->GetFloat("my");
    config->mz = node->GetFloat("mz");
    config->spring = node->GetFloat("spring", 1.5f * (9.81f * config->mass / 0.03f));
    config->friction = node->GetFloat("friction", 1.0f);
    if (node->Has("surf_type")) {
        config->surf = GetSurfaceTypeId(node->GetValue("surf_type"));
    } else {
        config->surf = 100;
    }
    config->groundTest = node->GetBool("ground_test", 1);
    config->effect = node->GetInt("effect_id", -1);
    int kind = ParseMutPhobType(node->GetValue("type"));
    config->kind = kind;
    switch (kind) {
    case MP_SPHERE:
        config->a = node->GetFloat("rad");
        break;
    case MP_TUBE:
        config->a = node->GetFloat("rad");
        config->b = node->GetFloat("len");
        break;
    case MP_HINGED:
        config->a = node->GetFloat("rad");
        config->b = node->GetFloat("hit");
        break;
    case MP_CUBE:
        config->a = node->GetFloat("len");
        break;
    default:
        GamePanic("mut_phob: invalid type %d", kind);
        break;
    }
}

void LoadPhobConfigByName(PhobConfig* config, const char* name) {
    const char* files[2] = {"trk_sobj.val", "race.res/sobj.val"};
    for (u32 i = 0; i < 2; i++) {
        ValueTable* table = (ValueTable*)TryLoadValueTable(files[i]);
        if (table) {
            if (table->HasChild(name)) {
                LoadPhobConfig(config, table->FindChild(name));
                FreeValueTable((ValueTable*)table);
                return;
            }
            FreeValueTable((ValueTable*)table);
        }
    }
    GamePanic("mut_phob: could not find config '%s'", name);
}

// A free chunk, or else the oldest one (parked first).
MutPhob* GetFreeOrOldestMutPhob(void) {
    MutPhob* oldest = 0;
    f32 t = 0.0f;
    for (int i = 0; i < gMutPhobCount; i++) {
        if (!gMutPhobs[i]->IsActive()) {
            return gMutPhobs[i];
        }
        if (!oldest || gMutPhobs[i]->time < t) {
            oldest = gMutPhobs[i];
            t = oldest->time;
        }
    }
    ParkMutPhob(oldest);
    return oldest;
}

}  // extern "C"

int MutPhob::IsActive(void) { return model != -1; }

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
    uses_ground_collision = 1;
    gMutPhobs[gMutPhobCount] = this;
    gMutPhobCount++;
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
    CollVolume::PostUpdate();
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
        ParkMutPhob(this);
        nImp = 0;
    }
}


static inline void LerpMtx(ValMatrix* out, const ValMatrix* a, const ValMatrix* b, f32 t) {
    f32* d = (f32*)out;
    const f32* x = (const f32*)a;
    const f32* y = (const f32*)b;
    for (int i = 0; i < 12; i++, d++, x++, y++) {
        *d = Lerp(*x, *y, t);
    }
}

void MutPhob::FillDrawState(u8* buf) {
    MutPose* p = (MutPose*)(buf + draw_state_offset);
    if ((f32)__fabs(gPhysicsTickAlpha - 1.0f) <= __float_epsilon[0]) {
        p->mtx = world;
    } else {
        ValMatrix m;
        LerpMtx(&m, &prev, &world, gPhysicsTickAlpha);
        p->mtx = m;
    }
    p->hint = hint[0];
    p->model = model;
    p->mask = mask;
    p->unk3C = 0;
}

void MutPhob::OnHit(const RVec3* f, const RVec3* at, int hit_kind, void* c) {
    RigidBody::OnHit(f, at, hit_kind, c);
    RigidBody* o = (RigidBody*)c;
    if (effect > 0 && o) {
        HitMsg m;
        m.pos = *at;
        m.vel = o->vel;
        m.surf = o->hint[0];
        m.effect = effect;
        AppendPhysMsg(10, &m, 0x20);
    }
    if (kind == MP_HINGED && car != o && o && IsCar(o)) {
        car = o;
        SetActive(0);
    }
}

extern "C" {

// Places chunk 'p' at 'xf' with the settings in 'c'.
void PlaceChunkWithSettings(MutPhob* chunk, int model, int mask, const ValMatrix* xf, const RVec3* offset, const PhobConfig* config, void* src) {
    chunk->model = model;
    chunk->mask = mask;
    chunk->home = *xf;
    chunk->time = gPhysicsTime;
    chunk->src = src;
    chunk->car = 0;
    chunk->kind = config->kind;
    chunk->maxLife = config->maxLife;
    chunk->effect = config->effect;
    chunk->SetMass(config->mass, config->mx, config->my, config->mz);
    InitializePhobShape(chunk, config);
    chunk->offset = *offset;
    chunk->CollVolume::PostUpdate();
    chunk->mtx = *xf;
    chunk->CollVolume::Transform();
}

// Parks chunk 'p' below the world.
void ParkMutPhob(MutPhob* chunk) {
    if (chunk->kind == MP_HINGED && chunk->src) {
        SetStaticCollEnabled(chunk->src, 1);
    }
    chunk->home.pos.z = 0.0f;
    chunk->vel.Set(0.0f, 0.0f, 0.0f);
    chunk->avel.Set(0.0f, 0.0f, 0.0f);
    chunk->force.Set(0.0f, 0.0f, 0.0f);
    chunk->torque.Set(0.0f, 0.0f, 0.0f);
    chunk->accel.Set(0.0f, 0.0f, 0.0f);
    chunk->aaccel.Set(0.0f, 0.0f, 0.0f);
    chunk->home.rot.x.Set(1.0f, 0.0f, 0.0f);
    chunk->home.rot.y.Set(0.0f, 1.0f, 0.0f);
    chunk->home.rot.z.Set(0.0f, 0.0f, 1.0f);
    chunk->home.pos.Set(0.0f, -1000.0f, 0.0f);
    chunk->offset = RVec3(0.0f, 0.0f, 0.0f);
    chunk->CollVolume::PostUpdate();
    chunk->mtx = chunk->home;
    chunk->CollVolume::Transform();
    chunk->SetActive(0);
    chunk->model = -1;
}

// Sets up the chunk's collision shape.
void InitializePhobShape(MutPhob* chunk, const PhobConfig* config) {
    RVec3 center(0.0f, 0.0f, 0.0f);
    switch (config->kind) {
    case MP_SPHERE:
        chunk->shapeType = 0x53504852;
        chunk->shapeRadius = config->a;
        new (chunk->shape) SphereShape(chunk, &chunk->mtx, config->spring, config->friction, config->a, center);
        break;
    case MP_TUBE:
        chunk->shapeType = 'TUBE';
        chunk->shapeRadius = sqrt(config->a * config->a + (0.5f * config->b) * (0.5f * config->b));
        new (chunk->shape) TubeShape(chunk, &chunk->mtx, config->spring, config->friction, config->a, 0.5f * config->b - config->a);
        break;
    case MP_HINGED:
        chunk->shapeType = 'TUBE';
        chunk->shapeRadius = sqrt(Sq(config->a) + Sq(config->b));
        new (chunk->shape) TubeShape(chunk, &chunk->mtx, config->spring, config->friction, config->a, config->b);
        break;
    case MP_CUBE: {
        f32 h = 0.5f * config->a;
        chunk->shapeType = 0x53504852;
        chunk->shapeRadius = h;
        new (chunk->shape) BoxSphereShape(&chunk->mtx, &center, chunk, config->spring, config->friction, 1.0f, h, h, h);
        break;
    }
    default:
        GamePanic("mut_phob: invalid type %d", config->kind);
        break;
    }
    chunk->shape->SetSurface(config->surf);
    chunk->ground_collision_enabled = config->groundTest;
    chunk->SetActive(1);
}


// A hinged chunk swings back upright; parked when it is and no car is near.
void SwingMutPhobUpright(MutPhob* chunk, f32 now) {
    f32 d = PSVECDotProduct(&chunk->mtx.rot.z, &chunk->home.rot.z);
    if (now < chunk->time + chunk->maxLife || d < 0.99f ||
        (chunk->car && PSVECSquareDistance(&chunk->car->mtx.pos, &chunk->home.pos) < (1.0f + chunk->shapeRadius) * (1.0f + chunk->shapeRadius))) {
        RVec3 axis;
        PSVECCrossProduct(&chunk->mtx.rot.z, &chunk->home.rot.z, &axis);
        chunk->vel.Set(0.0f, 0.0f, 0.0f);
        f32 k = d - 0.25f;
        k = (0.0f < k) ? 0.0f : k;
        k = 0.9f + k;
        k = (0.0f > k) ? 0.0f : k;
        chunk->avel.x *= k;
        chunk->avel.y *= k;
        chunk->avel.z *= k;
        TAddSTo(&chunk->avel, &axis, 0.2f);
        chunk->mtx.pos = chunk->home.pos;
        chunk->CollVolume::Transform();
    } else {
        ParkMutPhob(chunk);
    }
}

}  // extern "C"

s32 MutPhob::GetPacketSize(const RPacket* p) { return 0; }

void MutPhob::ApplyPackets(f32 t, const RPacket* a, const RPacket* b, s32* na, s32* nb) {
    *nb = 0;
    *na = 0;
}

s32 MutPhob::FillPacket(RPacket* p) { return 0; }
