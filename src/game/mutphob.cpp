// Mutable physics objects: the chunks a scripted-object event (soevent) knocks off an object. None is placed in the
// US game: the only spawner, soevent.cpp's SpawnEventChunks, never runs (no US solid has an event id above 0), so
// the 64 'MUTP' bodies stay below the world, where Reset puts them. A pool of rigid bodies, each with one inline
// collision shape (sphere, tube, hinged tube or a box bounded by a sphere) set up from a "phob_config" (inline or by
// name from trk_sobj.val or race.res/sobj.val). A chunk lives "max_life" seconds and is then parked below the world
// (y -1000). A hinged chunk is the object itself bending and springing back (the shrubs and trees in
// race.res/sobj.val, which no "phob_config" key names, so they are never even loaded): it swings back to its rest
// pose and is parked once max_life has passed, it is upright again, and the car that hit it, if any, has moved away.
// The oldest chunk is reused when the pool is full.
// Talks to: soevent (its caller), phystask, rigid, collvol, sphcoll, surftype.
#include "game/sphcoll.h"
#include "game/physics.h"
#include <string.h>
#include "game/common.h"
#include "game/partemit.h"
#include "game/phystask.h"
#include "game/surftype.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/phobconfig.h"
#include <revolution/MTX/vec.h>
#include <math.h>
#include "game/collshape.h"
#include "game/rvec.h"
#include "game/rmtx.h"
#include "game/collvol.h"
#include "game/rigid.h"
#include "game/shapes.h"
#include "game/mathutil.h"

struct RPacket;
struct BodyDesc;
class CollVolume;

enum {
    MP_SPHERE,
    MP_TUBE,
    MP_HINGED,
    MP_CUBE,
};

// The render state, written at the body's offset in the frame buffer.
struct MutPose : PhobPose {
    // The chunk's model, -1 while parked.
    s32 model;   // offset 0x34
    // Model mask from the data's "mask" entry (ParseHexMask), -1 while parked.
    s32 mask;    // offset 0x38
    // Always written 0.
    s32 color;   // offset 0x3C
};

#include "game/mutphob.h"
#include "game/vec3_inl.h"
#include "game/physmsg.h"

s32 gMutPhobCount;  // chunks in the pool
MutPhob* gMutPhobs[64];

MutPhob* GetFreeOrOldestMutPhob(void);
int ParseMutPhobType(const char* name);

// Empties the mutable physics object list by resetting its count without clearing the pointer array.
void ClearMutPhobs(void) { gMutPhobCount = 0; }

// Empty physics shutdown hook after morph groups unload. Startup resets the mutable object count.
void MutPhobEnd(void) {}

// Unused: its only caller, soevent.cpp's SpawnEventChunks, never runs (no US solid has an event id above 0). Places a
// free MutPhob or reuses the oldest one after parking it, then returns the placed chunk.
MutPhob* SpawnMutPhob(int model, int mask, const ValMatrix* xf, const RVec3* offset, const PhobConfig* config,
                      StaticCollObject* src) {
    MutPhob* chunk = GetFreeOrOldestMutPhob();
    chunk->Place(model, mask, xf, offset, config, src);
    return chunk;
}

// Reads a chunk's settings: max_life, mass and mx/my/mz, spring (default 1.5 * 9.81 * mass / 0.03), friction,
// surf_type (default 100), ground_test, effect_id and the shape type with its size keys (rad for sphere, tube and
// hinged; len for tube and cube; hit for hinged).
void LoadPhobConfig(PhobConfig* config, ValueNode* node) {
    config->maxLife = node->GetFloat("max_life");
    config->mass = node->GetFloat("mass");
    config->mx = node->GetFloat("mx");
    config->my = node->GetFloat("my");
    config->mz = node->GetFloat("mz");
    config->spring = node->GetFloat("spring", 1.5f * (kGravity * config->mass / 0.03f));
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

// Unused: no shipped spawn has a "phob_config" key, so ParseSpawnConfig never calls it. Looks the named config up in
// trk_sobj.val, then race.res/sobj.val; a missing name is a fatal error.
void LoadPhobConfigByName(PhobConfig* config, const char* name) {
    const char* files[2] = {"trk_sobj.val", "race.res/sobj.val"};
    for (u32 i = 0; i < 2; i++) {
        ValueTable* table = TryLoadValueTable(files[i]);
        if (table) {
            if (table->HasChild(name)) {
                LoadPhobConfig(config, table->FindChild(name));
                FreeValueTable(table);
                return;
            }
            FreeValueTable(table);
        }
    }
    GamePanic("mut_phob: could not find config '%s'", name);
}

// Unused: only SpawnMutPhob calls it (never in the US). A free chunk, or else the oldest one (parked first).
MutPhob* GetFreeOrOldestMutPhob(void) {
    MutPhob* oldest = 0;
    f32 t = 0.0f;
    for (int i = 0; i < gMutPhobCount; i++) {
        if (!gMutPhobs[i]->IsActive()) {
            return gMutPhobs[i];
        }
        if (!oldest || gMutPhobs[i]->spawnTime < t) {
            oldest = gMutPhobs[i];
            t = oldest->spawnTime;
        }
    }
    oldest->Park();
    return oldest;
}

struct MutKind {
    const char* name;
    s32 kind;
};

// "sphere", "tube", "hinged" or "cube", ignoring case; anything else is a fatal error.
int ParseMutPhobType(const char* name) {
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

// Clears the collision shape counts and resets the radius to zero.
MutPhob::~MutPhob(void) {
    nSub = 0;
    SetActive(0);
    radius = 0.0f;
}

#ifdef __MWERKS__  // the Wii size: shapeBuf holds a SphereShape exactly; the pointers make it larger on a 64-bit PC
typedef char SphereShapeFillsShapeBuf[(sizeof(SphereShape) == 0x54) ? 1 : -1];
#endif

// Initializes the rigid body, constructs its unit sphere shape in
// shapeBuf, enables ground collision and registers this chunk.
void MutPhob::Init(BodyDesc* d) {
    RigidBody::Init(d);
    shape = (CollShape*)shapeBuf;
    new (shape) SphereShape(this, &mtx, 1.0f, 1.0f, 1.0f, RVec3(0.0f, 0.0f, 0.0f));
    AddShape(shape);
    uses_ground_collision = 1;
    gMutPhobs[gMutPhobCount] = this;
    gMutPhobCount++;
}

// Parks the chunk with no model at (0, -1000, 0) and its collision shape off.
void MutPhob::Reset(void) {
    model = -1;
    mask = -1;
    spawnTime = 0.0f;
    src = 0;
    car = 0;
    shapeType = 0;
    SetActive(1);
    new (shape) SphereShape(this, &mtx, 1.0f, 1.0f, 1.0f, RVec3(0.0f, 0.0f, 0.0f));
    SetActive(0);
    home.Identity();
    home.pos.Set(0.0f, -1000.0f, 0.0f);
    offset = RVec3(0.0f, 0.0f, 0.0f);
    CollVolume::PostUpdate();
    mtx = home;
    CollVolume::Transform();
    RigidBody::Reset();
}

// Unused: only active phobs are stepped (CollectActivePhobs), and a chunk is active only once Place gives it a model,
// which never happens in the US. A hinged chunk swings upright. Others step the body, slowing velocity and spin by a
// factor of 1 - 0.01 * 0.016683351 each step, until maxLife has passed and then are parked.
void MutPhob::Update(void) {
    f32 now = gPhysicsTime;
    if (kind == MP_HINGED) {
        RigidBody::Update();
        SwingUpright(now);
    } else if (now < spawnTime + maxLife) {
        RigidBody::Update();
        ScaleVector(&vel, vel, 1.0f - 0.01f * kFrameTime);
        ScaleVector(&avel, avel, 1.0f - 0.01f * kFrameTime);
    } else {
        Park();
        nImp = 0;
    }
}

// Blends all twelve components of the previous and current matrices for MutPhob::FillDrawState.
static inline void LerpMtx(ValMatrix* out, const ValMatrix* a, const ValMatrix* b, f32 t) {
    f32* d = (f32*)out;
    const f32* x = (const f32*)a;
    const f32* y = (const f32*)b;
    for (int i = 0; i < 12; i++, d++, x++, y++) {
        *d = Lerp(*x, *y, t);
    }
}

// Writes the chunk's matrix (interpolated between the previous and current by the tick alpha), model and mask into
// the draw state.
void MutPhob::FillDrawState(u8* buf) {
    MutPose* p = (MutPose*)(buf + draw_state_offset);
    if ((f32)__fabs(gPhysicsTickAlpha - 1.0f) <= FLT_EPSILON) {
        p->mtx = world;
    } else {
        ValMatrix m;
        LerpMtx(&m, &prev, &world, gPhysicsTickAlpha);
        p->mtx = m;
    }
    p->hint = hint[0];
    p->model = model;
    p->mask = mask;
    p->color = 0;
}

// Unused: a chunk is hit only by SpawnEventChunks or through its shape, which Reset turns off and only InitializeShape
// (from Place) turns on; no chunk is placed in the US. Sends a spawn message for the chunk's effect (when it has one)
// at the hit, when another body hit it, with that body's velocity and hint. A hinged chunk hit by a different car
// remembers that car and turns its collision shape off, so the car drives through; the chunk stays in use.
void MutPhob::OnHit(const RVec3* f, const RVec3* at, int surface, void* other) {
    RigidBody::OnHit(f, at, surface, other);
    RigidBody* o = (RigidBody*)other;
    if (effect > 0 && o) {
        Spawn m;
        m.pos = *at;
        m.vel = o->vel;
        m.slot = o->hint[0];
        m.id = effect;
        AppendPhysMsg(kPhysMsgEmitterSpawn, &m, sizeof(m));
    }
    if (kind == MP_HINGED && car != o && o && IsCar(o)) {
        car = o;
        SetActive(0);
    }
}

// Unused: only SpawnMutPhob calls it (never in the US). Places the chunk at 'xf' with the settings in 'config'.
void MutPhob::Place(int model_id, int model_mask, const ValMatrix* xf, const RVec3* off, const PhobConfig* config,
                    StaticCollObject* source) {
    model = model_id;
    mask = model_mask;
    home = *xf;
    spawnTime = gPhysicsTime;
    src = source;
    car = 0;
    kind = config->kind;
    maxLife = config->maxLife;
    effect = config->effect;
    SetMass(config->mass, config->mx, config->my, config->mz);
    InitializeShape(config);
    offset = *off;
    CollVolume::PostUpdate();
    mtx = *xf;
    CollVolume::Transform();
}

// Unused: its callers never run in the US (GetFreeOrOldestMutPhob, from SpawnMutPhob; Update and SwingUpright, on
// placed chunks). Parks the chunk below the world. A hinged chunk first turns its scripted object back on (shown and
// solid).
void MutPhob::Park(void) {
    if (kind == MP_HINGED && src) {
        SetStaticCollEnabled(src, 1);
    }
    vel.Set(0.0f, 0.0f, 0.0f);
    avel.Set(0.0f, 0.0f, 0.0f);
    force.Set(0.0f, 0.0f, 0.0f);
    torque.Set(0.0f, 0.0f, 0.0f);
    accel.Set(0.0f, 0.0f, 0.0f);
    aaccel.Set(0.0f, 0.0f, 0.0f);
    home.Identity();
    home.pos.Set(0.0f, -1000.0f, 0.0f);
    offset = RVec3(0.0f, 0.0f, 0.0f);
    CollVolume::PostUpdate();
    mtx = home;
    CollVolume::Transform();
    SetActive(0);
    model = -1;
}

// Unused: only Place calls it (never in the US). Sets up the chunk's collision shape.
void MutPhob::InitializeShape(const PhobConfig* config) {
    RVec3 center(0.0f, 0.0f, 0.0f);
    switch (config->kind) {
    case MP_SPHERE:
        shapeType = 'SPHR';
        shapeRadius = config->a;
        new (shape) SphereShape(this, &mtx, config->spring, config->friction, config->a, center);
        break;
    case MP_TUBE:
        shapeType = 'TUBE';
        shapeRadius = sqrt(config->a * config->a + (0.5f * config->b) * (0.5f * config->b));
        new (shape)
            TubeShape(this, &mtx, config->spring, config->friction, config->a, 0.5f * config->b - config->a);
        break;
    case MP_HINGED:
        shapeType = 'TUBE';
        shapeRadius = sqrt(Sq(config->a) + Sq(config->b));
        new (shape) TubeShape(this, &mtx, config->spring, config->friction, config->a, config->b);
        break;
    case MP_CUBE: {
        // A BoxSphereShape is 0xC4 bytes, so on the Wii it runs past shapeBuf and the object; no shipped chunk is a
        // cube. BoxSphereShape takes full sizes, so the box is len/2 a side.
        f32 side = 0.5f * config->a;
        shapeType = 'SPHR';
        shapeRadius = side;
        new (shape) BoxSphereShape(&mtx, &center, this, config->spring, config->friction, 1.0f, side, side, side);
        break;
    }
    default:
        GamePanic("mut_phob: invalid type %d", config->kind);
        break;
    }
    shape->SetSurface(config->surf);
    ground_collision_enabled = config->groundTest;
    SetActive(1);
}

// Unused: only Update calls it, for a placed hinged chunk (none in the US). A hinged chunk swings back upright. It is
// parked once max_life has passed, it is upright again (z dot at least 0.99), and the car that hit it, if any, is more
// than 1 + shapeRadius from home.
void MutPhob::SwingUpright(f32 now) {
    f32 d = PSVECDotProduct(&mtx.rot.z, &home.rot.z);
    if (now < spawnTime + maxLife || d < 0.99f ||
        (car && PSVECSquareDistance(&car->mtx.pos, &home.pos) < (1.0f + shapeRadius) * (1.0f + shapeRadius))) {
        RVec3 axis;
        PSVECCrossProduct(&mtx.rot.z, &home.rot.z, &axis);
        vel.Set(0.0f, 0.0f, 0.0f);
        f32 k = MaxF(0.0f, 0.9f + MinF(0.0f, d - 0.25f));
        ScaleVector(&avel, avel, k);
        AddScaledVec3(&avel, avel, axis, 0.2f);
        mtx.pos = home.pos;
        CollVolume::Transform();
    } else {
        Park();
    }
}

// MutPhob sends no replay packets (sizes 0).
s32 MutPhob::GetPacketSize(const RPacket* p) { return 0; }

// Unused packet playback hook. Reports zero bytes for both packets without reading either.
void MutPhob::ApplyPackets(const RPacket* a, const RPacket* b, f32 t, s32* na, s32* nb) {
    *nb = 0;
    *na = 0;
}

// Unused packet slot. Reports zero bytes without writing to the packet.
s32 MutPhob::FillPacket(RPacket* p) { return 0; }
