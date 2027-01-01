// Give track objects shapes that trucks can hit and work out how the objects move
// after a collision. Some objects also tell the game which truck hit them.
// 1. Build collision shapes at the objects' starting positions. Looping paths start
//    straight away. Objects on other paths wait for a signal to move. Without a path,
//    objects with collision meshes stay in place and loose objects can move and spin.
// 2. For objects without a path, moving or spinning fast enough restarts a one-second
//    timer unless the object falls too far. Stop active objects on the second physics
//    step or once more than a second has passed since the timer last started.
// 3. From the third physics step on, a hard hit on a resting object can knock linked
//    objects loose. The group can react together once before the obstacles reset.
//    Resetting the obstacles restores their starting positions and lets the group react again.
// Runs but does nothing: fence rope setup and sampling. No course uses wobbling posts.
// Unused: the hitch would pull a trailer behind a truck. No event makes trailers.
// Talks to: trackobj, phystask, rigid, corners, sphcoll, carlisten, pathman, model, ppsys, trailer.
#include "game/sphcoll.h"
#include "game/carlisten.h"
#include "game/mem.h"
#include "game/physics.h"
#include "game/rigid.h"
#include "game/vecmul.h"
#include "game/common.h"
#include "game/pathman.h"
#include "game/obstacles.h"
#include "game/model.h"
#include "game/fence.h"

#include "game/phystask.h"
#include "game/valtable.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/red.h"
#include "game/units.h"
#include <revolution/MTX/vec.h>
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
#include <math.h>
#include "game/jointdata.h"
#include "game/modelinfo.h"
#include "game/obstshape.h"
#include "game/trailevent.h"
#include "game/vec3_inl.h"
#include "game/physmsg.h"

// A visitor called for each obstacle in a linked chain.

namespace {
class VVisit;
}

struct BodyDesc;
struct CollShape;

struct RPacket;

namespace {

// A rigid body with no network state: the packet slots report nothing.
class ObstacleBody : public RigidBody {
public:
    // Adds no initialization between RigidBody construction and the obstacle's own setup.
    ObstacleBody(void) {}
    // Adds no cleanup between destruction of the obstacle and its rigid body base.
    virtual ~ObstacleBody(void) {}
    // Unused obstacle packet size query. Returns zero without reading the packet.
    virtual s32 GetPacketSize(const RPacket* p) { return 0; }
    // Unused packet playback hook. Leaves the obstacle unchanged and reports zero bytes for each packet.
    virtual void ApplyPackets(const RPacket* a, const RPacket* b, f32 t, s32* na, s32* nb) {
        *nb = 0;
        *na = 0;
    }
    // Unused obstacle packet writer. Leaves the packet untouched and reports zero bytes.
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
    // Reports whether the obstacle is awake for collision checks, shape updates and active rigid body collection.
    virtual int IsActive(void) { return awake; }
    virtual void OnHit(const RVec3* v, const RVec3* at, int force, void* extra);
    void ApplySpinFriction(void);
    void VisitChain(VVisit* visitor);
    void Wake(void);
    void Sleep(void);
    ValMatrix restPose;      // offset 0x1EC
    f32 wakeTime;       // offset 0x21C: when it was last woken
    u8 awake;           // offset 0x220: it moves; off again after a second at rest
    // While awake, it is put back at restPose every frame.
    u8 hold_rest_pose;            // offset 0x221
    u8 path_driven;            // offset 0x222
    // VisitChain walks the chain only while set; Reset sets it again.
    u8 chainArmed;      // offset 0x223
    // Next obstacle in a circular chain, or 0.
    Obstacle* chain;    // offset 0x224
    // Unused: no shipped obstacle is a torch. Where its fire burns, in its own frame (data fire_offset).
    RVec3 hitOffset;    // offset 0x228
    // Unused: no torch ships. The fire is lit: cleared once it tips past 60 degrees, restored by Reset.
    u8 upright;            // offset 0x234
    // Unused: no torch ships. Box shapes (case 16): send a fire message each frame.
    u8 report_hit_point;            // offset 0x235
    // Unused: no tube ships. Most spin about its z axis removed per frame; 0 skips it (tube shapes only).
    f32 spin_friction_limit;           // offset 0x238
};

// A fence pole ("fencepst"): an obstacle tied to its neighbour by a rope cloth.
// Unused: no shipped obstacle is a wobble pole, so no FencePole is made.
class FencePole : public Obstacle {
public:
    FencePole(void);
    virtual void Init(BodyDesc* d);
    virtual ~FencePole(void);
    virtual void Reset(void);
    virtual void Update(void);
    virtual void FillDrawState(u8* buf);
    // The pole before it in gFencePoles when under 4 units away (roped to it), else 0.
    FencePole* prev;    // offset 0x23C
    // Always 0, so Reset never calls SetParams.
    RagdollShape* ragdoll_shape;           // offset 0x240
    // Where the rope ties on, in the post's frame.
    RVec3 anchor;       // offset 0x244
    s32 index;          // offset 0x250
    // Its rope point's index, -1 before the rope is built.
    s32 ropeIndex;      // offset 0x254
};

// A visitor called for each obstacle in a linked chain.
class VVisit {
public:
    virtual void Visit(Obstacle* o) = 0;
};

// Wakes each obstacle of a chain.
class WakeVisit : public VVisit {
public:
    // Unused wake visitor. After frame 1 an armed chain would wake and timestamp each other obstacle.
    virtual void Visit(Obstacle* obstacle) { obstacle->Wake(); }
};

}  // namespace

void SampleFenceRopePoints(void);


FencePole* gFencePoles[64];



Obstacle* gLastChainedObstacle;
u32 gLastObstacleChainGroup;
s32 gFencePoleCount;
PSysObj* gFenceRopeSystem;


Obstacle* CreateDynamicObstacle(void);

// Creates the obstacle object for the current track's obstacle type.
CollVolume* CreateTrackObstacle(void) {
    switch (((ObstacleDesc*)GetCurrentPhobMsg())->type) {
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

// Leaves wake state, chain links and placement to Init after obstacle allocation.
Obstacle::Obstacle(void) {}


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



// The other sphcoll shapes built here, likewise declared as far as their construction needs.


static inline f32 ObAbsDiff(f32 a, f32 b) { return FAbs(a - b); }

// The frame (pose matrix) a body's collision shapes hang off.
static inline const ValMatrix* ObFrameOf(const CollVolume* volume) { return &volume->mtx; }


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
    ObstacleDesc* const q = (ObstacleDesc*)d;
    // Initialize rigid body, reset obstacle state, and set initial pose and spring stiffness.
    RigidBody::Init(d);
    this->hold_rest_pose = 0;
    this->awake = 1;
    this->path_driven = 0;
    this->wakeTime = 0.0f;
    this->chainArmed = 1;
    this->chain = 0;
    this->hitOffset.x = 0.0f;
    this->hitOffset.y = 0.0f;
    this->hitOffset.z = 0.0f;
    this->report_hit_point = 0;
    this->upright = 0;
    this->spin_friction_limit = 0.0f;
    Wake();
    mtx = q->frame;
    CollVolume::Transform();
    offset = RVec3(0.0f, 0.0f, 0.0f);
    CollVolume::PostUpdate();
    shape = 0;
    corners = 1;
    k = 1.5f * (kGravity * q->mass / 0.03f);
    skin = q->friction;
    origin.x = 0.0f;
    origin.y = 0.0f;
    origin.z = 0.0f;
    spring = 0.4f * k;
    s32 kind = q->surface;
    // Build collision shape and contact corners for the descriptor's obstacle type.
    switch (q->type) {
    case 0:
    case 17:
        shape = new ("ball:ball-volume") SphereShape(this, ObFrameOf(this), k, skin, q->shape.f[0], origin);
        corners = 1;
        break;
    case 1:
    case 2: {
        f32 x = q->shape.f[0];
        f32 y = q->shape.f[1];
        f32 z = q->shape.f[2];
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
        shape =
            new ("obstacle-post:tube") TubeShape(this, ObFrameOf(this), Lbf(2500.0f / In(1.0f)), 0.8f, q->shape.f[0],
                                                 q->shape.f[1]);
        this->hold_rest_pose = 1;
        corners = 0;
        break;
    case 12: {
        shape =
            new ("obstacle-wall:box") OrientedBoxShape(&mtx, RVec3(0.0f, 0.5f * q->shape.f[1], 0.0f), this, 50000.0f,
                                                       0.2f, q->shape.f[0], 0.5f * q->shape.f[1], q->shape.f[0]);
        kind = 110;
        corners = 0;
        break;
    }
    case 8: {
        RVec3 c;
        c = RVec3(q->shape.f[1] / 2.0f, -q->shape.f[0] / 2.0f, q->shape.f[2] / 2.0f);
        AddBodyCorner(this, c, spring);
        c.z *= (-1.0f);
        AddBodyCorner(this, c, spring);
        c.x *= (-1.0f);
        AddBodyCorner(this, c, spring);
        c.z *= (-1.0f);
        AddBodyCorner(this, c, spring);
        c = RVec3(0.0762f, q->shape.f[0] / 2.0f, q->shape.f[2] / 2.0f);
        AddBodyCorner(this, c, spring);
        c.z *= (-1.0f);
        AddBodyCorner(this, c, spring);
        c.x *= (-1.0f);
        AddBodyCorner(this, c, spring);
        c.z *= (-1.0f);
        AddBodyCorner(this, c, spring);
        shape = new ("horse-volume") SphereGroup(&mtx, this);
        f32 r = q->shape.f[0] / 2.0f;
        AddSpherePart(shape, RVec3(0.0f, 0.0f, -(q->shape.f[2] / 2.0f - r)),
                    RVec3(1.0f, 1.0f, 1.0f), r, k, skin, 1.0f, 0.0f);
        AddSpherePart(shape, RVec3(0.0f, 0.0f, q->shape.f[2] / 2.0f - r),
                    RVec3(1.0f, 1.0f, 1.0f), r, k, skin, 1.0f, 0.0f);
        OrientedBoxShape* box = new ("horse-box") OrientedBoxShape(&mtx, origin, this, k, skin, 0.3f, 0.3f, 0.3f);
        SetSphereGroupBox(shape, box);
        corners = 0;
        break;
    }
    case 4: {
        f32 w = q->shape.f[1];
        f32 h = q->shape.f[2];
        f32 r = q->shape.f[0] / 2.0f;
        ValVec3 start;
        start.x = q->shape.f[0];
        start.z = q->shape.f[0];
        start.y = -h / 2.0f;
        ValVec3 v = start;
        AddBodyCorner(this, v, spring);
        f32 m[9];
        cs = cos(M_PI / 2.0f);
        f32 sn = sin(M_PI / 2.0f);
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
        CreateBoxCollisionCorners(this, q->shape.f[0], q->shape.f[1] / 2.0f, q->shape.f[0], spring);
        shape = new ("barrel:flat-volume")
            FlatSphereShape(this, ObFrameOf(this), k, skin, q->shape.f[0], q->shape.f[1] / 2.0f, origin);
        corners = 0;
        break;
    case 3: {
        f32 x = q->shape.f[0];
        f32 y = q->shape.f[1];
        f32 z = q->shape.f[2];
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
        PolyPlane* out;
        ValueTable* table;
        int n;
        int i;
        ValueNode* node;
        ValueNode* ext;
        PolyPlane pl[8];
        // Polygon bounds and planes from the shape table
        table = LoadValueTable(q->shape.name);
        n = 0;
        ext = table->FindChild("extents");
        RVec3 lo = ext->GetVec3("min");
        RVec3 hi = ext->GetVec3("max");
        out = pl;
        for (i = 0; (node = table->GetChild(i)) != 0; i++) {
            if (strcmp(node->GetName(), "plane") == 0) {
                ValVec3 nv = node->GetVec3("n");
                f32 d = node->GetFloat("k");
                out->n.Set(nv);
                out->d = d;
                n++;
                out++;
            }
        }
        FreeValueTable(table);
        shape = new ("polyvol") PolyShape(&mtx, pl, n, &lo, &hi, k, skin);
        this->hold_rest_pose = 1;
        corners = 0;
        break;
    }
    case 20: {
        shape = new ("pmshvol") MeshShape(&mtx, q->shape.name, this);
        this->hold_rest_pose = 1;
        corners = 0;
        break;
    }
    // Barrier sphere and wall
    case 11: {
        f32 hx = (q->shape.f[1] - q->shape.f[0]) / 2.0f;
        f32 hy = (q->shape.f[3] - q->shape.f[2]) / 2.0f;
        RVec3 c(origin.x, kFoot + q->shape.f[2], q->shape.f[5] - kFoot);
        CollShape* ball = new ("barrier-sphere") SphereShape(this, ObFrameOf(this), k, skin, kFoot, c);
        AddShape(ball);
        shape = new ("barrier-wall") OrientedBoxShape(
            &mtx, RVec3(hx - q->shape.f[0], hy - q->shape.f[2], q->shape.f[5] - kFoot), this, k, skin, hx, hy, 0.61f);
        AddBodyCorner(this, RVec3(q->shape.f[0], q->shape.f[2] - kInch, q->shape.f[4]), spring);
        AddBodyCorner(this, RVec3(q->shape.f[1], q->shape.f[2] - kInch, q->shape.f[4]), spring);
        AddBodyCorner(this, RVec3(q->shape.f[0], q->shape.f[2] - kInch, q->shape.f[5]), spring);
        AddBodyCorner(this, RVec3(q->shape.f[1], q->shape.f[2] - kInch, q->shape.f[5]), spring);
        AddBodyCorner(this, RVec3(q->shape.f[0], q->shape.f[3] - kInch, q->shape.f[5] + q->shape.f[6]), spring);
        AddBodyCorner(this, RVec3(q->shape.f[1], q->shape.f[3] - kInch, q->shape.f[5] + q->shape.f[6]), spring);
        corners = 0;
        break;
    }
    case 13:
    case 18:
        shape = new ("obs-tubevolume")
            TubeShape(this, ObFrameOf(this), 0.9f * k, skin, q->shape.f[0], q->shape.f[1] / 2.0f - q->shape.f[0]);
        this->spin_friction_limit = kFrameTime * q->shape.f[2] / q->shape.f[0];
        AddBodyCorner(this, RVec3(q->shape.f[0], q->shape.f[0], 0.0f), spring / 2.0f);
        corners = 1;
        break;
    case 16: {
        f32 x = q->shape.dx;
        f32 y = q->shape.dy;
        f32 z = q->shape.dz;
        CreateBoxCollisionCorners(this, x / 2.0f, y / 2.0f, z / 2.0f, spring);
        shape = new ("box1:box-volume") BoxShape(this, ObFrameOf(this), k, skin, x / 2.0f, y / 2.0f, z / 2.0f);
        this->hitOffset.x = q->shape.fire_offset.x;
        this->hitOffset.y = q->shape.fire_offset.y;
        this->hitOffset.z = q->shape.fire_offset.z;
        this->report_hit_point = 1;
        this->upright = 1;
        corners = 0;
        break;
    }
    case 21: {
        MExtra* extra;
        ModelInfo* m;
        int i;
        int j;
        corners = 0;
        // Contact corners from model joints
        m = LoadModelInfo(q->shape.model);
        for (i = 0; i < m->nExtras; i++) {
            extra = m->extras[i];
            if (extra->tag == 'MRJT') {
                JointChunk* chunk = (JointChunk*)extra;
                for (j = 0; j < chunk->n; j++) {
                    AddBodyCorner(this, chunk->entries[j].mtx.pos, spring);
                }
            }
        }
        ReleaseModelInfo(m);
        if (ObAbsDiff(q->shape.b, q->shape.a) <= FLT_EPSILON) {
            shape =
                new ("obstacle:cornerball") SphereShape(this, ObFrameOf(this), k, skin, q->shape.a, q->shape.centre);
        } else {
            shape = new ("obstacle:cornerball")
                FlatSphereShape(this, ObFrameOf(this), k, skin, q->shape.a, q->shape.b, q->shape.centre);
        }
        break;
    }
    case 23:
        corners = 0;
        break;
    }
    // Apply ground-collision overrides, attach shape, set corner friction, and save rest pose.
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
    // Link obstacle into a circular chain when flagged, grouped by bit 1 of flags.
    this->chain = 0;
    if (q->flags & 1) {
        u32 group = q->flags & 2;
        if (gLastChainedObstacle && group == gLastObstacleChainGroup) {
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
    // Register path-following client when descriptor specifies a path and mark shapes 0x72.
    if (q->node && q->node->Has("path")) {
        int i;
        path = q->node->GetValue("path");
        id = q->node->GetString("path_id", q->node->GetString("dyno", ""));
        RegisterPathClient(this, id, path);
        this->path_driven = 1;
        for (i = 0; i < nAdded; i++) {
            Shape(i)->SetSurface(0x72);
        }
    }
}


// Slows the spin about the obstacle's own z axis: takes d = avel . rot.z, then adds to avel along rot.z a change of
// -sign(d) * spin_friction_limit when |d| is above the limit, or of -d / 2 when |d| is above 0.01f (nothing below).
void Obstacle::ApplySpinFriction(void) {
    f32 d = PSVECDotProduct(&avel, &mtx.rot.z);
    f32 imp = 0.0f;
    f32 ad = (f32)AbsD(d);
    f32 lim = spin_friction_limit;
    if (ad > lim) {
        lim = MinF(lim, ad);
        f32 sign = d > 0.0f ? 1.0f : (-1.0f);
        imp = -sign * lim;
    } else if (ad > 0.01f) {
        imp = -d / 2.0f;
    }
    AddScaledVec3(&avel, avel, mtx.rot.z, imp);
}

// An object following a path skips ordinary physics. For other objects above height -500,
// restart the one-second timer whenever speed or spin speed exceeds 0.1. Stop an active
// object on the first physics step or when more than a second has elapsed on that timer.
// An active object below height -500 returns to its starting position.
// Unused: a torch with no assigned path would report its flame position even while at rest.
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
            Wake();
        }
    }
    if (awake) {
        if (gPhysicsFrame == 1 || gPhysicsTime > 1.0f + wakeTime) {
            Sleep();
            avel.x = 0.0f;
            avel.y = 0.0f;
            avel.z = 0.0f;
            vel.x = 0.0f;
            vel.y = 0.0f;
            vel.z = 0.0f;
        } else if (!hold_rest_pose) {
            RigidBody::Update();
            ScaleVector(&vel, vel, 1.0f - 0.01f * kFrameTime);
            ScaleVector(&avel, avel, 1.0f - 0.01f * kFrameTime);
            if (spin_friction_limit > 0.0f) {
                ApplySpinFriction();
            }
            upright = upright && mtx.rot.y.y > 0.5f;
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
        TorchFire m;
        TransformPointByMtx(&m.pos, hitOffset, &world);
        m.key = (UPtrInt)this;
        m.on = upright;
        AppendPhysMsg(kPhysMsgFire, &m, sizeof(TorchFire));
    }
    nImp = 0;
}

// Forwards the active obstacle's post-update to the empty collision volume hook.
void Obstacle::PostUpdate(void) { CollVolume::PostUpdate(); }

// If the obstacle is in a chain, armed (chainArmed) and past physics frame 1, disarms each other obstacle of the chain
// in turn and hands it to the visitor, then disarms this one. The obstacle itself is then woken, whichever way it went.
void Obstacle::VisitChain(VVisit* visitor) {
    Obstacle* chain_obstacle = chain;
    if (chain_obstacle && chainArmed && gPhysicsFrame > 1) {
        while (chain_obstacle != this) {
            chain_obstacle->chainArmed = 0;
            visitor->Visit(chain_obstacle);
            chain_obstacle = chain_obstacle->chain;
        }
        chainArmed = 0;
    }
    Wake();
}

// Visitor handed to the linked obstacles when this one is hit hard.
namespace {

struct HitVisit : VVisit {
    // Copies the hit velocity, position and force into the visitor and retains the extra pointer.
    HitVisit(const RVec3* velocity, const RVec3* at_, int force_, void* extra_) {
        v = *velocity;
        at = *at_;
        force = force_;
        extra = extra_;
    }
    virtual void Visit(Obstacle* obstacle);
    // The hit velocity; each linked obstacle gets 5 times it.
    RVec3 v;
    // The hit point, moved 80% of the way to each linked obstacle.
    RVec3 at;
    s32 force;
    void* extra;
};

}  // namespace


namespace {

// A dynamic obstacle ("DynamicObstacle"): an obstacle that the event code can reach as a Body.
// Every member is defined in the class.
class DynamicObstacle : public Obstacle, public Body {
public:
    // Notifies race listeners that the dynamic obstacle was removed, then clears its node pointer.
    virtual ~DynamicObstacle(void) {
        NotifyObstacleRemoved(this);
        node = 0;
    }
    // Initializes the obstacle and stores its descriptor node before notifying race listeners that it was added.
    virtual void Init(BodyDesc* d) {
        Obstacle::Init(d);
        node = ((ObstacleDesc*)d)->node;
        NotifyAllListeners(this);
    }
    // For impulse kinds below 8, sends the obstacle and contact point to each race listener.
    virtual void OnImpulse(const RVec3* v, const RVec3* at, int force, void* extra, void* by) {
        if (force < 8) {
            NotifyObstacleImpulse(this, at);
        }
    }
    // Handles the base obstacle hit first. Hits from CollShape or HitVisit report
    // a car index only when the extra object is a car.
    virtual void OnHit(const RVec3* v, const RVec3* at, int force, void* extra) {
        CollVolume* car = (CollVolume*)extra;
        Obstacle::OnHit(v, at, force, extra);
        if (car && IsCar(car)) {
            s32 id = ((CarBody*)car)->index;
            NotifyObstacleHitByCar(this, id);
        }
    }
    // Declared in this order (the table's appended entries follow it); the slot order is Body's.
    virtual ValueNode* Desc(void) { return node; }
    // Unused name query. Looks up dyno in the placement node with unknown as the fallback.
    virtual const char* DynoName(void) { return node->GetString("dyno", "unknown"); }
    // Unused Body query for the awake byte. Physics checks the separate IsActive slot.
    virtual u8 IsAwake(void) { return awake; }
    // Exposes the obstacle position for the token's saved location and the star pickup effect.
    virtual RVec3* Position(void) { return &mtx.pos; }
    // Unused obstacle effect input. Would supply velocity for the spawn message and its speed test.
    virtual RVec3* Velocity(void) { return &vel; }
    // Unused obstacle effect input. Would supply the first ground hint as the emitter message's slot.
    virtual s32 GroundHint(void) { return hint[0]; }
    // Wakes this obstacle. After frame 1, an armed chain wakes once and
    // disarms. Turning wake off clears only this obstacle's awake flag.
    virtual void SetAwake(int on) {
        if (on) {
            WakeVisit wake;
            VisitChain(&wake);
        } else {
            awake = 0;
        }
    }
    // Converts the velocity change from Obstacle_ASE into a hit scaled by mass
    // over frame time, applied at the obstacle position plus the offset.
    virtual void Push(RVec3* velocity_delta, RVec3* local_offset) {
        RVec3 push;
        RVec3 at;
        f32 s = mass / kFrameTime;
        ScaleVector(&push, *velocity_delta, s);
        AddVec3(&at, mtx.pos, *local_offset);
        OnHit(&push, &at, 100, 0);
    }
    // Applies the pose to the collision volume, sets both velocities and wakes the obstacle.
    virtual void SetState(const ValMatrix* pose, const RVec3& linear_velocity, const RVec3& angular_velocity) {
        mtx = *pose;
        CollVolume::Transform();
        vel = linear_velocity;
        avel = angular_velocity;
        Wake();
    }
    // Unused: no obstacle action sets a reset time. This would restore the obstacle's resting pose
    // and immediately put it to sleep.
    virtual void Respawn(void) {
        Reset();
        Sleep();
    }
    ValueNode* node;  // offset 0x240: its parameters
};

}  // namespace


// A strong hit can wake a resting object. After the first physics step, pass the hit
// on to any linked objects if the group can still react. The striking surface must have a number of at least
// 100 (a truck body is 109) and the force must exceed the object's mass times 4 mph.
// Whether or not the hit spreads, apply the force at the impact point on the struck
// object. The force calculation ignores which object delivered the hit.
void Obstacle::OnHit(const RVec3* v_, const RVec3* at_, int force, void* extra_) {
    if (force >= 100 && !awake) {
        f32 m = mass;
        if (PSVECDotProduct(v_, v_) > Sq(Mph(4.0f) * m)) {
            HitVisit h(v_, at_, force, extra_);
            VisitChain(&h);
        }
    }
    RigidBody::OnHit(v_, at_, force, 0);
}

// Restores the rest pose, updates the collision transform and rearms the chain
// for Obstacle::Update and DynamicObstacle::Respawn.
void Obstacle::Reset(void) {
    Wake();
    mtx = restPose;
    CollVolume::Transform();
    RigidBody::Reset();
    chainArmed = 1;
    upright = report_hit_point;
}

// Marks the obstacle awake and records the current physics time, even if it was already awake.
void Obstacle::Wake(void) {
    awake = 1;
    wakeTime = gPhysicsTime;
}

// Clears the awake flag if set, leaving the obstacle's velocities and wake time unchanged.
void Obstacle::Sleep(void) {
    if (awake) {
        awake = 0;
    }
}

// Clears the shared pointer used to link successive obstacles, even when destroying a different obstacle.
inline Obstacle::~Obstacle(void) { gLastChainedObstacle = 0; }

// Allocates a dynamic body for do_ball or corner_ball. The do_tube case has no shipped definition.
Obstacle* CreateDynamicObstacle(void) { return new ("DynamicObstacle") DynamicObstacle; }

// Registers the pole for CreateTrackObstacle with no rope assigned.
// The first pole clears the fence rope system pointer.
FencePole::FencePole(void) {
    if (!gFencePoleCount) {
        gFenceRopeSystem = 0;
    }
    index = gFencePoleCount++;
    gFencePoles[index] = this;
    ropeIndex = -1;
}

// Decrements the pole count. The last pole deletes the shared rope system if present and clears its pointer.
FencePole::~FencePole(void) {
    if (--gFencePoleCount == 0 && gFenceRopeSystem) {
        DeletePSysObj(gFenceRopeSystem);
        gFenceRopeSystem = 0;
    }
}

// Runs Obstacle::Init, puts anchor at (0, the descriptor's shape.f[1], 0), and binds prev to the pole before it in
// gFencePoles (printing "fencepole: binding to %p") when its squared distance from this pole is under 16.0f.
void FencePole::Init(BodyDesc* d) {
    this->prev = 0;
    ragdoll_shape = 0;
    Obstacle::Init(d);
    s32 idx = index;
    anchor.y = ((ObstacleDesc*)d)->shape.f[1];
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

// Creates the fence rope system only when there are fence poles. Passes 5n, 5n - 1 and n for n poles.
void CreateObstacleParticles(void) {
    s32 n = gFencePoleCount;
    if (n > 0) {
        s32 t = n * 5;
        gFenceRopeSystem = CreatePSysObj(t, t - 1, n);
    }
}


// Unused: with a fence rope present, resetting the last post would rebuild the rope.
// Pin one point to the top of each post and leave four free points between linked
// posts. For each span with a collision shape, tell the shape which rope points to follow.
void FencePole::Reset(void) {
    Obstacle::Reset();
    if (index == gFencePoleCount - 1 && gFenceRopeSystem) {
        PanelVert verts[320];
        PEdgeDesc edges[320];
        PPinDesc pins[64];
        int nv = 0;
        int ne = 0;
        int np = 0;
        for (int i = 0; i < gFencePoleCount; i++) {
            FencePole* o = gFencePoles[i];
            ValVec3 a;
            TransformPointByMtx(&a, o->anchor, &o->restPose);
            if (o->prev) {
                f32 r = 0.5f + 1.1f * PSVECDistance(&o->restPose.pos, &o->prev->restPose.pos);
                if (o->ragdoll_shape) {
                    o->ragdoll_shape->SetParams(r, nv, nv + 5);
                }
                ValVec3 b;
                TransformPointByMtx(&b, o->prev->anchor, &o->prev->restPose);
                for (int j = 0; j < 5; j++) {
                    if (j > 0) {
                        PanelVert* v = &verts[nv++];
                        f32 t = j / 5.0f;
                        v->pos.x = b.x * (1.0f - t);
                        v->pos.y = b.y * (1.0f - t);
                        v->pos.z = b.z * (1.0f - t);
                        v->pos.AddScaled(a, t);
                        v->mass = 1.0f;
                        v->collision_radius = 1.0f;
                    }
                    PEdgeDesc* e = &edges[ne++];
                    e->a = nv;
                    e->b = nv - 1;
                    e->extra = 0.0f;
                    e->stiff = -0.5f;
                }
            }
            PPinDesc* pin = &pins[np++];
            pin->idx = nv;
            pin->mtx = &o->mtx;
            pin->at = 0;
            o->ropeIndex = nv;
            PanelVert* v = &verts[nv++];
            v->pos.x = a.x;
            v->pos.y = a.y;
            v->pos.z = a.z;
            v->mass = 1.0f;
            v->collision_radius = 1.0f;
        }
        for (int i = 0; i < ne; i++) {
            PSVECDistance(&verts[edges[i].a].pos, &verts[edges[i].b].pos);
            edges[i].extra = 0.0f;
        }
        gFenceRopeSystem->Init(nv, verts, ne, edges, np, pins);
    }
}

// Runs Obstacle::Update; while the pole is awake it zeroes vel, scales avel by 0.9f, adds 0.1f times (mtx.rot.y x
// restPose.rot.y) to avel when mtx.rot.y.y is under 0.92f, and keeps mtx.pos at the rest position.
void FencePole::Update(void) {
    Obstacle::Update();
    if (awake) {
        vel.x = 0.0f;
        vel.y = 0.0f;
        vel.z = 0.0f;
        ScaleVector(&avel, avel, 0.9f);
        ValVec3 c;
        PSVECCrossProduct(&mtx.rot.y, &restPose.rot.y, &c);
        if (mtx.rot.y.y < 0.92f) {
            AddScaledVec3(&avel, avel, c, 0.1f);
        }
        mtx.pos = restPose.pos;
    }
}



// A fence pole's draw state in the frame buffer (FencePole::FillDrawState writes it).
// Writes this obstacle's draw state into the frame buffer: its pose (blended from the previous one when the
// draw falls between physics steps) and part id; links also work out both anchor points.
void FencePole::FillDrawState(u8* buf) {
    RigidBody::FillDrawState(buf);
    if (prev) {
        ValVec3 a;
        ToWorld(&a, &anchor, &mtx);
        ValVec3 b;
        ToWorld(&b, &prev->anchor, &prev->mtx);
    }
}

// Samples the fence rope and sends each linked post pair its span of points.
void SampleFenceRopePoints(void) {
    if (gFenceRopeSystem) {
        RVec3 out[0x13C];
        Fence m;
        s32 n = 0x13C;
        gFenceRopeSystem->StepAndGetPoints(out, &n, RVec3(0.0f, -10000.0f, 0.0f), RVec3(0.0f, 1.0f, 0.0f),
                                           RVec3(0.0f, 0.0f, 0.0f), RVec3(0.0f, 0.0f, 0.0f));
        for (int i = 0; i < gFencePoleCount; i++) {
            FencePole* next;
            FencePole* post;
            post = gFencePoles[i];
            next = post->prev;
            if (next) {
                int first = next->ropeIndex;
                int last = post->ropeIndex;
                m.type = 0;
                m.id = i;
                m.count = last - first + 1;
                for (int k = 0; k < m.count; k++) {
                    m.posts[k] = out[first + k];
                }
                AppendPhysMsg(kPhysMsgFence, &m, sizeof(m));
            }
        }
    }
}

// Unused: the hitch would store both attachment points and the object at the far end,
// if any. Use the supplied spring stiffness and extension limit. Set damping to 0.002
// times the stiffness. Start with zero rest length and load. Keep the hitch on the
// same object and leave the horizontal distance unchanged.
void InitHitch(Hitch* hitch, const RVec3* other_point, RigidBody* other, const RVec3* local_point, f32 x, f32 y) {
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

// Unused: the hitch would join the trailer and truck at one shared point, or anchor
// the trailer there if no truck were supplied. The spring would have zero rest length.
void AttachHitchToBody(Hitch* hitch, const RVec3* a, RigidBody* body, f32 x, f32 y) {
    RVec3 w;
    RVec3 l;
    hitch->owner->Xform(&w, a);
    if (body) {
        InverseTransformPoint(&l, w, &body->mtx);
    } else {
        l = w;
    }
    InitHitch(hitch, &l, body, a, x, y);
}


// Unused: the hitch would take the initial distance between the two attachment points
// as its rest length. The far end could be on another object or fixed in the world.
void AttachHitch(Hitch* hitch, const RVec3* a, RigidBody* other, const RVec3* b, f32 x, f32 y) {
    RVec3 wa;
    RVec3 wb;
    RVec3 d;
    hitch->owner->Xform(&wa, a);
    if (other) {
        other->Xform(&wb, b);
    } else {
        wb = *b;
    }
    SubtractVec3(&d, wb, wa);
    hitch->stretch = PSVECMag(&d);
    f32 len = hitch->stretch;
    InitHitch(hitch, b, other, a, x, y);
    hitch->stretch = len;
}


static const struct {
    // A hitch this short or shorter gets no damping.
    f32 value;
    // Never read.
    u32 reserved;
} MinJointLength = {0.001f, 0};

// Unused: the hitch would measure the horizontal distance between its ends and record
// how far the full distance exceeds or falls short of the rest length. Dampen relative
// motion only at distances above 0.001 units and below the rest length plus the allowed
// extension. Within those limits, pull the ends together only beyond the rest length.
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
    SubtractVec3(&d, wb, wa);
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
        ScaleVector(&dir, d, inv);
        hitch->owner->VelAt(&va, &wa);
        if (hitch->other) {
            hitch->other->VelAt(&vb, &wb);
        } else {
            vb.x = 0.0f;
            vb.y = 0.0f;
            vb.z = 0.0f;
        }
        SubtractVec3(&dv, vb, va);
        f32 c = hitch->damp;
        ScaleVector(&force, dv, c);
        if (len > hitch->stretch) {
            f32 k = hitch->k * (len - hitch->stretch);
            AddScaledVec3(&force, force, dir, k);
        }
        hitch->owner->AddForceAt(force, wa);
        if (hitch->other) {
            ScaleVector(&force, force, -1.0f);
            hitch->other->AddForceAt(force, wa);
        }
    }
}

// Runs but does nothing: no wobbling posts, so setup creates no rope system.
void InitObstacleParticles(void) { CreateObstacleParticles(); }

// Runs but does nothing: there is no rope system to sample before the trucks move.
void SampleFenceRopes(void) { SampleFenceRopePoints(); }


// Passes the hit on to a linked obstacle: the velocity scaled by 5.0f, applied at a point 0.8f of the way from the hit
// point toward that obstacle's position, with the same force and extra.
void HitVisit::Visit(Obstacle* obstacle) {

    RVec3 push;
    f32 scale = 5.0f;
    ScaleVector(&push, v, scale);
    RVec3 adjusted(Lerp(at.x, obstacle->mtx.pos.x, 0.8f), Lerp(at.y, obstacle->mtx.pos.y, 0.8f),
                   Lerp(at.z, obstacle->mtx.pos.z, 0.8f));

    obstacle->OnHit(&push, &adjusted, force, extra);
}
