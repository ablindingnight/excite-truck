// Panel volumes (0x801BF214-0x801C109C): loose body panels ("panelvol"). A pool of rigid bodies, each a
// quad that a car sheds (Attach): the quad is built from a box on the car, hangs off a cloth/strip
// simulation (CreatePSysObj handle) and is re-fitted to the simulated corners every update. A body
// is reused when free, else the oldest one is taken. Names are guesses apart from the strings.
// Talks to: ppsys (cloth solver), rigid, sphcoll, collvol, ground.
#include "game/lerpmtx.h"
#include "game/matrixutil.h"
#include <string.h>


#include "game/common.h"
#include "game/ground.h"
#include "game/vec3_inl.h"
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
#include "game/tscale.h"


#include "game/shapes.h"

struct RPacket;
class CollShape;

// The render state, written at the body's offset in the frame buffer.
struct PanelPose {
    ValMatrix mtx;   // offset 0x0
    s16 hint;   // offset 0x30
    s32 model;  // offset 0x34
    s32 part;   // offset 0x38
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
    RigidBody* owner;   // offset 0x1EC
    s32 model;     // offset 0x1F0
    s32 part;      // offset 0x1F4
    s32 car;       // offset 0x1F8
    f32 f1FC;      // offset 0x1FC
    f32 f200;      // offset 0x200
    f32 f204;      // offset 0x204
    f32 f208;      // offset 0x208
    f32 f20C;      // offset 0x20C
    f32 f210;      // offset 0x210
    void* strip;   // offset 0x214
    f32 lastUsed;  // offset 0x218
    s32 org;       // offset 0x21C: corner indices: origin, then two edges
    s32 e0a;       // offset 0x220
    s32 e0b;       // offset 0x224
    s32 e1a;       // offset 0x228
    s32 e1b;       // offset 0x22C
    ValMatrix rest;     // offset 0x230: the body relative to the corner frame
    RVec3 pos;     // offset 0x260
    RVec3 dir;     // offset 0x26C
};

struct PanelVert {
    RVec3 p;  // offset 0x0
    f32 u;    // offset 0xC
    f32 v;    // offset 0x10
};

struct PanelEdge {
    s32 a;
    s32 b;
    s32 c;
    s32 d;
};

struct PanelLink {
    s32 id;
    const ValMatrix* mtx;
    s32 c;
};

struct Vec3C {
    Vec3C(void);
    RVec3 v;
};

s32 gPanelVolCount;  // bodies in the pool
PanelVol* gPanelVols[16];

extern f32 gPhysicsTime;    // time
extern f32 gPhysicsTickAlpha;    // tick alpha
extern f32 __float_epsilon[];  // FLT_EPSILON

// DUMP_DATA kPanelEdges {s32,s32,s32,s32}
static const PanelEdge kPanelEdges[6] = {
#include "dumpdata/kPanelEdges.inc"
};
void* operator new(size_t size, const char* name);
void operator delete(void* p);

namespace {
extern const f32 kPanelShapeRadius;
// Radius query (name/API unproven), parsed before its initializer is visible.
static inline f32 PanelShapeRadius() { return kPanelShapeRadius; }
}

extern "C" {
inline f32 SquareFloat(f32 x) { return x * x; }
void SetRMtxIdentity(ValMatrix* m);

void* CreatePSysObj(int verts, int edges, int links);
void DeletePSysObj(void* sys);
void InitPSys(void* sys, int vertex_count, PanelVert* vertices, int edge_count, const PanelEdge* edges, int pin_count, PanelLink* pins);
void SetPanelVelocity(void* sys, const RVec3* vel, const RVec3* center, const RVec3* avel);
int GetGroundAt(s16* h, RVec3* p, RVec3* n, s32* id);

}


static inline void Orthonormalize(Mat3* m) {
    RVec3 a(m->x.x, m->x.y, m->x.z);
    RVec3 b;
    RVec3 c(m->z.x, m->z.y, m->z.z);
    PSVECCrossProduct(&c, &a, &b);
    PSVECNormalize(&a, &a);
    PSVECNormalize(&b, &b);
    PSVECCrossProduct(&a, &b, &c);
    m->x.x = a.x;
    m->x.y = a.y;
    m->x.z = a.z;
    m->y.x = b.x;
    m->y.y = b.y;
    m->y.z = b.z;
    m->z.x = c.x;
    m->z.y = c.y;
    m->z.z = c.z;
}


inline PanelVol::PanelVol(void) {
    owner = 0;
    model = -1;
    gPanelVols[gPanelVolCount++] = this;
    strip = CreatePSysObj(4, 6, 2);
}

extern "C" {

// Stands in for a function the linker stripped: the unit's constant pool starts with 0 and 1, which nothing before
// ShedPanel's -1 uses. What it did is unknown.
int fn_panelvol_Consts(f32 x) { return (x == 0.0f) + (x == 1.0f); }

PanelVol* CreatePanelVolume(void) { return new ("panel") PanelVol; }


inline f32 GetPanelTime(void) { return gPhysicsTime; }

inline s32 GetPanelCarModel(RigidBody* car) { return ((CarBody*)car)->model; }

inline s32 fn_801C0168(RigidBody* car) { return ((CarBody*)car)->f5A4; }

inline void SetCollVolumeOffset(CollVolume* volume, const RVec3* off) {
    volume->offset = *off;
    volume->CollVolume::PostUpdate();
}

inline CollShape* GetCollVolumeShape(CollVolume* volume, int i) {
    if (i >= 0 && i < volume->nAdded) {
        return volume->sub[i];
    }
    return 0;
}

inline u32 GetCollisionShapeType(CollShape* shape) { return shape->type; }

inline void UpdateSphereCenter(CollShape* shape, const RVec3* center) {
    SphereShape* sphere = (SphereShape*)shape;
    sphere->center.x = center->x;
    sphere->center.y = center->y;
    sphere->center.z = center->z;
    if (sphere->owner) {
        AddCollVolumeOffset((u8*)sphere->owner, &sphere->center);
    }
}

inline void MoveFrameLocal(ValMatrix* m, const RVec3* v) {
    RVec3 t;
    MulVec(&t, v, &m->rot.x);
    m->pos.x = m->pos.x + t.x;
    m->pos.y = m->pos.y + t.y;
    m->pos.z = m->pos.z + t.z;
}

inline void SetCollVolumeMatrix(CollVolume* volume, const ValMatrix* m) {
    volume->mtx = *m;
    volume->Transform();
}

inline s16* GetVolumeGroundHint(CollVolume* volume) { return volume->hint; }

inline void CalculateVectorCrossProduct(ValVec3* out, const ValVec3* a, const ValVec3* b) { PSVECCrossProduct(a, b, out); }

inline void OrthonormalizeMatrix(Mat3* m) { Orthonormalize(m); }

inline void ResetMat3Scale(Mat3* m) { m->SetScale(1.0f); }

inline void MulRigidMtx(ValMatrix* out, const ValMatrix* a, const ValMatrix* b) {
    TransformPointByMtx(&out->pos, a->pos, b);
    Mat3Mul(&out->rot, &a->rot, &b->rot);
}

inline void CalculatePanelMatrix(PanelVol* panel, ValMatrix* out, const RVec3* pts) {
    ValMatrix m;
    m.pos = pts[panel->org];
    SubtractVec3(&m.rot.x, pts[panel->e0b], pts[panel->e0a]);
    SubtractVec3(&m.rot.y, pts[panel->e1b], pts[panel->e1a]);
    CalculateVectorCrossProduct(&m.rot.z, &m.rot.x, &m.rot.y);
    if (GetVec3SquaredLength(m.rot.z) > SquareFloat(0.01f)) {
        OrthonormalizeMatrix(&m.rot);
    } else {
        ResetMat3Scale(&m.rot);
    }
    MulRigidMtx(out, &panel->rest, &m);
}

// out = a relative to b: a's basis times b's transposed basis, and a's position in b's frame.
inline void CalculateRelativeTransform(ValMatrix* out, const ValMatrix* a, const ValMatrix* b) {
    RMat33 t = b->rot;
    t.Transpose();
    MultiplyMat3(&out->rot, &a->rot, &t);
    InverseTransformPoint(&out->pos, a->pos, b);
}

inline const RVec3* GetBodyAngVel(RigidBody* car) { return &car->avel; }

static inline void SetupPanel(PanelVol* panel, RigidBody* car, s32 part, const RVec3* off, const RVec3* lo, const RVec3* hi, int n, const s32*& ids) {
    int i;
    panel->lastUsed = GetPanelTime();
    panel->owner = car;
    panel->model = GetPanelCarModel(car);
    panel->part = part;
    panel->car = fn_801C0168(panel->owner);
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
    PanelVert verts[4];
    PanelEdge edges[6] = {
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
        TransformPointByMtx(&verts[i].p, c, &m);
        verts[i].u = Lb(10.0f);
        verts[i].v = In(5.0f);
    }
    RVec3 pts[4];
    for (int k = 0; k < 4; k++) {
        pts[k] = verts[k].p;
    }
    ValMatrix frame;
    CalculatePanelMatrix(panel, &frame, pts);
    CalculateRelativeTransform(&panel->rest, &m, &frame);
    PanelLink links[2];
    for (i = 0; i < n; ids++, i++) {
        links[i].id = *ids;
        links[i].mtx = ((RaceCarRec*)car)->Mtx();
        links[i].c = 0;
    }
    InitPSys(panel->strip, 4, verts, 6, edges, n, links);
    av = GetBodyAngVel(car);
    const ValMatrix* cm = ((RaceCarRec*)car)->Mtx();
    SetPanelVelocity(panel->strip, car->Vel(), &cm->pos, av);
}

int ShedPanel(RigidBody* car, s32 part, const RVec3* off, const RVec3* lo, const RVec3* hi, int n, const s32* ids) {
    if ((f32)__fabs(lo->x - hi->x) <= __float_epsilon[0] && (f32)__fabs(lo->y - hi->y) <= __float_epsilon[0] &&
        (f32)__fabs(lo->z - hi->z) <= __float_epsilon[0]) {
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

}  // extern "C"

PanelVol::~PanelVol(void) {
    gPanelVolCount--;
    DeletePSysObj(strip);
}

namespace {
// Template instantiation places the allocation tag after the vtable.
template <class T> struct PanelAllocTag {
    static char text[];
};
}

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
    CollShape* shape = new (PanelAllocTag<PanelVol>::text) RagdollShape(&mtx, strip, this, PanelShapeRadius());
    AddShape(shape);
    uses_ground_collision = 0;
}

namespace {
const f32 kPanelShapeRadius = 0.25f;
}

void PanelVol::Reset(void) {
    owner = 0;
    lastUsed = -1000.0f;
    if (owner) {
        model = (s32)owner;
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

int PanelVol::IsActive(void) { return owner != 0; }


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
    TAddSTo(&nrm, &dir, 0.9f);
    PSVECNormalize(&nrm, &nrm);
    pos = p;
    dir = nrm;
    RVec3 pts[8];
    StepPSysAndGetPoints((PSys*)strip, pts, &n, p, nrm, f, t);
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



void PanelVol::FillDrawState(u8* buf) {
    PanelPose* out = (PanelPose*)(buf + draw_state_offset);
    InterpolateDrawPose(out->mtx, prev, world, gPhysicsTickAlpha);
    out->hint = hint[0];
    PanelPose* q = (PanelPose*)(buf + draw_state_offset);
    q->model = model;
    q->part = part;
    q->car = car;
}

namespace {
template <class T> char PanelAllocTag<T>::text[] = "panelvol";
}
