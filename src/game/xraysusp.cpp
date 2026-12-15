// X-ray suspension view (0x801EF190-0x801EFF4C): the car's front suspension drawn through the body. A
// context ("xray_context") holds the chassis model and, per side, a spinning hub model ("spin_l.mod" /
// "spin_r.mod") and the joints of the upper and lower mounts, shock, shaft and spring. Each frame the
// mounts are aimed at the wheel, the shock and shaft follow, and the spring is stretched between its
// ends. Names are guesses apart from the strings.
// Talks to: joint, model, carmodel.
#include "game/common.h"
#include "game/vecmul.h"
#include "game/model.h"
#include "game/rotvec.h"
#include "game/moduletag.h"
#include "game/mathutil.h"
#include "game/rvec.h"
#include "game/xraysusp.h"
#include "game/units.h"
#include <revolution/MTX/vec.h>
#include "game/math_types.h"
#include "game/tadds.h"
#include <math.h>

void* operator new(size_t size, const char* tag);

struct Joint;

extern "C" {
void DrawWholeModel(int model, const ValMatrix* frame);
void DrawModelMasked(int model, const ValMatrix* mtx, int a, int b);
int mrCreateBoneVectorCommand(int start, const ValVec3* bone_vectors, int n);
Joint* CreateJoint(int model, const char* name, int flags);
Joint* CreateChildJoint(Joint* parent, const char* name, int flags);
void FreeJoint(Joint* j);
void GetJointWorldPosition(ValVec3* out, const Joint* j, const ValMatrix* root);
void DrawJointModel(const Joint* j, const ValMatrix* root);
int GetJointInstance(const Joint* j);
void SetJointRotationZ(Joint* j, f32 angle);
void SetJointRotation(Joint* joint, const Mat3* rotation);
f32 GetTireRadius(void* w);
}  // extern "C"
f32 Dot(float, float, float, float, float, float);

#include "game/mat3_inl.h"

// One side of the suspension.
struct XraySide {
    int hub;            // offset 0x0: spinning hub model
    Joint* mountU;      // offset 0x4
    Joint* mountL;      // offset 0x8
    Joint* spring;      // offset 0xC
    Joint* shock;       // offset 0x10
    Joint* shaft;       // offset 0x14
    Joint* springEnd;   // offset 0x18
    f32 springLen;      // offset 0x1C
    f32 side;           // offset 0x20: -1 left, 1 right
};

struct XrayContext {
    int model;          // offset 0x0
    XraySide sides[2];  // offset 0x4
};

struct XrayCar {
    ValMatrix mtx;  // offset 0x0
    u8 pad30[0xE8 - 0x30];
    f32 track;      // offset 0xE8: half the track width
    u8 padEC[0xF0 - 0xEC];
    f32 wheelbase;  // offset 0xF0
};


extern "C" {

// A model's height (0.1 when there is none).
f32 GetModelHeight(int model) {
    if (model == -1) {
        return 0.1f;
    }
    f32 x0;
    f32 y0 = 0.0f;
    f32 z0;
    f32 x1;
    f32 y1 = 0.0f;
    f32 z1;
    GetModelBounds(model, &x0, &x1, &y0, &y1, &z0, &z1);
    return y1 - y0;
}

void DrawXraySuspensionSide(XraySide* suspension_side, const ValMatrix* root, const ValMatrix* wheel);

}  // extern "C"

XraySusp::XraySusp(const char* model) {
    ctx = new ("xray_context") XrayContext;
    ctx->model = mrModelLoad(model, 0, 0);
    ctx->sides[0].side = -1.0f;
    ctx->sides[0].hub = mrModelLoad("spin_l.mod", 0, 0);
    ctx->sides[1].hub = mrModelLoad("spin_r.mod", 0, 0);
    ctx->sides[0].mountU = CreateJoint(ctx->model, "mount_ul", -1);
    ctx->sides[0].mountL = CreateJoint(ctx->model, "mount_ll", -1);
    ctx->sides[0].shaft = CreateChildJoint(ctx->sides[0].mountL, "shaft", -1);
    ctx->sides[0].spring = CreateChildJoint(ctx->sides[0].mountL, "spring", -1);
    ctx->sides[0].shock = CreateJoint(ctx->model, "shock_ul", -1);
    ctx->sides[0].springEnd = CreateJoint(ctx->model, "springl", -1);
    ctx->sides[0].springLen = GetModelHeight(GetJointInstance(ctx->sides[0].spring));
    ctx->sides[1].side = 1.0f;
    ctx->sides[1].mountU = CreateJoint(ctx->model, "mount_ur", -1);
    ctx->sides[1].mountL = CreateJoint(ctx->model, "mount_lr", -1);
    ctx->sides[1].shaft = CreateChildJoint(ctx->sides[1].mountL, "shaft", -1);
    ctx->sides[1].spring = CreateChildJoint(ctx->sides[1].mountL, "spring", -1);
    ctx->sides[1].shock = CreateJoint(ctx->model, "shock_ur", -1);
    ctx->sides[1].springEnd = CreateJoint(ctx->model, "springr", -1);
    ctx->sides[1].springLen = GetModelHeight(GetJointInstance(ctx->sides[1].spring));
}

XraySusp::~XraySusp(void) {
    FreeJoint(ctx->sides[0].mountU);
    FreeJoint(ctx->sides[0].mountL);
    FreeJoint(ctx->sides[0].shaft);
    FreeJoint(ctx->sides[0].spring);
    FreeJoint(ctx->sides[0].shock);
    FreeJoint(ctx->sides[0].springEnd);
    mrModelUnload(ctx->sides[0].hub);
    FreeJoint(ctx->sides[1].mountU);
    FreeJoint(ctx->sides[1].mountL);
    FreeJoint(ctx->sides[1].shaft);
    FreeJoint(ctx->sides[1].spring);
    FreeJoint(ctx->sides[1].shock);
    FreeJoint(ctx->sides[1].springEnd);
    mrModelUnload(ctx->sides[1].hub);
    mrModelUnload(ctx->model);
    delete ctx;
    ctx = 0;
}


extern "C" {

// Poses side 's': its hub at the wheel and the suspension joints aimed at it.

void DrawXraySuspensionSide(XraySide* suspension_side, const ValMatrix* root, const ValMatrix* wheel) {
    ValMatrix w;
    ValMatrix hub;
    Mat3 rot;
    Mat3 scale;
    Mat3 m;
    ValVec3 d;
    ValVec3 q;
    ValVec3 p;
    Mat3* pr;
    w = *wheel;
    f32 k = In(8.5f) * -suspension_side->side;
    w.origin.x += root->basis.x.x * k;
    w.origin.y += root->basis.x.y * k;
    w.origin.z += root->basis.x.z * k;
    hub = w;
    if (suspension_side->side > 0.0f) {
        TurnEuler(&hub.basis, RVec3(0.0f, 3.1415927f, 0.0f));
    }
    DrawWholeModel(suspension_side->hub, &hub);
    f32 quarter = DegToRad(45.0f);
    TAddS(&p, &w.origin, &w.basis.y, 0.3f);
    GetJointWorldPosition(&q, suspension_side->mountU, root);
    SubVec(&d, &p, &q);
    PSVECNormalize(&d, &d);
    f32 a = Atan2F(PSVECDotProduct(&d, &root->basis.y), suspension_side->side * PSVECDotProduct(&d, &root->basis.x));
    SetJointRotationZ(suspension_side->mountU, suspension_side->side * a - suspension_side->side * quarter);
    TAddS(&p, &w.origin, &w.basis.y, -0.2f);
    GetJointWorldPosition(&q, suspension_side->mountL, root);
    SubVec(&d, &p, &q);
    PSVECNormalize(&d, &d);
    a = (f32)atan2(PSVECDotProduct(&d, &root->basis.y), suspension_side->side * PSVECDotProduct(&d, &root->basis.x));
    f32 lower = suspension_side->side * a;
    SetJointRotationZ(suspension_side->mountL, lower);
    GetJointWorldPosition(&q, suspension_side->shaft, root);
    GetJointWorldPosition(&p, suspension_side->shock, root);
    SubVec(&d, &p, &q);
    PSVECNormalize(&d, &d);
    f32 shock = -suspension_side->side * (f32)atan2(suspension_side->side * PSVECDotProduct(&d, &root->basis.x), PSVECDotProduct(&d, &root->basis.y));
    SetJointRotationZ(suspension_side->shaft, shock - lower);
    SetJointRotationZ(suspension_side->shock, shock);
    GetJointWorldPosition(&q, suspension_side->spring, root);
    GetJointWorldPosition(&p, suspension_side->springEnd, root);
    SubVec(&d, &p, &q);
    f32 stretch = PSVECDotProduct(&d, &root->basis.y) / suspension_side->springLen;
    pr = &rot;
    rot.SetRotZ(-lower);
    scale.x.x = 1.0f;
    scale.x.y = 0.0f;
    scale.x.z = 0.0f;
    scale.y.x = 0.0f;
    scale.y.y = stretch;
    scale.y.z = 0.0f;
    scale.z.x = 0.0f;
    scale.z.y = 0.0f;
    scale.z.z = 1.0f;
    Mat3* ps = &scale;
    Mat3* pm = &m;
    Mat3Mul(pm, ps, pr);
    SetJointRotation(suspension_side->spring, &m);
    DrawJointModel(suspension_side->mountU, root);
    DrawJointModel(suspension_side->mountL, root);
    DrawJointModel(suspension_side->shaft, root);
    DrawJointModel(suspension_side->spring, root);
    DrawJointModel(suspension_side->shock, root);
}

}  // extern "C"

struct XrayWheel {
    u8 pad0[0x18];
    ValMatrix mtx;  // offset 0x18
};

extern "C" void DrawXraySusp(XraySusp* x, const ValMatrix* carMtx, void** __restrict wheels) {
    XrayContext*& ctx = x->ctx;
    const XrayCar* car = (const XrayCar*)carMtx;
    f32 back = car->wheelbase - In(55.0f);
    ValMatrix m = car->mtx;
    f32 up = GetTireRadius(wheels[1]) - In(14.0f);
    f32 half = car->track - In(30.25f);
    TAddS(&m.origin, &m.origin, &m.basis.z, back);
    TAddS(&m.origin, &m.origin, &m.basis.y, up);
    ValMatrix left = m;
    TAddS(&left.origin, &m.origin, &m.basis.x, -half);
    ValMatrix right = m;
    TAddS(&right.origin, &m.origin, &m.basis.x, half);
    ValVec3 ends[2];
    ends[0].x = half;
    ends[0].y = 0.0f;
    ends[0].z = 0.0f;
    ends[1].x = -half;
    ends[1].y = 0.0f;
    ends[1].z = 0.0f;
    DrawModelMasked(ctx->model, &m, mrCreateBoneVectorCommand(1, ends, 2), -1);
    DrawXraySuspensionSide(&ctx->sides[0], &left, &((XrayWheel*)wheels[0])->mtx);
    DrawXraySuspensionSide(&ctx->sides[1], &right, &((XrayWheel*)wheels[1])->mtx);
}
