// Unused: a driver figure would sit inside the truck. The game checks the truck's second level
// of detail for a seat joint named "butt" or a "neck" joint. No shipped model has either,
// so the game creates no driver figure. Each truck reaches cleanup with no figure to remove.
// Runs but does nothing: the world starts and stops the driver display, but both steps are empty.
// With a seat joint the game would place the driver at the seat and use its tilt. Without that joint,
// a neck joint would select the version that positions the driver from the shoulders.
// Both versions would need driver01.mod, which is also absent. With that model, steering would turn
// the wheel and a seven-point simulation would guide the arms as the truck sways.
// Talks to: world, carmodel, joint, model, ppsys.
#include "game/dot.h"
#include "game/mem.h"
#include "game/common.h"
#include "game/bonepose.h"
#include "game/joint.h"
#include "game/model.h"
#include "game/log.h"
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
#include "game/mat3_inl.h"
#include <math.h>
#include "game/vec3_inl.h"
#include "game/drivmod.h"



// A position that starts at the origin.


const char* gDriverModelName;
RVec3 gMissingHelperPos(0.0f, 0.0f, 0.0f);

// Unused: would return a shoulder position, or the origin if the joint is missing.
ValVec3* GetDriverHelperPos(int skel, const char* name) {
    ValMatrix* bone;
    if (!FindJointMatrixByName(skel, name, &bone)) {
        DebugPrint("drivmod: can't find helper %s in %s", name, gDriverModelName);
        return &gMissingHelperPos;
    }
    return &bone->pos;
}

// World startup does nothing here. The car model uses its second LOD's butt or neck joint to choose a rider.
void DriverModelBegin(void) {}

// World shutdown does nothing here. Each car model frees its rider separately, skipping cleanup for a null rider.
void DriverModelEnd(void) {}

// Particle-system descriptors (ppsys.cpp).

// The driver model: its ragdoll, model, skeleton and the bike helpers it hangs from.
struct DriverModel {
    PSysObj* sys;    // offset 0x0, the ragdoll particle system
    // Set to 1 by CreateFullBodyDriverModel only; nothing reads it.
    u8 active;       // offset 0x4
    // "driver01.mod": both builders load it and DrawDriverModel draws it.
    s32 model;       // offset 0x8
    BoneSet* skel;   // offset 0xC
    ValVec3 butt;      // offset 0x10, seat offset from the root bone
    // The steering wheel joint: DrawDriverModel turns it 60 degrees times steer_amount and draws it.
    Joint* wheel;       // offset 0x1C
    // Child joint "Lhand" of wheel: places the ragdoll's hand points when the model is built.
    Joint* lhand;       // offset 0x20
    Joint* rhand;       // offset 0x24
    // "hand" joint made on the car's skeleton and freed with the model; nothing else reads it.
    Joint* hand;        // offset 0x28
    u8 pad2C[0x4];
    f32 pitch;       // offset 0x30: "butt"'s tilt about X, added to the seat's and bone 0's X turns
    // The car's pose moved by butt, set each draw; ragdoll point 6 is pinned to it.
    ValMatrix body;       // offset 0x34
    // World matrix of the wheel joint, updated each draw; ragdoll points 2 and 5 are pinned to it.
    ValMatrix wheelMtx;   // offset 0x64
    // body turned by the sway and pitch tilt; ragdoll points 0 and 3 are pinned to it.
    ValMatrix rest;       // offset 0x94
    // Zeroed by both builders and never read.
    f32 fC4;         // offset 0xC4
    // Shifter position in an H gate, from the gear and smoothed; only the next frame's update reads it.
    f32 gear_gate_x;         // offset 0xC8
    f32 gear_gate_y;         // offset 0xCC
};


// Midpoint of two points, halves added lane by lane.
static inline void MidPoint(ValVec3* out, const ValVec3* a, const ValVec3* b) {
    out->x = a->x / 2.0f;
    out->y = a->y / 2.0f;
    out->z = a->z / 2.0f;
    out->x += b->x / 2.0f;
    out->y += b->y / 2.0f;
    out->z += b->z / 2.0f;
}

// The componentwise vector lerp: it works out z, y, x and stores x, y, z.
static inline void LerpS(ValVec3* out, const ValVec3& a, const ValVec3& b, f32 t) {
    out->Set(Lerp(a.x, b.x, t), Lerp(a.y, b.y, t), Lerp(a.z, b.z, t));
}
// Unused: would build a seated driver only if the truck has a seat joint. With driver01.mod,
// the seat would supply the position and tilt. Seven simulated points would guide the pose,
// with the hands held to the steering wheel.
DriverModel* CreateFullBodyDriverModel(const char* name, int skel, int inst) {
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
    lfoot = left_hand;
    ValVec3 right_hand;
    GetJointPosition(&right_hand, driver_model->rhand);
    ValVec3 rfoot;
    rfoot = right_hand;
    Bone bones[32];
    s32 n = 32;
    CopyBoneSet(driver_model->skel, bones, &n);
    ValMatrix* butt;
    if (!FindJointMatrixByName(skel, "butt", &butt)) {
        GamePanic("drivmod: can't get butt helper from %s", name);
    }
    driver_model->butt = butt->pos;
    f32 by = butt->rot.y.y;
    f32 bz = butt->rot.y.z;
    driver_model->pitch = atan2(bz, by);
    driver_model->butt.x -= bones[0].rest.pos.x;
    driver_model->butt.y -= bones[0].rest.pos.y;
    driver_model->butt.z -= bones[0].rest.pos.z;
    // The four joints are copied from their bones first, then each is offset by the seat; the foot positions are
    // copied from their bones and then replaced by the foot-knee midpoints.
    RVec3 lhip;
    RVec3 lknee;
    RVec3 rhip;
    RVec3 rknee;
    lhip = bones[7].rest.pos;
    rhip = bones[4].rest.pos;
    lknee = bones[8].rest.pos;
    rknee = bones[5].rest.pos;
    lhip += driver_model->butt;
    rhip += driver_model->butt;
    lknee += driver_model->butt;
    rknee += driver_model->butt;
    lfoot = bones[9].rest.pos;
    ValVec3 pelvis;
    ValVec3 left_leg_mid;
    LerpS(&left_leg_mid, lfoot, lknee, 0.5f);
    lfoot = left_leg_mid;
    ValVec3 right_leg_mid;
    rfoot = bones[6].rest.pos;
    LerpS(&right_leg_mid, rfoot, rknee, 0.5f);
    rfoot = right_leg_mid;
    MidPoint(&pelvis, &lhip, &rhip);
    pelvis.y -= In(50.0f);
    driver_model->body.Identity();
    ValVec3 off;
    MulVecM(&off, &driver_model->butt, &driver_model->body.rot);
    AddVec3(&driver_model->body.pos, driver_model->body.pos, off);
    driver_model->rest = driver_model->body;
    GetJointMatrix(&driver_model->wheelMtx, driver_model->wheel);
    PanelVert verts[7] = {
        PanelVert(lhip, 1.0f, 1.0f),
        PanelVert(lknee, 1.0f, 1.0f),
        PanelVert(lfoot, 1.0f, 1.0f),
        PanelVert(rhip, 1.0f, 1.0f),
        PanelVert(rknee, 1.0f, 1.0f),
        PanelVert(rfoot, 1.0f, 1.0f),
        PanelVert(pelvis, 1.0f, 1.0f),
    };
    PEdgeDesc edges[6] = {
        {0, 1, 0.0f, 0.0f}, {1, 2, 0.0f, 0.0f}, {3, 4, 0.0f, 0.0f},
        {4, 5, 0.0f, 0.0f}, {1, 6, -0.5f, 0.1f}, {4, 6, -0.5f, 0.1f},
    };
    PPinDesc pins[5] = {
        {0, &driver_model->rest, 0}, {2, &driver_model->wheelMtx, &left_hand},
        {3, &driver_model->rest, 0}, {5, &driver_model->wheelMtx, &right_hand},
        {6, &driver_model->body, 0},
    };
    PSysObj* sys = CreatePSysObj(7, 6, 5);
    sys->Init(7, verts, 6, edges, 5, pins);
    driver_model->sys = sys;
    driver_model->fC4 = 0.0f;
    driver_model->gear_gate_y = 0.0f;
    driver_model->gear_gate_x = 0.0f;
    return driver_model;
}

// Check whether the truck can carry a driver figure. No shipped model has the required seat
// or neck joint, so the game creates no figure. A seat would take priority over a neck.
DriverModel* CreateDriverModel(const char* name, int skel, int inst) {
    gDriverModelName = name;
    if (ModelHasJoint(skel, "butt")) {
        return CreateFullBodyDriverModel(name, skel, inst);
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
    // Lower the arm midpoints eight inches and the shoulder midpoint fifty inches.
    ValVec3 left_shoulder = *GetDriverHelperPos(skel, "lshoulder");
    ValVec3 left_hand;
    GetJointPosition(&left_hand, driver_model->lhand);
    ValVec3 lmid;
    MidPoint(&lmid, &left_hand, &left_shoulder);
    lmid.y -= In(8.0f);
    ValVec3 right_shoulder = *GetDriverHelperPos(skel, "rshoulder");
    ValVec3 right_hand;
    GetJointPosition(&right_hand, driver_model->rhand);
    ValVec3 rmid;
    MidPoint(&rmid, &right_hand, &right_shoulder);
    rmid.y -= In(8.0f);
    ValVec3 chest;
    MidPoint(&chest, &left_shoulder, &right_shoulder);
    chest.y -= In(50.0f);
    Bone bones[32];
    s32 n = 32;
    CopyBoneSet(driver_model->skel, bones, &n);
    SubtractVec3(&driver_model->butt, right_shoulder, bones[4].rest.pos);
    driver_model->butt.y += In(3.0f);
    driver_model->body.Identity();
    ValVec3 off;
    MulVecM(&off, &driver_model->butt, &driver_model->body.rot);
    AddVec3(&driver_model->body.pos, driver_model->body.pos, off);
    driver_model->rest = driver_model->body;
    GetJointMatrix(&driver_model->wheelMtx, driver_model->wheel);
    PanelVert verts[7] = {
        PanelVert(left_shoulder, 1.0f, 1.0f),
        PanelVert(lmid, 1.0f, 1.0f),
        PanelVert(left_hand, 1.0f, 1.0f),
        PanelVert(right_shoulder, 1.0f, 1.0f),
        PanelVert(rmid, 1.0f, 1.0f),
        PanelVert(right_hand, 1.0f, 1.0f),
        PanelVert(chest, 1.0f, 1.0f),
    };
    PEdgeDesc edges[6] = {
        {0, 1, 0.0f, 0.0f}, {1, 2, 0.0f, 0.0f}, {3, 4, 0.0f, 0.0f},
        {4, 5, 0.0f, 0.0f}, {1, 6, -0.5f, 0.1f}, {4, 6, -0.5f, 0.1f},
    };
    // Pin the shoulders to rest, the hands to the wheel and the chest to the body.
    PPinDesc pins[5] = {
        {0, &driver_model->rest, 0},     {2, &driver_model->wheelMtx, 0}, {3, &driver_model->rest, 0},
        {5, &driver_model->wheelMtx, 0}, {6, &driver_model->body, 0},
    };
    PSysObj* sys = CreatePSysObj(7, 6, 5);
    sys->Init(7, verts, 6, edges, 5, pins);
    driver_model->sys = sys;
    driver_model->fC4 = 0.0f;
    driver_model->gear_gate_y = 0.0f;
    driver_model->gear_gate_x = 0.0f;
    return driver_model;
}

// Frees the driver model's joints, particle object, bone set and model, then the object itself (NULL does nothing).
void FreeDriverModel(DriverModel* p) {
    if (p) {
        FreeJoint(p->wheel);
        FreeJoint(p->lhand);
        FreeJoint(p->rhand);
        FreeJoint(p->hand);
        DeletePSysObj(p->sys);
        ReleaseBoneSet(p->skel);
        mrModelUnload(p->model);
        delete p;
    }
}

// A bone's rotation, as three rows.
typedef Mat3 BRot;

// A posed bone: rotation and position in the model's frame.

// One bone of the rider: which pose slot, the skeleton point it sits on and the child point it aims at.
struct BoneLink {
    s32 index;  // offset 0x0
    s32 point;  // offset 0x4
    s32 child;  // offset 0x8, -1: none
};



// Poses the rider's bones on the skeleton points: each bone sits on its point (in the model's frame f)
// and, when it has a child, is turned from its bind direction to aim at the child.
void ComputeRiderBonePoses(ValMatrix* out, const RVec3* pts, const BoneLink* links, int n, const Bone* bind,
                           const ValMatrix* f) {
    for (int i = 0; i < n; i++) {
        const BoneLink* link = &links[i];
        ValMatrix* bone_pose = &out[link->index];
        const BRot* bind_rotation = &bind[link->index].rest.rot;
        ValVec3 v;
        InverseTransformPoint(&v, pts[link->point], f);
        bone_pose->pos = v;
        if (link->child >= 0) {
            ValVec3 c;
            InverseTransformPoint(&c, pts[link->child], f);
            ValVec3 d;
            SubtractVec3(&d, c, v);
            f32 len = PSVECMag(&d);
            BRot m;
            if (len > 0.001f) {
                f32 k = -1.0f / len;
                // The unit direction stays in m's first row until m is computed.
                ScaleVector(&m.x, d, k);
                ValVec3 axis;
                PSVECCrossProduct(&bind_rotation->x, &m.x, &axis);
                RMat33 r;
                SetRotVec(r, axis);
                Mat3Mul(&m, &r, bind_rotation);
            } else {
                m.Identity();
            }
            bone_pose->rot = m;
        } else {
            bone_pose->rot = *bind_rotation;
        }
    }
}

// The six rider bones aimed by the ragdoll (ComputeRiderBonePoses).
struct RiderLinks {
    BoneLink l[6];
};

extern const RiderLinks gRiderLinks;

// Moves m's origin by p taken through m's rotation.
static inline void OffsetOrigin(ValMatrix* m, const ValVec3* p) {
    ValVec3 off;
    MulVecM(&off, p, &m->rot);
    AddVec3(&m->pos, m->pos, off);
}
// Unused: would draw the driver and steering wheel when the current truck model allows a visible driver.
// Steering would turn the wheel by up to 60 degrees each way and change the driver's pose.
// Truck sway would tilt the driver and the seven simulated points would guide the arms.
// The gear would set two coordinates for the gear lever without moving either hand.
void DrawDriverModel(DriverModel* d, const CarDrawState* car, int show) {
    ValMatrix pose[32];
    Bone bones[32];
    RVec3 pts[32];
    RiderLinks links;
    ValMatrix m;
    BRot rot;
    ValMatrix m2;
    ValMatrix rm;
    s32 cnt;
    s32 n;
    if (!show || !d) {
        return;
    }
    m = car->pose;
    f32 oldx = d->gear_gate_x;
    f32 oldy = d->gear_gate_y;
    d->gear_gate_x = 0.0f;
    d->gear_gate_y = 0.0f;
    switch ((s32)car->gear) {
    case -1:
        d->gear_gate_x = 1.0f;
        d->gear_gate_y = -1.0f;
        break;
    case 0:
        d->gear_gate_x = oldx;
        d->gear_gate_y = 0.0f;
        break;
    case 1:
        d->gear_gate_x = -1.0f;
        d->gear_gate_y = 1.0f;
        break;
    case 2:
        d->gear_gate_x = -1.0f;
        d->gear_gate_y = -1.0f;
        break;
    case 3:
        d->gear_gate_x = 0.0f;
        d->gear_gate_y = 1.0f;
        break;
    case 4:
        d->gear_gate_x = 0.0f;
        d->gear_gate_y = -1.0f;
        break;
    case 5:
        d->gear_gate_x = 1.0f;
        d->gear_gate_y = 1.0f;
        break;
    case 6:
        d->gear_gate_x = 1.0f;
        d->gear_gate_y = -1.0f;
        break;
    }
    f32 ny = d->gear_gate_y;
    d->gear_gate_y = 0.5f * ny + 0.5f * oldy;
    if ((f32)AbsD(d->gear_gate_y) < 0.1f || ny * oldy > 0.0f) {
        if (car->gear == 0) {
            d->gear_gate_x = 0.9f * oldx;
        }
    } else {
        d->gear_gate_x = oldx;
    }
    f32 lock = DegToRad(60.0f);  // the steering wheel turns 60 degrees each way
    SetJointRotationZ(d->wheel, -lock * car->steer_amount);
    DrawJointModel(d->wheel, &m);
    cnt = 32;
    d->body = m;
    OffsetOrigin(&d->body, &d->butt);
    f32 roll = -car->sway_angle.x;
    f32 lim = DegToRad(10.0f);
    roll = Clamp(roll, -lim, lim);
    SetRotVec(rot, RVec3(car->sway_angle.z + d->pitch, 0.0f, roll));
    Mat3Mul(&d->rest.rot, &rot, &d->body.rot);
    d->rest.pos = d->body.pos;
    ComputeJointWorldMatrix(&d->wheelMtx, d->wheel, &m);
    d->sys->StepAndGetPoints(pts, &cnt, RVec3(0.0f, -1000.0f, 0.0f), RVec3(0.0f, 1.0f, 0.0f),
                             RVec3(0.0f, 0.0f, 0.0f), RVec3(0.0f, 0.0f, 0.0f));
    n = 32;
    CopyBoneSet(d->skel, bones, &n);
    // The game builds this pose and never reads it (its user was stripped). The loop reads rot.
    rm.rot = rot;
    rm.pos.x = 0.0f;
    rm.pos.y = 0.0f;
    rm.pos.z = 0.0f;
    ValMatrix* bone_pose = pose;
    Bone* bone = bones;
    for (int k = 0; k < n; bone++, bone_pose++, k++) {
        if (k) {
            Mat3Mul(&bone_pose->rot, &rot, &bone->rest.rot);
            MulVecM(&bone_pose->pos, &bone->rest.pos, &rot);
        } else {
            *bone_pose = bone->rest;
        }
        bone_pose->pos.x += d->butt.x;
        bone_pose->pos.y += d->butt.y;
        bone_pose->pos.z += d->butt.z;
    }
    f32 z = 2.5f * -car->sway_angle.x;
    z += car->steer_amount * DegToRad(-10.0f);
    f32 y = car->steer_amount * DegToRad(15.0f);
    f32 lean = Clamp(8.0f * car->sway_angle.y, -DegToRad(15.0f), DegToRad(15.0f));
    TurnEuler(&pose[3].rot, RVec3(1.5f * car->sway_angle.z - lean, y, z));
    links = gRiderLinks;
    ComputeRiderBonePoses(pose, pts, links.l, 6, bones, &m);
    AddScaledVec3(&pose[9].pos, pose[9].pos, pose[8].rot.x, In(3.0f));
    AddScaledVec3(&pose[6].pos, pose[6].pos, pose[5].rot.x, In(3.0f));
    TurnEuler(&pose[0].rot, RVec3(d->pitch, 0.0f, 0.0f));
    ValVec3 root = pose[0].pos;
    for (int i = 0; i < n; i++) {
        pose[i].pos.x -= root.x;
        pose[i].pos.y -= root.y;
        pose[i].pos.z -= root.z;
    }
    s32 bone_command = UpdateBoneTransforms(d->skel, pose, n, 0);
    m2 = m;
    OffsetOrigin(&m2, &root);
    DrawModelMasked(d->model, &m2, bone_command, -1);
}

// Rider bone links (bone, point, child), owned .rodata after the pose templates.
extern const RiderLinks gRiderLinks = {{{7, 0, 1}, {8, 1, 2}, {9, 2, -1}, {4, 3, 4}, {5, 4, 5}, {6, 5, -1}}};
