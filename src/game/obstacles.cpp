// Track obstacles (0x801A9660-0x801ADB44): the obstacle factory ("fencepst", "obst", "DynamicObstacle"),
// static and dynamic obstacle rigid bodies, the extents/plane/polyvol/pmshvol readers and the
// fence-pole binding ("fencepole: binding to %p"). Some names are descriptive.
// Talks to: rigid, corners, sphcoll, carlisten, pathman, model.
#include "game/rigid.h"
#include "game/vecmul.h"
#include "game/common.h"

#include "game/phystask.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/units.h"
#include <revolution/MTX/vec.h>
#include "game/collshape.h"
#include "game/rvec.h"
#include "game/corner.h"

#include "game/rmtx.h"
#include "game/collvol.h"

#include "game/carbody.h"
#include "game/shapes.h"
#include "game/hitch.h"
#include <string.h>
#include "game/mathutil.h"
#include "game/psys.h"
#include "game/tscale.h"
#include <math.h>
#include "game/lerpmtx.h"
#include "game/jointdata.h"
#include "game/obstshape.h"


class VO {
public:
    virtual void v08(void);
    virtual void v0C(void);
    virtual void v10(void);
    virtual void v14(void);
    virtual void v18(const char* a, const char* b);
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
    virtual void v48(const f32* push, const f32* at, int force, int flags);
};

extern s32 gPhysicsFrame;


// A visitor called for each obstacle in a linked chain.

namespace {
class VVisit;
}

struct BodyDesc;
struct CollShape;
struct ObDesc;

struct RPacket;

namespace {
class Obstacle;
}
extern "C" void InitializeObstacleData(Obstacle* ob);

namespace {

/* Class name unproven */
// The interface a dynamic (networked, movable) obstacle exposes to its owner, at 0x23C.
class DynamicLink {
public:
    virtual u32 Owner(void) = 0;                                                        // 0x08
    virtual void Describe(void) = 0;                                                    // 0x0C
    virtual RVec3* Position(void) = 0;                                                  // 0x10
    virtual RVec3* Velocity(void) = 0;                                                  // 0x14
    virtual s32 PartId(void) = 0;                                                       // 0x18
    virtual u8 IsAsleep(void) = 0;                                                      // 0x1C
    virtual void SetAwake(int on) = 0;                                                  // 0x20
    virtual void Push(f32* v, f32* off) = 0;                                            // 0x24
    virtual void SetState(const ValMatrix* pose, const RVec3& v, const RVec3& w) = 0;  // 0x28
    virtual void Rest(void) = 0;                                                        // 0x2C
    u32 owner;  // offset 0x4
};

// A visitor called for each obstacle in a linked chain.
class VVisit {
public:
    virtual void Visit(Obstacle* o) = 0;
};


/* Class name unproven */
// A rigid body with no network state: the packet slots report nothing.
class ObstacleBody : public RigidBody {
public:
    ObstacleBody(void) {}
    virtual ~ObstacleBody(void) {}
    virtual s32 GetPacketSize(const RPacket* p) { return 0; }
    virtual void ApplyPackets(f32 t, const RPacket* a, const RPacket* b, s32* na, s32* nb) {
        *nb = 0;
        *na = 0;
    }
    virtual s32 FillPacket(RPacket* p) { return 0; }
};

// A track obstacle ("obst"): a sleeping rigid body that wakes when hit, optionally linked in a chain.
class Obstacle : public ObstacleBody {
public:
    Obstacle(void);
    virtual void Init(BodyDesc* d);
    virtual ~Obstacle(void);
    virtual void Reset(void);
    virtual void Update(void);
    virtual void PostUpdate(void);
    virtual int IsActive(void) { return asleep; }
    virtual void OnHit(const RVec3* v, const RVec3* at, int force, void* extra);
    ValMatrix restPose;      // offset 0x1EC
    f32 sleepTime;      // offset 0x21C
    u8 asleep;          // offset 0x220
    u8 hold_rest_pose;            // offset 0x221
    u8 path_driven;            // offset 0x222
    u8 chainArmed;      // offset 0x223
    Obstacle* chain;    // offset 0x224
    RVec3 hitOffset;    // offset 0x228
    u8 upright;            // offset 0x234
    u8 report_hit_point;            // offset 0x235
    f32 spin_friction_limit;           // offset 0x238
};

/* Class name unproven */
// A fence pole ("fencepst"): an obstacle tied to its neighbour by a rope cloth.
class FencePole : public Obstacle {
public:
    FencePole(void);
    virtual void Init(BodyDesc* d);
    virtual ~FencePole(void);
    virtual void Reset(void);
    virtual void Update(void);
    virtual void FillDrawState(u8* buf);
    FencePole* prev;    // offset 0x23C
    u32 ragdoll_shape;           // offset 0x240
    RVec3 anchor;       // offset 0x244
    s32 index;          // offset 0x250
    s32 ropeIndex;      // offset 0x254
};

/* Class name unproven */
// A visitor that hits the obstacles of a chain (an abstract step between VVisit and HitVisit).
class HitVisitBase : public VVisit {};

/* Class name unproven */
// Wakes each obstacle of a chain.
class WakeVisit : public VVisit {
public:
    virtual void Visit(Obstacle* obstacle) { InitializeObstacleData(obstacle); }
};

}  // namespace

extern "C" {
s32 CreatePSysObj(int nPart, int nStick, int nAnchor);  // ppsys.cpp: new PSysObj
void NotifyAllListeners(DynamicLink* p);
void NotifyObstacleImpulse(DynamicLink* p, int a);
void DeletePSysObj(u8* sys);
void InitializeObstacleData(Obstacle* ob);
void VisitObstacleChain(Obstacle* ob, VVisit* visitor);
void SampleFenceRopePoints(void);
void NotifyObstacleHitByCar(DynamicLink* p, s32 id);
}

void operator delete(void* p);
void* operator new(unsigned long n, const char* tag);

FencePole* gFencePoles[64];

extern f32 gPhysicsTime;

Obstacle* gLastChainedObstacle;
s32 gLastObstacleChainGroup;
s32 gFencePoleCount;
s32 gFenceRopeSystem;


// An obstacle placement record (the ".obs" entry the factory is given).
struct ObDesc {
    u8 pad0[0x8];
    f32 mass;          // offset 0x8
    u8 padC[0xC];
    ValMatrix mtx;          // offset 0x18
    s32 kind;          // offset 0x48, surface kind of the collision shape
    f32 skin;          // offset 0x4C
    s32 type;          // offset 0x50
    u32 flags;         // offset 0x54
    f32 a, b;          // offset 0x58 shape sizes (meaning varies by type)
    union {
        struct {
            f32 c, d, e;  // offset 0x60
        };
        PlainRVec3 centre;  // offset 0x60: the corner ball's centre (type 21)
    };
    f32 f, g;          // offset 0x6C
    u8 pad74[0xC];
    ValueNode* extra;  // offset 0x80
};

extern "C" {

ObDesc* GetCurrentPhobMsg(void);
Obstacle* CreateDynamicObstacle(void);

// Creates the obstacle object for the current track's obstacle type.
Obstacle* CreateTrackObstacle(void) {
    switch (GetCurrentPhobMsg()->type) {
    case kObstWobble:
        return new ("fencepst") FencePole;
    case kObstDoBall:
    case kObstDoTube:
    case kObstCornerBall:
        return CreateDynamicObstacle();
    case kObstWall:
    case kObstRing:
    case kObstSoBall:
    case kObstSoWall:
    case kObstStaticSphere:
    case kObstSoTube:
        GamePanic("obstacle: tried to create an Obstacle intended only for the SOL");
        return 0;
    default:
        return new ("obst") Obstacle;
    }
}

}  // extern "C"

Obstacle::Obstacle(void) {}


extern "C" {

// Puts a contact corner at each of the eight corners of a box with half extents (x, y, z).
void CreateBoxCollisionCorners(RigidBody* body, f32 x, f32 y, f32 z, f32 spring) {
    AddBodyCorner(body, RVec3(-x, y, -z), spring);
    AddBodyCorner(body, RVec3(x, y, -z), spring);
    AddBodyCorner(body, RVec3(-x, y, z), spring);
    AddBodyCorner(body, RVec3(x, y, z), spring);
    AddBodyCorner(body, RVec3(-x, -y, -z), spring);
    AddBodyCorner(body, RVec3(x, -y, -z), spring);
    AddBodyCorner(body, RVec3(-x, -y, z), spring);
    AddBodyCorner(body, RVec3(x, -y, z), spring);
}

}  // extern "C"


// A bounding plane of a polygon volume: normal and offset.
struct ObPlane {
    f32 x, y, z, d;
};

extern f32 __float_epsilon[];      // FLT_EPSILON

// The other sphcoll shapes built here, likewise declared as far as their construction needs.
struct PolyPlane;
extern "C" {
ModelData* LoadModelInfo(const char* name);
void ReleaseModelInfo(ModelData* model);
void RegisterPathClient(Obstacle* ob, const char* id, const char* path);
}


static inline f32 ObAbsDiff(f32 a, f32 b) { return (f32)__fabs(a - b); }

// The frame (pose matrix) a body's collision shapes hang off.
static inline const ValMatrix* ObFrameOf(const CollVolume* volume) { return &volume->mtx; }


// out = v carried into the world by m.
static inline void ToWorld(ValVec3* out, const ValMatrix* m, const ValVec3* v) {
    RotateVector(out, (const f32*)m, v);
    out->x += m->pos.x;
    out->y += m->pos.y;
    out->z += m->pos.z;
}

// Builds an obstacle's body from its placement record: rigid body, pose, mass-derived spring, then the contact
// corners and collision shape for its type (ball, boxes, post, wall, horse, cone, barrel, wedge, poly volume,
// barrier, tube, mesh corners), the shared surface kind, corner friction, the linked obstacle chain and its path.
void Obstacle::Init(BodyDesc* d) {
    f32 cs;
    RVec3 origin;
    CollShape* shape;
    int corners;
    const char* path;
    const char* id;
    f32 k;
    f32 spring;
    f32 skin;
    ObDesc* const q = (ObDesc*)d;
    RigidBody::Init(d);
    this->hold_rest_pose = 0;
    this->asleep = 1;
    this->path_driven = 0;
    this->sleepTime = 0.0f;
    this->chainArmed = 1;
    this->chain = 0;
    this->hitOffset.x = 0.0f;
    this->hitOffset.y = 0.0f;
    this->hitOffset.z = 0.0f;
    this->report_hit_point = 0;
    this->upright = 0;
    this->spin_friction_limit = 0.0f;
    InitializeObstacleData(this);
    mtx = q->mtx;
    CollVolume::Transform();
    offset = RVec3(0.0f, 0.0f, 0.0f);
    CollVolume::PostUpdate();
    shape = 0;
    corners = 1;
    k = 1.5f * (9.81f * q->mass / 0.03f);
    skin = q->skin;
    origin.x = 0.0f;
    origin.y = 0.0f;
    origin.z = 0.0f;
    spring = 0.4f * k;
    s32 kind = q->kind;
    switch (q->type) {
    case 0:
    case 17:
        shape = new ("ball:ball-volume") SphereShape(this, ObFrameOf(this), k, skin, q->a, origin);
        corners = 1;
        break;
    case 1:
    case 2: {
        f32 x = q->a;
        f32 y = q->b;
        f32 z = q->c;
        CreateBoxCollisionCorners(this, x / 2.0f, y / 2.0f, z / 2.0f, spring);
        if (q->type == 1) {
            shape = new ("box1:box-volume") BoxShape(this, ObFrameOf(this), k, skin, x / 2.0f, y / 2.0f, z / 2.0f);
            corners = 0;
        } else {
            f32 r = (z + (y + x)) / 3.0f / 2.0f;
            shape = new ("box2:ball-volume") SphereShape(this, ObFrameOf(this), k, skin, r, origin);
            corners = 0;
        }
        break;
    }
    case 7:
        shape = new ("obstacle-post:tube") TubeShape(this, ObFrameOf(this), 437992.1f, 0.8f, q->a, q->b);
        this->hold_rest_pose = 1;
        corners = 0;
        break;
    case 12: {
        shape = new ("obstacle-wall:box") OrientedBoxShape(&mtx, RVec3(0.0f, 0.5f * q->b, 0.0f), this, 50000.0f, 0.2f,
                                                          q->a, 0.5f * q->b, q->a);
        kind = 110;
        corners = 0;
        break;
    }
    case 8: {
        RVec3 c;
        c = RVec3(q->b / 2.0f, -q->a / 2.0f, q->c / 2.0f);
        AddBodyCorner(this, c, spring);
        c.z *= (-1.0f);
        AddBodyCorner(this, c, spring);
        c.x *= (-1.0f);
        AddBodyCorner(this, c, spring);
        c.z *= (-1.0f);
        AddBodyCorner(this, c, spring);
        c = RVec3(0.0762f, q->a / 2.0f, q->c / 2.0f);
        AddBodyCorner(this, c, spring);
        c.z *= (-1.0f);
        AddBodyCorner(this, c, spring);
        c.x *= (-1.0f);
        AddBodyCorner(this, c, spring);
        c.z *= (-1.0f);
        AddBodyCorner(this, c, spring);
        shape = (CollShape*)new ("horse-volume") SphereGroup(&mtx, this);
        f32 r = q->a / 2.0f;
        AddSpherePart(shape, RVec3(0.0f, 0.0f, -(q->c / 2.0f - r)),
                    RVec3(1.0f, 1.0f, 1.0f), r, k, skin, 1.0f, 0.0f);
        AddSpherePart(shape, RVec3(0.0f, 0.0f, q->c / 2.0f - r),
                    RVec3(1.0f, 1.0f, 1.0f), r, k, skin, 1.0f, 0.0f);
        CollShape* box = (CollShape*)new ("horse-box") OrientedBoxShape(&mtx, origin, this, k, skin, 0.3f, 0.3f, 0.3f);
        SetSphereGroupBox(shape, box);
        corners = 0;
        break;
    }
    case 4: {
        f32 w = q->b;
        f32 h = q->c;
        f32 r = q->a / 2.0f;
        ValVec3 start;
        start.x = q->a;
        start.z = q->a;
        start.y = -h / 2.0f;
        ValVec3 v = start;
        AddBodyCorner(this, v, spring);
        f32 m[9];
        cs = cos(1.5707964f);
        f32 sn = sin(1.5707964f);
        m[0] = cs;
        m[1] = 0.0f;
        m[2] = -sn;
        m[3] = 0.0f;
        m[4] = 1.0f;
        m[5] = 0.0f;
        m[6] = sn;
        m[7] = 0.0f;
        m[8] = cs;
        RotateVector(&v, &m[0], &v);
        AddBodyCorner(this, v, spring);
        RotateVector(&v, &m[0], &v);
        AddBodyCorner(this, v, spring);
        RotateVector(&v, &m[0], &v);
        AddBodyCorner(this, v, spring);
        AddBodyCorner(this, RVec3(-w, h / 2.0f, -w), spring);
        AddBodyCorner(this, RVec3(w, h / 2.0f, -w), spring);
        AddBodyCorner(this, RVec3(-w, h / 2.0f, w), spring);
        AddBodyCorner(this, RVec3(w, h / 2.0f, w), spring);
        shape = new ("cone:ball-volume") SphereShape(this, ObFrameOf(this), k, skin, r, origin);
        corners = 0;
        break;
    }
    case 5:
        CreateBoxCollisionCorners(this, q->a, q->b / 2.0f, q->a, spring);
        shape = new ("barrel:flat-volume") FlatSphereShape(this, ObFrameOf(this), k, skin, q->a, q->b / 2.0f, origin);
        corners = 0;
        break;
    case 3: {
        f32 x = q->a;
        f32 y = q->b;
        f32 z = q->c;
        f32 r = y / 2.0f;
        AddBodyCorner(this, RVec3(-x / 2.0f, -y / 2.0f, -z / 2.0f), spring);
        AddBodyCorner(this, RVec3(x / 2.0f, -y / 2.0f, -z / 2.0f), spring);
        AddBodyCorner(this, RVec3(-x / 2.0f, -y / 2.0f, z / 2.0f), spring);
        AddBodyCorner(this, RVec3(x / 2.0f, -y / 2.0f, z / 2.0f), spring);
        AddBodyCorner(this, RVec3(0.0f, y / 2.0f, -z / 2.0f), spring);
        AddBodyCorner(this, RVec3(0.0f, y / 2.0f, z / 2.0f), spring);
        shape = new ("wedge:ball-volume") SphereShape(this, ObFrameOf(this), k, skin, r, origin);
        corners = 0;
        break;
    }
    case 10: {
        ObPlane* out;
        ValueTable* table;
        int n;
        int i;
        ValueNode* node;
        ValueNode* ext;
        ObPlane pl[8];
        table = LoadValueTable((const char*)&q->a);
        n = 0;
        ext = table->FindChild("extents");
        RVec3 lo = ext->GetVec3("min");
        RVec3 hi = ext->GetVec3("max");
        out = pl;
        for (i = 0; (node = table->GetChild(i)) != 0; i++) {
            if (strcmp(node->GetName(), "plane") == 0) {
                ValVec3 nv = node->GetVec3("n");
                f32 d = node->GetFloat("k");
                out->x = nv.x;
                out->y = nv.y;
                out->z = nv.z;
                out->d = d;
                n++;
                out++;
            }
        }
        FreeValueTable(table);
        shape = (CollShape*)new ("polyvol") PolyShape(&mtx, (const PolyPlane*)pl, n, &lo, &hi, k, skin);
        this->hold_rest_pose = 1;
        corners = 0;
        break;
    }
    case 20: {
        shape = (CollShape*)new ("pmshvol") MeshShape(&mtx, (const char*)&q->a, this);
        this->hold_rest_pose = 1;
        corners = 0;
        break;
    }
    case 11: {
        f32 hx = (q->b - q->a) / 2.0f;
        f32 hy = (q->d - q->c) / 2.0f;
        RVec3 c(origin.x, 0.305f + q->c, q->f - 0.305f);
        CollShape* ball = new ("barrier-sphere") SphereShape(this, ObFrameOf(this), k, skin, 0.305f, c);
        AddShape(ball);
        shape = (CollShape*)new ("barrier-wall") OrientedBoxShape(&mtx, RVec3(hx - q->a, hy - q->c, q->f - 0.305f),
                                                                        this, k, skin, hx, hy, 0.61f);
        AddBodyCorner(this, RVec3(q->a, q->c - 0.0254f, q->e), spring);
        AddBodyCorner(this, RVec3(q->b, q->c - 0.0254f, q->e), spring);
        AddBodyCorner(this, RVec3(q->a, q->c - 0.0254f, q->f), spring);
        AddBodyCorner(this, RVec3(q->b, q->c - 0.0254f, q->f), spring);
        AddBodyCorner(this, RVec3(q->a, q->d - 0.0254f, q->f + q->g), spring);
        AddBodyCorner(this, RVec3(q->b, q->d - 0.0254f, q->f + q->g), spring);
        corners = 0;
        break;
    }
    case 13:
    case 18:
        shape = new ("obs-tubevolume") TubeShape(this, ObFrameOf(this), 0.9f * k, skin, q->a, q->b / 2.0f - q->a);
        this->spin_friction_limit = 0.016683351f * q->c / q->a;
        AddBodyCorner(this, RVec3(q->a, q->a, 0.0f), spring / 2.0f);
        corners = 1;
        break;
    case 16: {
        f32 x = q->a;
        f32 y = q->b;
        f32 z = q->c;
        CreateBoxCollisionCorners(this, x / 2.0f, y / 2.0f, z / 2.0f, spring);
        shape = new ("box1:box-volume") BoxShape(this, ObFrameOf(this), k, skin, x / 2.0f, y / 2.0f, z / 2.0f);
        this->hitOffset.x = q->d;
        this->hitOffset.y = q->e;
        this->hitOffset.z = q->f;
        this->report_hit_point = 1;
        this->upright = 1;
        corners = 0;
        break;
    }
    case 21: {
        JointChunk* chunk;
        ModelData* m;
        int i;
        int j;
        corners = 0;
        m = LoadModelInfo((const char*)&q->f);
        for (i = 0; i < m->numChunks; i++) {
            chunk = m->chunks[i];
            if (chunk->tag == 'MRJT') {
                for (j = 0; j < chunk->count; j++) {
                    AddBodyCorner(this, chunk->entries[j].mtx.pos, spring);
                }
            }
        }
        ReleaseModelInfo(m);
        if (ObAbsDiff(q->b, q->a) <= __float_epsilon[0]) {
            shape = new ("obstacle:cornerball") SphereShape(this, ObFrameOf(this), k, skin, q->a, q->centre);
        } else {
            shape = new ("obstacle:cornerball") FlatSphereShape(this, ObFrameOf(this), k, skin, q->a, q->b, q->centre);
        }
        break;
    }
    case 23:
        corners = 0;
        break;
    }
    if (q->flags & 4) {
        corners = 1;
    }
    if (q->flags & 8) {
        corners = 0;
    }
    if (shape) {
        shape->SetSurface(kind);
        AddShape(shape);
        this->uses_ground_collision = corners;
    }
    for (Corner* c = contacts; c; c = c->next) {
        c->friction = 2.0f;
    }
    restPose = mtx;
    this->chain = 0;
    if (q->flags & 1) {
        u32 group = q->flags & 2;
        if (gLastChainedObstacle && group == (u32)gLastObstacleChainGroup) {
            chain = gLastChainedObstacle;
            Obstacle* o = gLastChainedObstacle;
            while (o->chain != gLastChainedObstacle) {
                o = o->chain;
            }
            o->chain = this;
        } else {
            chain = this;
        }
        gLastObstacleChainGroup = group;
        gLastChainedObstacle = this;
    } else {
        gLastChainedObstacle = 0;
    }
    if (q->extra && q->extra->Has("path")) {
        int i;
        path = q->extra->GetValue("path");
        id = q->extra->GetString("path_id", q->extra->GetString("dyno", ""));
        RegisterPathClient(this, id, path);
        this->path_driven = 1;
        for (i = 0; i < nAdded; i++) {
            Shape(i)->SetSurface(0x72);
        }
    }
}


extern "C" {

void ApplyObstacleSpinFriction(Obstacle* ob) {
    f32 d = PSVECDotProduct(&ob->avel, &ob->mtx.rot.z);
    f32 imp = 0.0f;
    f32 ad = (f32)AbsD(d);
    f32 lim = ob->spin_friction_limit;
    if (ad > lim) {
        lim = lim < ad ? lim : ad;
        f32 sign = d > 0.0f ? 1.0f : (-1.0f);
        imp = -sign * lim;
    } else if (ad > 0.01f) {
        imp = -d / 2.0f;
    }
    ob->avel.x = ob->avel.x + ob->mtx.rot.z.x * imp;
    ob->avel.y = ob->avel.y + ob->mtx.rot.z.y * imp;
    ob->avel.z = ob->avel.z + ob->mtx.rot.z.z * imp;
}

}  // extern "C"

// Message sent when a solid obstacle wants its hit point reported.
struct ObHitMsg {
    ValVec3 pos;  // offset 0x0
    Obstacle* obj;  // offset 0xC
    u8 flag;     // offset 0x10
};

extern "C" {
void WakeObstacle(Obstacle* ob);
}  // extern "C"

// One frame of a sleeping/settled obstacle (rest pose at 0x1EC, rest timer at 0x21C).
void Obstacle::Update(void) {
    if (path_driven) {
        RVec3 lin;
        RVec3 ang;
        ground_collision_enabled = 0;
        Flush(&lin, &ang);
        return;
    }
    if (PSVECDotProduct(&vel, &vel) > 0.1f * 0.1f ||
        PSVECDotProduct(&avel, &avel) > 0.1f * 0.1f) {
        if (mtx.pos.y > -500.0f) {
            InitializeObstacleData(this);
        }
    }
    if (asleep) {
        if (gPhysicsFrame == 1 || gPhysicsTime > 1.0f + sleepTime) {
            WakeObstacle(this);
            avel.x = 0.0f;
            avel.y = 0.0f;
            avel.z = 0.0f;
            vel.x = 0.0f;
            vel.y = 0.0f;
            vel.z = 0.0f;
        } else if (!hold_rest_pose) {
            RigidBody::Update();
            vel.x *= 1.0f - 0.01f * 0.016683351f;
            vel.y *= 1.0f - 0.01f * 0.016683351f;
            vel.z *= 1.0f - 0.01f * 0.016683351f;
            avel.x *= 1.0f - 0.01f * 0.016683351f;
            avel.y *= 1.0f - 0.01f * 0.016683351f;
            avel.z *= 1.0f - 0.01f * 0.016683351f;
            if (spin_friction_limit > 0.0f) {
                ApplyObstacleSpinFriction(this);
            }
            int up = 0;
            if (upright && mtx.rot.y.y > 0.5f) {
                up = 1;
            }
            upright = up;
        } else {
            RigidBody::Update();
            avel.x = 0.0f;
            avel.y = 0.0f;
            avel.z = 0.0f;
            vel.x = 0.0f;
            vel.y = 0.0f;
            vel.z = 0.0f;
            mtx = restPose;
            CollVolume::Transform();
        }
        if (mtx.pos.y < -500.0f) {
            Reset();
        }
    }
    if (report_hit_point) {
        ObHitMsg m;
        ToWorld(&m.pos, &world, &hitOffset);
        m.obj = this;
        m.flag = upright;
        AppendPhysMsg(9, &m, sizeof(ObHitMsg));
    }
    nImp = 0;
}

void Obstacle::PostUpdate(void) { CollVolume::PostUpdate(); }

extern "C" {

void VisitObstacleChain(Obstacle* ob, VVisit* visitor) {
    Obstacle* chain_obstacle = ob->chain;
    if (chain_obstacle && ob->chainArmed && gPhysicsFrame > 1) {
        while (chain_obstacle != ob) {
            chain_obstacle->chainArmed = 0;
            visitor->Visit(chain_obstacle);
            chain_obstacle = chain_obstacle->chain;
        }
        ob->chainArmed = 0;
    }
    InitializeObstacleData(ob);
}

}  // extern "C"

// Visitor handed to the linked obstacles when this one is hit hard.
namespace {

struct HitVisit : HitVisitBase {
    HitVisit(const RVec3* velocity, const RVec3* at_, int force_, void* extra_) {
        v = *velocity;
        at = *at_;
        force = force_;
        extra = extra_;
    }
    virtual void Visit(Obstacle* obstacle);
    RVec3 v;
    RVec3 at;
    s32 force;
    void* extra;
};

}  // namespace

extern "C" void NotifyObstacleRemoved(DynamicLink* p);

namespace {

// A dynamic obstacle ("DynamicObstacle"): an obstacle whose state is shared through a DynamicLink.
// Every member is defined in the class, so the compiler emits them (and WakeVisit's table) at the end of the unit.
class DynamicObstacle : public Obstacle, public DynamicLink {
public:
    virtual ~DynamicObstacle(void) {
        NotifyObstacleRemoved(this);
        owner = 0;
    }
    virtual void Init(BodyDesc* d) {
        Obstacle::Init(d);
        owner = (u32)((ObDesc*)d)->extra;
        NotifyAllListeners(this);
    }
    virtual void OnImpulse(const RVec3* v, const RVec3* at, int force, void* extra, void* by) {
        if (force < 8) {
            NotifyObstacleImpulse(this, (int)at);
        }
    }
    virtual void OnHit(const RVec3* v, const RVec3* at, int force, void* extra) {
        CollVolume* car = (CollVolume*)extra;
        Obstacle::OnHit(v, at, force, extra);
        if (car && IsCar(car)) {
            s32 id = ((CarBody*)car)->index;
            NotifyObstacleHitByCar(this, id);
        }
    }
    // Declared in this order (the table's appended entries follow it); the slot order is DynamicLink's.
    virtual u32 Owner(void) { return owner; }
    virtual void Describe(void) { ((VO*)owner)->v18("dyno", "unknown"); }
    virtual u8 IsAsleep(void) { return asleep; }
    virtual RVec3* Position(void) { return &mtx.pos; }
    virtual RVec3* Velocity(void) { return &vel; }
    virtual s32 PartId(void) { return hint[0]; }
    virtual void SetAwake(int on) {
        if (on) {
            WakeVisit wake;
            VisitObstacleChain(this, &wake);
        } else {
            asleep = 0;
        }
    }
    virtual void Push(f32* velocity_delta, f32* local_offset) {
        RVec3 push;
        RVec3 at;
        f32 s = mass / (1.0f / 59.94f);
        push.x = velocity_delta[0] * s;
        push.y = velocity_delta[1] * s;
        push.z = velocity_delta[2] * s;
        at.x = mtx.pos.x + local_offset[0];
        at.y = mtx.pos.y + local_offset[1];
        at.z = mtx.pos.z + local_offset[2];
        OnHit(&push, &at, 100, 0);
    }
    virtual void SetState(const ValMatrix* pose, const RVec3& linear_velocity, const RVec3& angular_velocity) {
        mtx = *pose;
        CollVolume::Transform();
        vel = linear_velocity;
        avel = angular_velocity;
        InitializeObstacleData(this);
    }
    virtual void Rest(void) {
        Reset();
        WakeObstacle(this);
    }
};

}  // namespace


void Obstacle::OnHit(const RVec3* v_, const RVec3* at_, int force, void* extra_) {
    if (force >= 100 && !asleep) {
        f32 m = mass;
        if (PSVECDotProduct(v_, v_) > Sq(Mph(4.0f) * m)) {
            HitVisit h(v_, at_, force, extra_);
            VisitObstacleChain(this, &h);
        }
    }
    RigidBody::OnHit(v_, at_, force, 0);
}

void Obstacle::Reset(void) {
    InitializeObstacleData(this);
    mtx = restPose;
    CollVolume::Transform();
    RigidBody::Reset();
    chainArmed = 1;
    upright = report_hit_point;
}

extern "C" {

void InitializeObstacleData(Obstacle* ob) {
    ob->asleep = 1;
    ob->sleepTime = gPhysicsTime;
}

void WakeObstacle(Obstacle* ob) {
    if (ob->asleep) {
        ob->asleep = 0;
    }
}

}  // extern "C"

inline Obstacle::~Obstacle(void) { gLastChainedObstacle = 0; }

extern "C" {

Obstacle* CreateDynamicObstacle(void) { return new ("DynamicObstacle") DynamicObstacle; }

}  // extern "C"

FencePole::FencePole(void) {
    if (!gFencePoleCount) {
        gFenceRopeSystem = 0;
    }
    index = gFencePoleCount++;
    gFencePoles[index] = this;
    ropeIndex = -1;
}

FencePole::~FencePole(void) {
    if (--gFencePoleCount == 0 && gFenceRopeSystem) {
        DeletePSysObj((u8*)gFenceRopeSystem);
        gFenceRopeSystem = 0;
    }
}

void FencePole::Init(BodyDesc* d) {
    this->prev = 0;
    ragdoll_shape = 0;
    Obstacle::Init(d);
    s32 idx = index;
    anchor.y = ((ObDesc*)d)->b;
    anchor.x = 0.0f;
    anchor.z = 0.0f;
    this->prev = 0;
    if (idx > 0) {
        int last = idx - 1;
        FencePole* prev = gFencePoles[last];
        if (PSVECSquareDistance(&prev->mtx.pos, &mtx.pos) < 16.0f) {
            this->prev = prev;
            DebugPrint("fencepole: binding to %p", prev);
        }
    }
}

extern "C" {

void CreateObstacleParticles(void) {
    s32 n = gFencePoleCount;
    if (n > 0) {
        s32 t = n * 5;
        gFenceRopeSystem = CreatePSysObj(t, t - 1, n);
    }
}

}  // extern "C"


// Cloth setup records for ppsys.
struct FenceVert {
    ValVec3 pos;  // offset 0x0
    f32 mass;     // offset 0xC
    f32 collision_radius;     // offset 0x10
};

struct FenceEdge {
    s32 a;      // offset 0x0
    s32 b;      // offset 0x4
    f32 extra;  // offset 0x8
    f32 stiff;  // offset 0xC: negative = slack
};

struct FencePin {
    s32 idx;       // offset 0x0
    ValMatrix* mtx;     // offset 0x4
    ValVec3* at;    // offset 0x8
};

extern "C" {
void SetRagdollShapeParams(u8* ragdoll, f32 r, u32 a, u32 b);
void InitPSys(s32 sys, int vertex_count, FenceVert* vertices, int edge_count, FenceEdge* edges, int pin_count, FencePin* pins);

// Once the last fence pole of the course has registered, builds the rope cloth that joins them: one particle
// pinned at each pole top, four free particles strung between neighbouring bound poles (slack sticks), and the
// collision sphere range of each span.
}  // extern "C"

void FencePole::Reset(void) {
    Obstacle::Reset();
    if (index == gFencePoleCount - 1 && gFenceRopeSystem) {
        FenceVert verts[320];
        FenceEdge edges[320];
        FencePin pins[64];
        int nv = 0;
        int ne = 0;
        int np = 0;
        for (int i = 0; i < gFencePoleCount; i++) {
            FencePole* o = gFencePoles[i];
            ValVec3 a;
            ToWorld(&a, &o->restPose, &o->anchor);
            if (o->prev) {
                f32 r = 0.5f + 1.1f * PSVECDistance(&o->restPose.pos, &o->prev->restPose.pos);
                if (o->ragdoll_shape) {
                    SetRagdollShapeParams((u8*)o->ragdoll_shape, r, nv, nv + 5);
                }
                ValVec3 b;
                ToWorld(&b, &o->prev->restPose, &o->prev->anchor);
                for (int j = 0; j < 5; j++) {
                    if (j > 0) {
                        FenceVert* v = &verts[nv++];
                        f32 t = (f32)j / 5.0f;
                        v->pos.x = b.x * (1.0f - t);
                        v->pos.y = b.y * (1.0f - t);
                        v->pos.z = b.z * (1.0f - t);
                        v->pos.x += a.x * t;
                        v->pos.y += a.y * t;
                        v->pos.z += a.z * t;
                        v->mass = 1.0f;
                        v->collision_radius = 1.0f;
                    }
                    FenceEdge* e = &edges[ne++];
                    e->a = nv;
                    e->b = nv - 1;
                    e->extra = 0.0f;
                    e->stiff = -0.5f;
                }
            }
            FencePin* pin = &pins[np++];
            pin->idx = nv;
            pin->mtx = &o->mtx;
            pin->at = 0;
            o->ropeIndex = nv;
            FenceVert* v = &verts[nv++];
            v->pos.x = a.x;
            v->pos.y = a.y;
            v->pos.z = a.z;
            v->mass = 1.0f;
            v->collision_radius = 1.0f;
        }
        for (int i = 0; i < ne; i++) {
            PSVECDistance((const Vec*)&verts[edges[i].a], (const Vec*)&verts[edges[i].b]);
            edges[i].extra = 0.0f;
        }
        InitPSys(gFenceRopeSystem, nv, verts, ne, edges, np, pins);
    }
}

void FencePole::Update(void) {
    Obstacle::Update();
    if (asleep) {
        vel.x = 0.0f;
        vel.y = 0.0f;
        vel.z = 0.0f;
        avel.x *= 0.9f;
        avel.y *= 0.9f;
        avel.z *= 0.9f;
        ValVec3 c;
        PSVECCrossProduct(&mtx.rot.y, &restPose.rot.y, &c);
        if (mtx.rot.y.y < 0.92f) {
            TAddSTo(&avel, &c, 0.1f);
        }
        mtx.pos.x = restPose.pos.x;
        mtx.pos.y = restPose.pos.y;
        mtx.pos.z = restPose.pos.z;
    }
}


extern f32 gPhysicsTickAlpha;    // draw interpolation factor (1 = current frame)
extern f32 __float_epsilon[];  // FLT_EPSILON

// A fence pole's draw state in the frame buffer (FencePole::FillDrawState writes it). Name unproven.
struct FencePose {
    ValMatrix pose;  // offset 0x0
    s16 hint;     // offset 0x30
};

// Copies or blends the frame pose before writing its associated part ID.
static inline void WriteFencePose(u8* buf, FencePole* pole) {
    f32 f = gPhysicsTickAlpha;
    FencePose* out = (FencePose*)(buf + pole->draw_state_offset);
    if ((f32)__fabs(f - 1.0f) <= __float_epsilon[0]) {
        out->pose = pole->world;
    } else {
        ValMatrix t;
        LerpMtx(&t, &pole->CollVolume::prev, &pole->world, f);
        out->pose = t;
    }
    out->hint = pole->hint[0];
}

// Writes this obstacle's draw state into the frame buffer: its pose (blended from the previous one when the
// draw falls between physics steps) and part id; links also work out both anchor points.
void FencePole::FillDrawState(u8* buf) {
    WriteFencePose(buf, this);
    if (prev) {
        ValVec3 a;
        ToWorld(&a, &mtx, &anchor);
        ValVec3 b;
        ToWorld(&b, &prev->mtx, &prev->anchor);
    }
}

extern "C" {

// Fence span update sent to the renderer: the posts between two linked fence posts.
struct FenceMsg {
    s32 kind;         // offset 0x0
    s32 post;         // offset 0x4
    s32 count;        // offset 0x8
    RVec3 pts[6];     // offset 0xC
};


// Samples the fence rope and sends each linked post pair its span of points.
void SampleFenceRopePoints(void) {
    if (gFenceRopeSystem) {
        RVec3 out[0x13C];
        FenceMsg m;
        s32 n = 0x13C;
        StepPSysAndGetPoints((PSys*)gFenceRopeSystem, out, &n, RVec3(0.0f, -10000.0f, 0.0f), RVec3(0.0f, 1.0f, 0.0f), RVec3(0.0f, 0.0f, 0.0f), RVec3(0.0f, 0.0f, 0.0f));
        for (int i = 0; i < gFencePoleCount; i++) {
            FencePole* next;
            FencePole* post;
            post = gFencePoles[i];
            next = post->prev;
            if (next) {
                int first = next->ropeIndex;
                int last = post->ropeIndex;
                m.kind = 0;
                m.post = i;
                m.count = last - first + 1;
                for (int k = 0; k < m.count; k++) {
                    m.pts[k] = out[first + k];
                }
                AppendPhysMsg(6, &m, 0x54);
            }
        }
    }
}

void InitHitch(Hitch* hitch, const RVec3* other_point, CollVolume* other, const RVec3* local_point, f32 x, f32 y) {
    f32 t = 0.02f * x;
    hitch->other = 0;
    hitch->stretch = 0.0f;
    hitch->load = 0.0f;
    hitch->at.x = other_point->x;
    hitch->at.y = other_point->y;
    hitch->at.z = other_point->z;
    hitch->other = other;
    hitch->local.x = local_point->x;
    hitch->local.y = local_point->y;
    hitch->local.z = local_point->z;
    hitch->k = x;
    hitch->limit = y;
    hitch->damp = 0.1f * t;
}

// Links this joint between a point on our volume and the same point in `body`'s local frame.
void AttachHitchToBody(Hitch* hitch, const RVec3* a, CollVolume* body, f32 x, f32 y) {
    RVec3 w;
    RVec3 l;
    hitch->owner->Xform(&w, a);
    if (body) {
        l.x = w.x - body->mtx.pos.x;
        l.y = w.y - body->mtx.pos.y;
        l.z = w.z - body->mtx.pos.z;
        const RMat33& m = body->mtx.rot;
        f32 lx = Dot3(l.x, m.x.x, l.y, m.x.y, l.z, m.x.z);
        f32 ly = Dot3(l.x, m.y.x, l.y, m.y.y, l.z, m.y.z);
        f32 lz = Dot3(l.x, m.z.x, l.y, m.z.y, l.z, m.z.z);
        l.x = lx;
        l.y = ly;
        l.z = lz;
    } else {
        l = w;
    }
    InitHitch(hitch, &l, body, a, x, y);
}


// Links this joint between a point on our volume and one on `other` (or a world point).
void AttachHitch(Hitch* hitch, const RVec3* a, CollVolume* other, const RVec3* b, f32 x, f32 y) {
    RVec3 wa;
    RVec3 wb;
    RVec3 d;
    hitch->owner->Xform(&wa, a);
    if (other) {
        other->Xform(&wb, b);
    } else {
        wb = *b;
    }
    d.x = wb.x - wa.x;
    d.y = wb.y - wa.y;
    d.z = wb.z - wa.z;
    hitch->stretch = PSVECMag(&d);
    f32 len = hitch->stretch;
    InitHitch(hitch, b, other, a, x, y);
    hitch->stretch = len;
}


// The joint threshold occupies the final eight bytes of the small-data pool.
static const struct { f32 value; u32 reserved; } MinJointLength = { 0.001f, 0 };

// Applies the joint's spring (beyond the rest length) and damping between the two attachment points.
void ApplyJointSpringDamping(Hitch* hitch) {
    RVec3 wa;
    RVec3 wb;
    RVec3 d;
    hitch->owner->Xform(&wa, &hitch->local);
    if (hitch->other) {
        hitch->other->Xform(&wb, &hitch->at);
    } else {
        wb = hitch->at;
    }
    d.x = wb.x - wa.x;
    d.y = wb.y - wa.y;
    d.z = wb.z - wa.z;
    f32 len = PSVECMag(&d);
    hitch->horizontal_length = (f32)sqrt(Sq(d.x) + Sq(d.z));
    f32 stretch = len - hitch->stretch;
    hitch->load = stretch;
    if (len > MinJointLength.value && len < hitch->stretch + hitch->limit) {
        RVec3 dir;
        RVec3 force;
        RVec3 va;
        RVec3 vb;
        RVec3 dv;
        f32 inv = 1.0f / len;
        f32 zero = 0.0f;
        force.x = zero;
        force.y = zero;
        force.z = zero;
        dir.x = d.x * inv;
        dir.y = d.y * inv;
        dir.z = d.z * inv;
        ((RigidBody*)hitch->owner)->VelAt(&va, &wa);
        if (hitch->other) {
            ((RigidBody*)hitch->other)->VelAt(&vb, &wb);
        } else {
            vb.x = 0.0f;
            vb.y = 0.0f;
            vb.z = 0.0f;
        }
        dv.x = vb.x - va.x;
        dv.y = vb.y - va.y;
        dv.z = vb.z - va.z;
        f32 c = hitch->damp;
        force.x = dv.x * c;
        force.y = dv.y * c;
        force.z = dv.z * c;
        if (len > hitch->stretch) {
            f32 k = hitch->k * (len - hitch->stretch);
            force.x = force.x + dir.x * k;
            force.y = force.y + dir.y * k;
            force.z = force.z + dir.z * k;
        }
        ((RigidBody*)hitch->owner)->AddForceAt(force, wa);
        if (hitch->other) {
            force.x *= -1.0f;
            force.y *= -1.0f;
            force.z *= -1.0f;
            ((RigidBody*)hitch->other)->AddForceAt(force, wa);
        }
    }
}

void InitObstacleParticles(void) { CreateObstacleParticles(); }

void SampleFenceRopes(void) { SampleFenceRopePoints(); }

}  // extern "C"


void HitVisit::Visit(Obstacle* obstacle) {

    RVec3 push;
    f32 scale = 5.0f;
    push.x = v.x * scale;
    push.y = v.y * scale;
    push.z = v.z * scale;
    RVec3 adjusted(Lerp(at.x, obstacle->mtx.pos.x, 0.8f), Lerp(at.y, obstacle->mtx.pos.y, 0.8f), Lerp(at.z, obstacle->mtx.pos.z, 0.8f));

    obstacle->OnHit(&push, &adjusted, force, extra);
}
