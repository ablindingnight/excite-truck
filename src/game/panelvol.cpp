// Loose truck panels in Excite Race, Challenge, Versus and Tutorial. Race setup reserves 12 bodies.
// A panel that breaks off gets its own motion. A part still hanging on a hinge stays with cardmg.
// 1. ShedPanel takes the first free body, or reuses the oldest panel when all are busy. The truck
//    supplies the model, part mask and body color. A body stays busy with that truck until reset or reuse.
// 2. Build four corners from the part's box, spanning Z and the wider of X and Y. Link the edges and
//    both diagonals. The corners inherit the truck's speed and spin. Unused: pins to the truck.
//    All 17 damage definitions request zero pins.
// 3. On an active update, use the ground under the panel and the force on it to step the corners.
//    Fit the body back to them for drawing. Without a ground hit the corners skip that step.
// Physics reset frees the slots for reuse. The particle systems stay allocated until the bodies are deleted.
// Talks to: world and phystask create the bodies, cardmg sheds parts, ppsys moves the corners,
// and rigid, sphcoll and ground supply the body, collision shape and terrain contact.
#include "game/mem.h"
#include "game/phystask.h"
#include "game/physics.h"
#include <string.h>

#include "game/common.h"
#include "game/panelvol.h"
#include "game/cardmg.h"
#include "game/ground.h"
#include "game/valmatrix_mul.h"
#include "game/moduletag.h"
#include "game/red.h"

#include "game/units.h"
#include <revolution/MTX/vec.h>
#include "game/rvec.h"
#include "game/rmtx.h"
#include "game/psys.h"
#include "game/collvol.h"
#include "game/rigid.h"
#include "game/mat3_inl.h"
#include "game/carbody.h"
#include "game/mathutil.h"

#include "game/shapes.h"
#include "game/vec3_inl.h"

struct RPacket;
class CollShape;

// The render state, written at the body's offset in the frame buffer.
struct PanelPose : PhobPose {
    s32 model;  // offset 0x34
    s32 part;   // offset 0x38
    // The body colour, copied from PanelVol::car.
    s32 car;    // offset 0x3C
};

class PanelVol : public RigidBody {
public:
    PanelVol(void);
    virtual void Init(BodyDesc* d);
    virtual ~PanelVol(void);
    virtual void Reset(void);
    virtual void Update(void);
    virtual void FillDrawState(u8* buf);
    virtual int IsActive(void);
    // The radius of the panel's collision shape.
    static const f32 kShapeRadius;
    // Supplies the panel collision shape's fixed radius of 0.25, separate from the corner collision radii.
    static f32 ShapeRadius(void) { return kShapeRadius; }
    // Allocates the panel's RAGD collision shape using its matrix, particle strip and fixed radius.
    CollShape* NewShape(void) { return new ("panelvol") RagdollShape(&mtx, strip, this, ShapeRadius()); }
    CarBody* owner;     // offset 0x1EC
    s32 model;     // offset 0x1F0
    s32 part;      // offset 0x1F4
    // The owner's body colour (not a car number).
    s32 car;       // offset 0x1F8
    // f1FC to f210 are set by Init and never read.
    f32 f1FC;      // offset 0x1FC
    f32 f200;      // offset 0x200
    f32 f204;      // offset 0x204
    f32 f208;      // offset 0x208
    f32 f20C;      // offset 0x20C
    f32 f210;      // offset 0x210
    PSysObj* strip; // offset 0x214
    // When it was shed (-1000 if free); ShedPanel reuses the oldest.
    f32 lastUsed;  // offset 0x218
    s32 org;       // offset 0x21C: corner indices: origin, then two edges
    s32 e0a;       // offset 0x220
    s32 e0b;       // offset 0x224
    s32 e1a;       // offset 0x228
    s32 e1b;       // offset 0x22C
    ValMatrix rest;     // offset 0x230: the body relative to the corner frame
    // The ground point under it, 5 inches up its normal; the strip is stepped with it.
    RVec3 pos;     // offset 0x260
    // The ground normal, smoothed (9/10 of the old kept each update).
    RVec3 dir;     // offset 0x26C
};

s32 gPanelVolCount;  // bodies in the pool
PanelVol* gPanelVols[16];

// DUMP_DATA kPanelEdges {s32,s32,s32,s32}
static const PEdgeDesc kPanelEdges[6] = {
#include "dumpdata/kPanelEdges.inc"
};

// modeinl.cpp holds the copy of this function that the game keeps.
inline f32 SquareFloat(f32 x) { return x * x; }

void SetRMtxIdentity(ValMatrix* m);

// Clears owner, sets model to -1, appends this panel to gPanelVols and creates its strip with CreatePSysObj.
inline PanelVol::PanelVol(void) {
    owner = 0;
    model = -1;
    gPanelVols[gPanelVolCount++] = this;
    strip = CreatePSysObj(4, 6, 2);
}

// Stands in for a function the linker stripped.
// What it did is unknown.
int fn_panelvol_Consts(f32 x) { return (x == 0.0f) + (x == 1.0f); }

// Creates a panel body for a Panl record. Its constructor registers it in the pool with no owner.
CollVolume* CreatePanelVolume(void) { return new ("panel") PanelVol; }

// Reads physics time to stamp a panel so a full pool can reuse the oldest one.
inline f32 GetPanelTime(void) { return gPhysicsTime; }

// Reads the source car model for a shed panel. Reset clears the owner first, so its model lookup is skipped.
inline s32 GetPanelCarModel(CarBody* car) { return car->model; }

// Reads the owner's color for the panel draw state's car field.
inline s32 GetCarBodyColor(CarBody* car) { return car->color; }

// Copies the collision volume offset and explicitly calls the empty CollVolume::PostUpdate base method.
inline void SetCollVolumeOffset(CollVolume* volume, const ValVec3* off) {
    volume->offset = *off;
    volume->CollVolume::PostUpdate();
}

// Returns sub[i] for indices from zero through nAdded - 1 and null otherwise.
inline CollShape* GetCollVolumeShape(CollVolume* volume, int i) {
    if (i >= 0 && i < volume->nAdded) {
        return volume->sub[i];
    }
    return 0;
}

// Reads the first shape's type. The panel has a RAGD shape, so setup skips the SPHR center adjustment.
inline u32 GetCollisionShapeType(CollShape* shape) { return shape->type; }

// Moves a sphere collision shape's center and applies its owning
// collision volume's offset when present.
inline void UpdateSphereCenter(CollShape* shape, const RVec3* center) {
    SphereShape* sphere = (SphereShape*)shape;
    sphere->center.x = center->x;
    sphere->center.y = center->y;
    sphere->center.z = center->z;
    if (sphere->owner) {
        AddCollVolumeOffset(sphere->owner, &sphere->center);
    }
}

// Rotates a local offset by the frame's rotation and adds it to the frame position.
inline void MoveFrameLocal(ValMatrix* m, const RVec3* v) {
    RVec3 t;
    MulVec(&t, v, &m->rot.x);
    AddVec3(&m->pos, m->pos, t);
}

// Copies the supplied matrix into the collision volume and calls Transform to update its world pose.
inline void SetCollVolumeMatrix(CollVolume* volume, const ValMatrix* m) {
    volume->mtx = *m;
    volume->Transform();
}

// Gives panel setup the ground hint array so it can reset the first entry to -1 before ground queries.
inline s16* GetVolumeGroundHint(CollVolume* volume) { return volume->hint; }

// Rebuilds the rows of m as unit, perpendicular vectors: x is normalised, y is z cross x normalised, z is x cross y.
inline void OrthonormalizeMatrix(Mat3* m) {
    Mat3 basis;
    basis.x.Set(m->x.x, m->x.y, m->x.z);
    basis.z.Set(m->z.x, m->z.y, m->z.z);
    PSVECCrossProduct(&basis.z, &basis.x, &basis.y);
    PSVECNormalize(&basis.x, &basis.x);
    PSVECNormalize(&basis.y, &basis.y);
    PSVECCrossProduct(&basis.x, &basis.y, &basis.z);
    m->x.Set(basis.x);
    m->y.Set(basis.y);
    m->z.Set(basis.z);
}

// Uses an identity basis when the panel edge cross product has squared length at most 0.01 squared.
inline void ResetMat3Scale(Mat3* m) { m->SetScale(1.0f); }

// Uses two edges from the origin corner as the frame axes. A cross product of length at most 0.01
// gives identity rotation. Otherwise orthonormalize the frame, then place the saved body transform in it.
inline void CalculatePanelMatrix(PanelVol* panel, ValMatrix* out, const RVec3* pts) {
    ValMatrix m;
    m.pos = pts[panel->org];
    SubtractVec3(&m.rot.x, pts[panel->e0b], pts[panel->e0a]);
    SubtractVec3(&m.rot.y, pts[panel->e1b], pts[panel->e1a]);
    CalculateVectorCrossProduct(&m.rot.z, m.rot.x, m.rot.y);
    if (GetVec3SquaredLength(m.rot.z) > SquareFloat(0.01f)) {
        OrthonormalizeMatrix(&m.rot);
    } else {
        ResetMat3Scale(&m.rot);
    }
    MulRigidMtx(out, panel->rest, &m);
}

// Supplies the source body's angular velocity when setting the initial velocity of each panel particle.
inline const RVec3* GetBodyAngVel(RigidBody* car) { return &car->avel; }

// Gives the four corners the truck's motion. Unused: pinning corners to the truck (see top).
static inline void SetupPanel(PanelVol* panel, CarBody* car, s32 part, const ValVec3* off, const ValVec3* lo,
                              const ValVec3* hi, int n, const s32* ids) {
    int i;
    panel->lastUsed = GetPanelTime();
    panel->owner = car;
    panel->model = GetPanelCarModel(car);
    panel->part = part;
    panel->car = GetCarBodyColor(panel->owner);
    SetCollVolumeOffset(panel, off);
    RVec3 neg;
    ScaleVector(&neg, *off, -1.0f);
    CollShape* shape = GetCollVolumeShape(panel, 0);
    if (shape && GetCollisionShapeType(shape) == 'SPHR') {
        UpdateSphereCenter(shape, &neg);
    }
    ValMatrix m = *car->World();
    MoveFrameLocal(&m, &neg);
    SetCollVolumeMatrix(panel, &m);
    panel->vel.Set(0.0f, 0.0f, 0.0f);
    panel->avel.Set(0.0f, 0.0f, 0.0f);
    ResetGroundHint(GetVolumeGroundHint(panel));
    // Connect the four panel corners around the perimeter and across both diagonals.
    PanelVert verts[4];
    PEdgeDesc edges[6] = {
        {0, 1, 0, 0}, {1, 3, 0, 0}, {3, 2, 0, 0}, {2, 0, 0, 0}, {0, 3, 0, 0}, {1, 2, 0, 0},
    };
    RVec3 a;
    RVec3 b;
    AddVec3(&a, *lo, *off);
    AddVec3(&b, *hi, *off);
    panel->org = 0;
    panel->e0a = 0;
    panel->e0b = 1;
    panel->e1a = 0;
    panel->e1b = 2;
    SetRMtxIdentity(&panel->rest);
    // Span Z and the larger of X and Y, choosing X on a tie.
    int xb = 1;
    int yb = 4;
    const RVec3* av;
    int zb = 2;
    if (b.y - a.y > b.x - a.x) {
        yb = 1;
        zb = 2;
        xb = 4;
    }
    for (i = 0; i < 4; i++) {
        RVec3 c((i & xb) ? a.x : b.x, (i & yb) ? a.y : b.y, (i & zb) ? a.z : b.z);
        TransformPointByMtx(&verts[i].pos, c, &m);
        verts[i].mass = Lb(10.0f);
        verts[i].collision_radius = In(5.0f);
    }
    RVec3 pts[4];
    for (int k = 0; k < 4; k++) {
        pts[k] = verts[k].pos;
    }
    ValMatrix frame;
    CalculatePanelMatrix(panel, &frame, pts);
    CalculateRelativeTransform(&panel->rest, m, &frame);
    PPinDesc links[2];
    for (i = 0; i < n; i++) {
        links[i].idx = ids[i];
        links[i].mtx = car->Mtx();
        links[i].at = 0;
    }
    panel->strip->Init(4, verts, 6, edges, n, links);
    av = GetBodyAngVel(car);
    const ValMatrix* cm = car->Mtx();
    SetPanelVelocity(panel->strip, car->Vel(), &cm->pos, av);
}

// Returns 0 if the box corners agree within FLT_EPSILON on all three axes. Assumes the pool has bodies.
// Takes the first free one, or the last tied for oldest, sets up the panel and returns 1.
int ShedPanel(CarBody* car, s32 part, const ValVec3* off, const ValVec3* lo, const ValVec3* hi, int n, const s32* ids) {
    if (FAbs(lo->x - hi->x) <= FLT_EPSILON && FAbs(lo->y - hi->y) <= FLT_EPSILON &&
        FAbs(lo->z - hi->z) <= FLT_EPSILON) {
        return 0;
    }
    PanelVol* p = 0;
    int i;
    for (i = 0; i < gPanelVolCount; i++) {
        if (gPanelVols[i]->owner == 0) {
            p = gPanelVols[i];
            break;
        }
    }
    if (!p) {
        p = gPanelVols[0];
        f32 best = p->lastUsed;
        for (i = 0; i < gPanelVolCount; i++) {
            if (gPanelVols[i]->lastUsed <= best) {
                best = gPanelVols[i]->lastUsed;
                p = gPanelVols[i];
            }
        }
    }
    if (p) {
        SetupPanel(p, car, part, off, lo, hi, n, ids);
        return 1;
    }
    return 0;
}

// Decrements the panel volume count and deletes the panel's particle system.
PanelVol::~PanelVol(void) {
    gPanelVolCount--;
    DeletePSysObj(strip);
}

// Sets the panel up as a 100 lb rigid body (100 lb ft^2 of inertia on each axis) of the description's kind, fills f1FC
// to f210 with fixed values, adds its RagdollShape (NewShape) and turns off ground collision.
void PanelVol::Init(BodyDesc* d) {
    RigidDesc desc;
    memset(&desc, 0, sizeof(desc));
    desc.size = sizeof(desc);
    desc.kind = d->kind;
    desc.mass = Lb(100.0f);
    desc.ix = Lb(100.0f) * Sq(Ft(1.0f));
    desc.iy = Lb(100.0f) * Sq(Ft(1.0f));
    desc.iz = Lb(100.0f) * Sq(Ft(1.0f));
    RigidBody::Init(&desc);
    f1FC = 0.0f;
    f200 = 0.0f;
    f204 = 2.0f;
    f208 = 0.0f;
    f20C = 3.0f;
    f210 = -0.2f;
    RVec3 c(0.0f, 0.0f, 0.0f);
    CollShape* shape = NewShape();
    AddShape(shape);
    uses_ground_collision = 0;
}

const f32 PanelVol::kShapeRadius = 0.25f;

// Frees the panel (no owner, model and part -1, car 0, lastUsed -1000), resets the rigid body and parks it at rest at
// (0, -500, 0) with an identity rotation; pos goes to (0, -1000, 0) and dir to (0, 1, 0).
void PanelVol::Reset(void) {
    owner = 0;
    lastUsed = -1000.0f;
    if (owner) {
        model = GetPanelCarModel(owner);
    } else {
        model = -1;
    }
    RigidBody::Reset();
    ValMatrix m;
    m.rot.Identity();
    m.pos.x = 0.0f;
    m.pos.z = 0.0f;
    m.pos.y = -500.0f;
    part = -1;
    car = 0;
    mtx = m;
    Transform();
    vel.x = 0.0f;
    vel.y = 0.0f;
    vel.z = 0.0f;
    avel.x = 0.0f;
    avel.y = 0.0f;
    avel.z = 0.0f;
    pos.x = 0.0f;
    pos.y = -1000.0f;
    pos.z = 0.0f;
    dir.x = 0.0f;
    dir.y = 1.0f;
    dir.z = 0.0f;
}

// Reports whether a car currently owns this detached panel.
int PanelVol::IsActive(void) { return owner != 0; }

// For a panel with an owner and a strip: flushes the force and torque, finds the ground under the body (stops when
// there is none), lifts that point 5 in along the normal and blends the normal into dir (10% new), steps the strip
// with them and the force as the push, and fits the body's matrix to the strip's corners (CalculatePanelMatrix).
void PanelVol::Update(void) {
    if (!owner) {
        return;
    }
    if (!strip) {
        return;
    }
    RVec3 f;
    RVec3 t;
    Flush(&f, &t);
    s32 n = 8;
    s32 id;
    RVec3 p = mtx.pos;
    RVec3 nrm;
    if (!GetGroundAt(hint, &p, &nrm, &id)) {
        return;
    }
    f32 xv = nrm.x;
    f32 k = In(5.0f);
    p.x += xv * k;
    p.y += nrm.y * k;
    p.z += nrm.z * k;
    nrm.x *= 1.0f - 0.9f;
    nrm.y *= 1.0f - 0.9f;
    nrm.z *= 1.0f - 0.9f;
    AddScaledVec3(&nrm, nrm, dir, 0.9f);
    PSVECNormalize(&nrm, &nrm);
    pos = p;
    dir = nrm;
    RVec3 pts[8];
    strip->StepAndGetPoints(pts, &n, p, nrm, f, t);
    int i;
    for (i = 0; i < n; i++) {
        RVec3 a = pts[i];
        RVec3 b = a;
        b.y += 0.2f;

    }
    ValMatrix w;
    CalculatePanelMatrix(this, &w, pts);
    mtx = w;
    Transform();
}

// Fills the rigid body draw state first, then writes the model, part and car to the panel pose.
void PanelVol::FillDrawState(u8* buf) {
    RigidBody::FillDrawState(buf);
    PanelPose* draw_state = (PanelPose*)(buf + draw_state_offset);
    draw_state->model = model;
    draw_state->part = part;
    draw_state->car = car;
}
