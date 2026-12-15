// Driver model (0x801FFB08-0x80202218): the rider skeleton helpers ("butt", "wheel", "Lhand",
// "Rhand", "hand", "neck", "drivmod: can't find helper %s in %s"), pose blending and teardown.
// Names are guesses apart from the strings.
// The rider figure in the truck; its pose blends from the car's motion.
// Talks to: boneset, joint, model, carmodel (owner).
#include "game/common.h"
#include "game/log.h"
#include "game/tadds.h"
#include "game/moduletag.h"
#include "game/carbody.h"
#include "game/units.h"
#include <revolution/MTX/vec.h>
#include "game/math_types.h"
#include "game/plainvec.h"
#include "game/rvec.h"
#include "game/psys.h"
#include <string.h>
#include "game/mathutil.h"
#include "game/vecmul.h"
#include "game/rotvec.h"
#include <math.h>


extern "C" {
int FindJointMatrixByName(u8* skel, const char* name, PlainValMatrix** bone);
void FreeJoint(u8* p);
void DeletePSysObj(u8* p);
void fn_801E598C(u8* p);
void mrModelUnload(u8* p);
}

void operator delete(void* p);

// A position that starts at the origin.
struct ZeroPos : ValVec3 {
    ZeroPos(void) {
        x = 0.0f;
        y = 0.0f;
        z = 0.0f;
    }
};

extern const char* gDriverModelName;

const char* gDriverModelName;
ZeroPos gMissingHelperPos;

extern "C" {

f32* GetDriverHelperPos(u8* skel, const char* name) {
    PlainValMatrix* bone;
    if (!FindJointMatrixByName(skel, name, &bone)) {
        DebugPrint("drivmod: can't find helper %s in %s", name, gDriverModelName);
        return &gMissingHelperPos.x;
    }
    return &bone->origin.x;
}

void fn_801FFB6C(void) {}

void fn_801FFB70(void) {}

}  // extern "C"

// DMtx: common.h's PlainValMatrix (DVec3: valvec3.h's ValVec3).
// One posed skeleton bone (CopyBoneSet output, 0x38 bytes).
struct DBone {
    PlainValMatrix m;        // offset 0x0
    u8 pad30[0x8];
};

// Particle-system descriptors (ppsys.cpp).
struct DVertDesc {
    DVertDesc(void) {}
    DVertDesc(const ValVec3& p, f32 a, f32 b) : pos(p), w34(a), w30(b) {}
    ValVec3 pos;  // offset 0x0
    f32 w34;    // offset 0xC
    f32 w30;    // offset 0x10
};

struct DEdgeDesc {
    s32 a;      // offset 0x0
    s32 b;      // offset 0x4
    f32 extra;  // offset 0x8
    f32 stiff;  // offset 0xC: negative = slack
};

struct DPinDesc {
    s32 idx;           // offset 0x0
    const PlainValMatrix* mtx;   // offset 0x4
    const ValVec3* at;   // offset 0x8
};

// The driver model: its ragdoll, model, skeleton and the bike helpers it hangs from.
struct DriverModel {
    u8* sys;         // offset 0x0, the ragdoll particle system
    u8 active;       // offset 0x4
    s32 model;       // offset 0x8
    u8* skel;        // offset 0xC
    ValVec3 butt;      // offset 0x10, seat offset from the root bone
    u8* wheel;       // offset 0x1C
    u8* lhand;       // offset 0x20
    u8* rhand;       // offset 0x24
    u8* hand;        // offset 0x28
    u8 pad2C[0x4];
    f32 yaw;         // offset 0x30
    PlainValMatrix body;       // offset 0x34
    PlainValMatrix wheelMtx;   // offset 0x64
    PlainValMatrix rest;       // offset 0x94
    f32 fC4;         // offset 0xC4
    f32 fC8;         // offset 0xC8
    f32 fCC;         // offset 0xCC
};

extern "C" {
int ModelHasJoint(u8* skel, const char* name);
u8* CreateJoint(u8* skel, const char* name, int a);
u8* CreateChildJoint(u8* node, const char* name, int a);
s32 mrModelLoad(const char* name, int a, int b);
u8* GetModelBoneSet(s32 model);
void CopyBoneSet(u8* skel, DBone* out, int* n);
void GetJointPosition(ValVec3* out, u8* helper);
void GetJointMatrix(PlainValMatrix* out, u8* helper);
u8* CreatePSysObj(int nPart, int nStick, int nAnchor);
void InitPSys(u8* sys, int nv, const DVertDesc* v, int ne, const DEdgeDesc* e, int np, const DPinDesc* p);
}
void* operator new(size_t size, const char* name);

// out = in * m (row vector), safe when out aliases in.

extern "C" {

// Builds the driver model on skeleton skel: finds the wheel/hand helpers, poses the model and turns its hips,
// knees and feet (relative to the seat) into a 7-point ragdoll pinned to the bike.
// Helper names unproven: vector operations written as inlines, as the target evaluates them.
// Midpoint of two points, halves added lane by lane (name unproven).
static inline void MidPoint(ValVec3* out, const ValVec3* a, const ValVec3* b) {
    out->x = a->x / 2.0f;
    out->y = a->y / 2.0f;
    out->z = a->z / 2.0f;
    out->x += b->x / 2.0f;
    out->y += b->y / 2.0f;
    out->z += b->z / 2.0f;
}

// The componentwise vector lerp: Set evaluates its
// arguments right to left (z, y, x) and stores x, y, z, which is retail's order (names unproven).
static inline void LerpS(ValVec3* out, const ValVec3& a, const ValVec3& b, f32 t) {
    out->Set(Lerp(a.x, b.x, t), Lerp(a.y, b.y, t), Lerp(a.z, b.z, t));
}
DriverModel* CreateFullBodyDriverModel(const char* name, u8* skel, u8* opt) {
    gDriverModelName = name;
    if (!ModelHasJoint(skel, "butt")) {
        DebugPrint("drivmod: %s has no butt!", name);
        return 0;
    }
    DriverModel* driver_model = new ("drivrmod") DriverModel;
    memset(driver_model, 0, sizeof(DriverModel));
    driver_model->active = 1;
    driver_model->wheel = CreateJoint(skel, "wheel", -1);
    driver_model->lhand = CreateChildJoint(driver_model->wheel, "Lhand", -1);
    driver_model->rhand = CreateChildJoint(driver_model->wheel, "Rhand", -1);
    driver_model->hand = CreateJoint(skel, "hand", -1);
    driver_model->model = mrModelLoad("driver01.mod", 0, 0);
    driver_model->skel = GetModelBoneSet(driver_model->model);
    ValVec3 left_hand;
    GetJointPosition(&left_hand, driver_model->lhand);
    ValVec3 lfoot;
    lfoot.x = left_hand.x;
    lfoot.y = left_hand.y;
    lfoot.z = left_hand.z;
    ValVec3 right_hand;
    GetJointPosition(&right_hand, driver_model->rhand);
    ValVec3 rfoot;
    rfoot.x = right_hand.x;
    rfoot.y = right_hand.y;
    rfoot.z = right_hand.z;
    DBone bones[32];
    int n = 32;
    CopyBoneSet(driver_model->skel, bones, &n);
    PlainValMatrix* butt;
    if (!FindJointMatrixByName(skel, "butt", &butt)) {
        GamePanic("drivmod: can't get butt helper from %s", name);
    }
    driver_model->butt = butt->origin;
    f32 by = butt->basis.y.y;
    f32 bz = butt->basis.y.z;
    driver_model->yaw = atan2(bz, by);
    driver_model->butt.x -= bones[0].m.origin.x;
    driver_model->butt.y -= bones[0].m.origin.y;
    driver_model->butt.z -= bones[0].m.origin.z;
    // The four joints are copied from their bones first, then each is offset by the seat; the foot positions are
    // copied from their bones and then replaced by the foot-knee midpoints.
    ValVec3 lhip;
    ValVec3 lknee;
    ValVec3 rhip;
    ValVec3 rknee;
    lhip = bones[7].m.origin;
    rhip = bones[4].m.origin;
    lknee = bones[8].m.origin;
    rknee = bones[5].m.origin;
    lhip.x += driver_model->butt.x;
    lhip.y += driver_model->butt.y;
    lhip.z += driver_model->butt.z;
    rhip.x += driver_model->butt.x;
    rhip.y += driver_model->butt.y;
    rhip.z += driver_model->butt.z;
    lknee.x += driver_model->butt.x;
    lknee.y += driver_model->butt.y;
    lknee.z += driver_model->butt.z;
    rknee.x += driver_model->butt.x;
    rknee.y += driver_model->butt.y;
    rknee.z += driver_model->butt.z;
    lfoot = bones[9].m.origin;
    ValVec3 pelvis;
    ValVec3 left_leg_mid;
    LerpS(&left_leg_mid, lfoot, lknee, 0.5f);
    lfoot = left_leg_mid;
    ValVec3 right_leg_mid;
    rfoot = bones[6].m.origin;
    LerpS(&right_leg_mid, rfoot, rknee, 0.5f);
    rfoot = right_leg_mid;
    MidPoint(&pelvis, &lhip, &rhip);
    pelvis.y -= In(50.0f);
    driver_model->body.Identity();
    ValVec3 off;
    MulVecM(&off, &driver_model->butt, &driver_model->body.basis);
    driver_model->body.origin.x = driver_model->body.origin.x + off.x;
    driver_model->body.origin.y = driver_model->body.origin.y + off.y;
    driver_model->body.origin.z = driver_model->body.origin.z + off.z;
    driver_model->rest = driver_model->body;
    GetJointMatrix(&driver_model->wheelMtx, driver_model->wheel);
    DVertDesc verts[7] = {
        DVertDesc(lhip, 1.0f, 1.0f),
        DVertDesc(lknee, 1.0f, 1.0f),
        DVertDesc(lfoot, 1.0f, 1.0f),
        DVertDesc(rhip, 1.0f, 1.0f),
        DVertDesc(rknee, 1.0f, 1.0f),
        DVertDesc(rfoot, 1.0f, 1.0f),
        DVertDesc(pelvis, 1.0f, 1.0f),
    };
    DEdgeDesc edges[6] = {
        {0, 1, 0.0f, 0.0f}, {1, 2, 0.0f, 0.0f}, {3, 4, 0.0f, 0.0f},
        {4, 5, 0.0f, 0.0f}, {1, 6, -0.5f, 0.1f}, {4, 6, -0.5f, 0.1f},
    };
    DPinDesc pins[5] = {
        {0, &driver_model->rest, 0}, {2, &driver_model->wheelMtx, &left_hand}, {3, &driver_model->rest, 0}, {5, &driver_model->wheelMtx, &right_hand}, {6, &driver_model->body, 0},
    };
    u8* sys = CreatePSysObj(7, 6, 5);
    InitPSys(sys, 7, verts, 6, edges, 5, pins);
    driver_model->sys = sys;
    driver_model->fC4 = 0.0f;
    driver_model->fCC = 0.0f;
    driver_model->fC8 = 0.0f;
    return driver_model;
}

// The upper-body driver (skeletons with a "neck" and no "butt"; others use CreateFullBodyDriverModel): shoulders, hands and the
// points between them make the 7-point ragdoll.
DriverModel* CreateDriverModel(const char* name, u8* skel, u8* opt) {
    gDriverModelName = name;
    if (ModelHasJoint(skel, "butt")) {
        return CreateFullBodyDriverModel(name, skel, opt);
    }
    if (!ModelHasJoint(skel, "neck")) {
        return 0;
    }
    DriverModel* driver_model = new ("drivrmod") DriverModel;
    memset(driver_model, 0, sizeof(DriverModel));
    driver_model->wheel = CreateJoint(skel, "wheel", -1);
    driver_model->lhand = CreateChildJoint(driver_model->wheel, "Lhand", -1);
    driver_model->rhand = CreateChildJoint(driver_model->wheel, "Rhand", -1);
    driver_model->hand = CreateJoint(skel, "hand", -1);
    driver_model->model = mrModelLoad("driver01.mod", 0, 0);
    driver_model->skel = GetModelBoneSet(driver_model->model);
    ValVec3 left_shoulder = *(ValVec3*)GetDriverHelperPos(skel, "lshoulder");
    ValVec3 left_hand;
    GetJointPosition(&left_hand, driver_model->lhand);
    ValVec3 lmid;
    MidPoint(&lmid, &left_hand, &left_shoulder);
    lmid.y -= In(8.0f);
    ValVec3 right_shoulder = *(ValVec3*)GetDriverHelperPos(skel, "rshoulder");
    ValVec3 right_hand;
    GetJointPosition(&right_hand, driver_model->rhand);
    ValVec3 rmid;
    MidPoint(&rmid, &right_hand, &right_shoulder);
    rmid.y -= In(8.0f);
    ValVec3 chest;
    MidPoint(&chest, &left_shoulder, &right_shoulder);
    chest.y -= In(50.0f);
    DBone bones[32];
    int n = 32;
    CopyBoneSet(driver_model->skel, bones, &n);
    driver_model->butt.x = right_shoulder.x - bones[4].m.origin.x;
    driver_model->butt.y = right_shoulder.y - bones[4].m.origin.y;
    driver_model->butt.z = right_shoulder.z - bones[4].m.origin.z;
    driver_model->butt.y += In(3.0f);
    driver_model->body.Identity();
    ValVec3 off;
    MulVecM(&off, &driver_model->butt, &driver_model->body.basis);
    driver_model->body.origin.x = driver_model->body.origin.x + off.x;
    driver_model->body.origin.y = driver_model->body.origin.y + off.y;
    driver_model->body.origin.z = driver_model->body.origin.z + off.z;
    driver_model->rest = driver_model->body;
    GetJointMatrix(&driver_model->wheelMtx, driver_model->wheel);
    DVertDesc verts[7] = {
        DVertDesc(left_shoulder, 1.0f, 1.0f),
        DVertDesc(lmid, 1.0f, 1.0f),
        DVertDesc(left_hand, 1.0f, 1.0f),
        DVertDesc(right_shoulder, 1.0f, 1.0f),
        DVertDesc(rmid, 1.0f, 1.0f),
        DVertDesc(right_hand, 1.0f, 1.0f),
        DVertDesc(chest, 1.0f, 1.0f),
    };
    DEdgeDesc edges[6] = {
        {0, 1, 0.0f, 0.0f}, {1, 2, 0.0f, 0.0f}, {3, 4, 0.0f, 0.0f},
        {4, 5, 0.0f, 0.0f}, {1, 6, -0.5f, 0.1f}, {4, 6, -0.5f, 0.1f},
    };
    DPinDesc pins[5] = {
        {0, &driver_model->rest, 0}, {2, &driver_model->wheelMtx, 0}, {3, &driver_model->rest, 0}, {5, &driver_model->wheelMtx, 0}, {6, &driver_model->body, 0},
    };
    u8* sys = CreatePSysObj(7, 6, 5);
    InitPSys(sys, 7, verts, 6, edges, 5, pins);
    driver_model->sys = sys;
    driver_model->fC4 = 0.0f;
    driver_model->fCC = 0.0f;
    driver_model->fC8 = 0.0f;
    return driver_model;
}

void FreeDriverModel(DriverModel* p) {
    if (p) {
        FreeJoint(p->wheel);
        FreeJoint(p->lhand);
        FreeJoint(p->rhand);
        FreeJoint(p->hand);
        DeletePSysObj(p->sys);
        fn_801E598C(p->skel);
        mrModelUnload((u8*)p->model);
        operator delete(p);
    }
}

}  // extern "C"

// A bone's rotation, as three rows.
typedef Mat3 BRot;

// A posed bone: rotation and position in the model's frame.

// One bone of the rider: which pose slot, the skeleton point it sits on and the child point it aims at.
struct BoneLink {
    s32 index;  // offset 0x0
    s32 point;  // offset 0x4
    s32 child;  // offset 0x8, -1: none
};

f32 Dot(f32 ax, f32 bx, f32 ay, f32 by, f32 az, f32 bz);

static inline void MulM(f32* out, const f32* a, const f32* b) {
    if (out == b || out == a) {
        f32 m0 = Dot(a[0], b[0], a[3], b[1], a[6], b[2]);
        f32 m3 = Dot(a[0], b[3], a[3], b[4], a[6], b[5]);
        f32 m6 = Dot(a[0], b[6], a[3], b[7], a[6], b[8]);
        f32 m1 = Dot(a[1], b[0], a[4], b[1], a[7], b[2]);
        f32 m4 = Dot(a[1], b[3], a[4], b[4], a[7], b[5]);
        f32 m7 = Dot(a[1], b[6], a[4], b[7], a[7], b[8]);
        f32 m2 = Dot(a[2], b[0], a[5], b[1], a[8], b[2]);
        f32 m5 = Dot(a[2], b[3], a[5], b[4], a[8], b[5]);
        f32 m8 = Dot(a[2], b[6], a[5], b[7], a[8], b[8]);
        out[0] = m0;
        out[3] = m3;
        out[6] = m6;
        out[1] = m1;
        out[4] = m4;
        out[7] = m7;
        out[2] = m2;
        out[5] = m5;
        out[8] = m8;
    } else {
        out[0] = Dot(a[0], b[0], a[3], b[1], a[6], b[2]);
        out[3] = Dot(a[0], b[3], a[3], b[4], a[6], b[5]);
        out[6] = Dot(a[0], b[6], a[3], b[7], a[6], b[8]);
        out[1] = Dot(a[1], b[0], a[4], b[1], a[7], b[2]);
        out[4] = Dot(a[1], b[3], a[4], b[4], a[7], b[5]);
        out[7] = Dot(a[1], b[6], a[4], b[7], a[7], b[8]);
        out[2] = Dot(a[2], b[0], a[5], b[1], a[8], b[2]);
        out[5] = Dot(a[2], b[3], a[5], b[4], a[8], b[5]);
        out[8] = Dot(a[2], b[6], a[5], b[7], a[8], b[8]);
    }
}

extern "C" {

// Poses the rider's bones on the skeleton points: each bone sits on its point (in the model's frame f)
// and, when it has a child, is turned from its bind direction to aim at the child.
}
template <class O, class A, class B> static inline void TSub(O* o, const A* a, const B* b) { o->x = a->x - b->x; o->y = a->y - b->y; o->z = a->z - b->z; }  // Shared point and bone-direction subtraction.
extern "C" {

void ComputeRiderBonePoses(PlainValMatrix* out, const BVec* pts, const BoneLink* links, int n, const u8* bind, const PlainValMatrix* f) {
    for (int i = 0; i < n; i++) {
        const BoneLink* link = &links[i];
        PlainValMatrix* bone_pose = &out[link->index];
        const BRot* bind_rotation = (const BRot*)(bind + link->index * 0x38);
        BVec v;
        const ValVec3* origin = &f->origin;
        TSub(&v, &pts[link->point], origin);
        {
            f32 x = Dot3(v.x, f->basis.x.x, v.y, f->basis.x.y, v.z, f->basis.x.z);
            f32 y = Dot3(v.x, f->basis.y.x, v.y, f->basis.y.y, v.z, f->basis.y.z);
            f32 z = Dot3(v.x, f->basis.z.x, v.y, f->basis.z.y, v.z, f->basis.z.z);
            v.x = x;
            v.y = y;
            v.z = z;
        }
        bone_pose->origin = v;
        if (link->child >= 0) {
            BVec c;
            TSub(&c, &pts[link->child], &f->origin);
            {
                f32 x = Dot3(c.x, f->basis.x.x, c.y, f->basis.x.y, c.z, f->basis.x.z);
                f32 y = Dot3(c.x, f->basis.y.x, c.y, f->basis.y.y, c.z, f->basis.y.z);
                f32 z = Dot3(c.x, f->basis.z.x, c.y, f->basis.z.y, c.z, f->basis.z.z);
                c.x = x;
                c.y = y;
                c.z = z;
            }
            BVec d;
            TSub(&d, &c, &v);
            f32 len = PSVECMag(&d);
            BRot m;
            if (len > 0.001f) {
                f32 k = -1.0f / len;
                // Retail keeps the unit direction in m's first row (the same stack slot) until m is computed.
                m.x.x = d.x * k;
                m.x.y = d.y * k;
                m.x.z = d.z * k;
                BVec axis;
                PSVECCrossProduct(&bind_rotation->x, &m.x, &axis);
                RMat33 r;
                SetRotVec(r, axis);
                MulM(&m.x.x, &bind_rotation->x.x, &r.x.x);
            } else {
                m.Identity();
            }
            bone_pose->basis = m;
        } else {
            bone_pose->basis = *bind_rotation;
        }
    }
}

}  // extern "C"


// The six rider bones aimed by the ragdoll (ComputeRiderBonePoses).
struct RiderLinks {
    BoneLink l[6];
};

extern "C" {
extern const RiderLinks gRiderLinks;
void SetJointRotationZ(u8* helper, f32 angle);
void DrawJointModel(u8* helper, PlainValMatrix* m);
void ComputeJointWorldMatrix(PlainValMatrix* out, u8* helper, const PlainValMatrix* frame);
s32 UpdateBoneTransforms(u8* skel, PlainValMatrix* bones, int n, int x);
void DrawModelMasked(s32 model, const PlainValMatrix* mtx, s32 a, int b);

// Per-frame rider update for car state `car`: steering lean, seat frame, the body twist from yaw and roll,
// the ragdoll step, then the posed skeleton (legs aimed by the ragdoll, hands slid along the arms, upper body
// bent by speed and pitch) drawn at the car.

// Moves m's origin by p taken through m's rotation (name unproven).
static inline void OffsetOrigin(PlainValMatrix* m, const ValVec3* p) {
    ValVec3 off;
    MulVecM(&off, p, &m->basis);
    m->origin.x = m->origin.x + off.x;
    m->origin.y = m->origin.y + off.y;
    m->origin.z = m->origin.z + off.z;
}
void DrawDriverModel(DriverModel* d, const CarDrawState* car, int show) {
    PlainValMatrix pose[32];
    DBone bones[32];
    BVec pts[32];
    RiderLinks links;
    PlainValMatrix m;
    BRot rot;
    PlainValMatrix m2;
    PlainValMatrix rm;
    BRot tilt;
    BRot turn;
    s32 cnt;
    int n;
    if (!show || !d) {
        return;
    }
    m = *(PlainValMatrix*)car;
    f32 oldx = d->fC8;
    f32 oldy = d->fCC;
    d->fC8 = 0.0f;
    d->fCC = 0.0f;
    switch ((s32)car->gear) {
    case -1:
        d->fC8 = 1.0f;
        d->fCC = -1.0f;
        break;
    case 0:
        d->fC8 = oldx;
        d->fCC = 0.0f;
        break;
    case 1:
        d->fC8 = -1.0f;
        d->fCC = 1.0f;
        break;
    case 2:
        d->fC8 = -1.0f;
        d->fCC = -1.0f;
        break;
    case 3:
        d->fC8 = 0.0f;
        d->fCC = 1.0f;
        break;
    case 4:
        d->fC8 = 0.0f;
        d->fCC = -1.0f;
        break;
    case 5:
        d->fC8 = 1.0f;
        d->fCC = 1.0f;
        break;
    case 6:
        d->fC8 = 1.0f;
        d->fCC = -1.0f;
        break;
    }
    f32 ny = d->fCC;
    d->fCC = 0.5f * ny + 0.5f * oldy;
    if ((f32)AbsD(d->fCC) < 0.1f || ny * oldy > 0.0f) {
        if (car->gear == 0) {
            d->fC8 = 0.9f * oldx;
        }
    } else {
        d->fC8 = oldx;
    }
    f32 lock = DegToRad(60.0f);  // pi/3; a local, so the negation stays at run time (retail pools +pi/3 only)
    SetJointRotationZ(d->wheel, -lock * car->steer_amount);
    DrawJointModel(d->wheel, &m);
    cnt = 32;
    d->body = m;
    OffsetOrigin(&d->body, &d->butt);
    f32 roll = -car->sway_angle_x;
    f32 lim = DegToRad(10.0f);
    if (lim < roll) {
        roll = lim;
    }
    roll = MaxF(roll, -lim);
    SetRotVec(rot, RVec3(car->sway_angle_z + d->yaw, 0.0f, roll));
    // Named references: retail keeps both matrix addresses in saved registers through MulM's Dot calls.
    const PlainValMatrix& body = d->body;
    PlainValMatrix& rest = d->rest;
    MulM(&rest.basis.x.x, &body.basis.x.x, &rot.x.x);
    d->rest.origin = d->body.origin;
    ComputeJointWorldMatrix(&d->wheelMtx, d->wheel, &m);
    StepPSysAndGetPoints((PSys*)d->sys, (RVec3*)pts, &cnt, RVec3(0.0f, -1000.0f, 0.0f), RVec3(0.0f, 1.0f, 0.0f), RVec3(0.0f, 0.0f, 0.0f), RVec3(0.0f, 0.0f, 0.0f));
    n = 32;
    CopyBoneSet(d->skel, bones, &n);
    // Retail builds this pose and never reads it (its user was stripped): the compiler splits it into one home
    // per member (IRO_ScalarizeClassDataMembers), the six dead stores in 240 extra frame bytes. The loop reads rot.
    rm.basis = rot;
    rm.origin.x = 0.0f;
    rm.origin.y = 0.0f;
    rm.origin.z = 0.0f;
    PlainValMatrix* bone_pose = pose;
    DBone* bone = bones;
    for (int k = 0; k < n; bone++, bone_pose++, k++) {
        if (k) {
            MulM(&bone_pose->basis.x.x, &bone->m.basis.x.x, &rot.x.x);
            MulVecM(&bone_pose->origin, &bone->m.origin, &rot);
        } else {
            *bone_pose = bone->m;
        }
        f32 xv = bone_pose->origin.x;
        bone_pose->origin.x = xv + d->butt.x;
        f32 yv = bone_pose->origin.y;
        bone_pose->origin.y = yv + d->butt.y;
        f32 zv = bone_pose->origin.z;
        bone_pose->origin.z = zv + d->butt.z;
    }
    f32 z = 2.5f * -car->sway_angle_x;
    z += car->steer_amount * DegToRad(-10.0f);
    f32 y = car->steer_amount * DegToRad(15.0f);
    f32 lean = MaxF(MinF(DegToRad(15.0f), 8.0f * car->sway_angle_y), -DegToRad(15.0f));
    Mat3FromEuler(&tilt, RVec3(1.5f * car->sway_angle_z - lean, y, z));
    Mat3Mul(&pose[3].basis, &tilt, &pose[3].basis);
    links = gRiderLinks;
    ComputeRiderBonePoses(pose, pts, links.l, 6, (u8*)bones, &m);
    TAddS(&pose[9].origin, &pose[9].origin, &pose[8].basis.x, In(3.0f));
    TAddS(&pose[6].origin, &pose[6].origin, &pose[5].basis.x, In(3.0f));
    Mat3FromEuler(&turn, RVec3(d->yaw, 0.0f, 0.0f));
    Mat3Mul(&pose[0].basis, &turn, &pose[0].basis);
    BVec root = pose[0].origin;
    for (int i = 0; i < n; i++) {
        pose[i].origin.x -= root.x;
        pose[i].origin.y -= root.y;
        pose[i].origin.z -= root.z;
    }
    s32 bone_command = UpdateBoneTransforms(d->skel, pose, n, 0);
    m2 = m;
    OffsetOrigin(&m2, &root);
    DrawModelMasked(d->model, &m2, bone_command, -1);
}

}  // extern "C"

// Rider bone links (bone, point, child), owned .rodata after the pose templates.
extern const RiderLinks gRiderLinks = {{{7, 0, 1}, {8, 1, 2}, {9, 2, -1}, {4, 3, 4}, {5, 4, 5}, {6, 5, -1}}};
