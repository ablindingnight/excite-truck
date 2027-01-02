// The front suspension display loads with the truck in Excite Race, Challenge, Versus and Tutorial. CarModel
// creates an xray_context with xray.mod, two hubs and their suspension joints, then frees it with the truck.
// Unused: drawing this assembly. CarModel::DrawViewDetails needs the body hidden and either view flag 2 or a
// forced update. The force flag stays zero. Camera mode 2 needs a debug key the pad cannot send, and no replay
// camera cycle has a type 2 view (physcam.cpp).
// Draw would fit the chassis to the right front wheel, then pose both sides from the front wheel matrices.
// Each hub sits 8.5 inches inboard. The mounts aim above and below it, the shock and shaft line up, and the
// spring scales with the gap along the truck's up axis.
// Talks to: carmodel, wheelmod, joint, model.
#include "game/wheelmod.h"
#include "game/joint.h"
#include "game/dot.h"
#include "game/mem.h"
#include "game/common.h"
#include "game/carbody.h"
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


struct Joint;

struct BoneCmd;

#include "game/mat3_inl.h"
#include "game/vec3_inl.h"

// One side of the suspension.
struct XraySide {
    int hub;            // offset 0x0: spinning hub model
    // Unused: never drawn (no camera sets view flag 2). Upper mount "mount_ul"/"mount_ur", aimed 0.3 above the wheel.
    Joint* mountU;      // offset 0x4
    // Unused: never drawn (no camera sets view flag 2). Lower mount "mount_ll"/"mount_lr", aimed 0.2 below the wheel.
    Joint* mountL;      // offset 0x8
    // Unused: never drawn (no camera sets view flag 2). "spring" under the lower mount, stretched to springEnd.
    Joint* spring;      // offset 0xC
    // Unused: never drawn (no camera sets view flag 2). "shock_ul"/"shock_ur", turned along the shaft-to-shock line.
    Joint* shock;       // offset 0x10
    // Unused: never drawn (no camera sets view flag 2). "shaft" under the lower mount, turned with the shock.
    Joint* shaft;       // offset 0x14
    // Unused: never drawn (no camera sets view flag 2). "springl"/"springr": where the spring ends (not drawn).
    Joint* springEnd;   // offset 0x18
    // Unused: never drawn (no camera sets view flag 2). The spring model's height (0.1 if none); stretch divides by it.
    f32 springLen;      // offset 0x1C
    f32 side;           // offset 0x20: -1 left, 1 right
};

struct XrayContext {
    // Unused: never drawn (no camera sets view flag 2). The car's "xray_model", always xray.mod (race.res).
    int model;          // offset 0x0
    // Unused: never drawn (no camera sets view flag 2). Left (side -1), then right (1).
    XraySide sides[2];  // offset 0x4
};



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

// Loads the chassis model and the "spin_l.mod" / "spin_r.mod" hubs; for the left (-1) and right (1) sides makes the
// chassis joints "mount_ul" / "mount_ur", "mount_ll" / "mount_lr", "shock_ul" / "shock_ur" and "springl" / "springr",
// plus "shaft" and "spring" under the lower mount, keeping that spring model's height as springLen.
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

// Frees both sides' joints (mountU, mountL, shaft, spring, shock, springEnd) and unloads their hub models, then unloads
// the chassis model and deletes ctx.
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


// Unused: would draw one side of the X-ray front suspension. No playable view draws it. The hub would sit
// 8.5 inches inboard of the wheel. The mounts would aim at points above and below the hub along the wheel's
// up axis. The shaft would line up with the shock. The spring would stretch or compress to match the distance
// between its ends measured along the truck's up axis.
void DrawXraySuspensionSide(XraySide* suspension_side, const ValMatrix* root, const ValMatrix* wheel) {
    ValMatrix w;
    ValMatrix hub;
    Mat3 rot;
    Mat3 scale;
    Mat3 m;
    ValVec3 d;
    ValVec3 q;
    ValVec3 p;
    w = *wheel;
    f32 k = In(8.5f) * -suspension_side->side;
    w.pos.AddScaled(root->rot.x, k);
    hub = w;
    if (suspension_side->side > 0.0f) {
        TurnEuler(&hub.rot, RVec3(0.0f, M_PI, 0.0f));
    }
    DrawWholeModel(suspension_side->hub, &hub);
    f32 quarter = DegToRad(45.0f);
    AddScaledVec3(&p, w.pos, w.rot.y, 0.3f);
    GetJointWorldPosition(&q, suspension_side->mountU, root);
    SubVec(&d, &p, &q);
    PSVECNormalize(&d, &d);
    f32 a = Atan2F(PSVECDotProduct(&d, &root->rot.y), suspension_side->side * PSVECDotProduct(&d, &root->rot.x));
    SetJointRotationZ(suspension_side->mountU, suspension_side->side * a - suspension_side->side * quarter);
    AddScaledVec3(&p, w.pos, w.rot.y, -0.2f);
    GetJointWorldPosition(&q, suspension_side->mountL, root);
    SubVec(&d, &p, &q);
    PSVECNormalize(&d, &d);
    a = (f32)atan2(PSVECDotProduct(&d, &root->rot.y), suspension_side->side * PSVECDotProduct(&d, &root->rot.x));
    f32 lower = suspension_side->side * a;
    SetJointRotationZ(suspension_side->mountL, lower);
    GetJointWorldPosition(&q, suspension_side->shaft, root);
    GetJointWorldPosition(&p, suspension_side->shock, root);
    SubVec(&d, &p, &q);
    PSVECNormalize(&d, &d);
    f32 shock = -suspension_side->side * (f32)atan2(suspension_side->side * PSVECDotProduct(&d, &root->rot.x),
                                                    PSVECDotProduct(&d, &root->rot.y));
    SetJointRotationZ(suspension_side->shaft, shock - lower);
    SetJointRotationZ(suspension_side->shock, shock);
    GetJointWorldPosition(&q, suspension_side->spring, root);
    GetJointWorldPosition(&p, suspension_side->springEnd, root);
    SubVec(&d, &p, &q);
    f32 stretch = PSVECDotProduct(&d, &root->rot.y) / suspension_side->springLen;
    rot.SetRotZ(-lower);
    scale.SetScale(1.0f, stretch, 1.0f);
    Mat3Mul(&m, &scale, &rot);
    SetJointRotation(suspension_side->spring, &m);
    DrawJointModel(suspension_side->mountU, root);
    DrawJointModel(suspension_side->mountL, root);
    DrawJointModel(suspension_side->shaft, root);
    DrawJointModel(suspension_side->spring, root);
    DrawJointModel(suspension_side->shock, root);
}



// Unused: shifts the chassis along local z by wheel 1's z minus 55 in and y by its tire radius minus 14 in.
// With half = wheel 1's x minus 30.25 in, the bone vectors use x = half and -half. The left and right roots
// move by -half and half along local x for wheels 0 and 1 respectively.
void XraySusp::Draw(const CarDrawState* car, WheelMod* const* wheels) {
    XrayContext*& context = ctx;
    f32 back = car->wheels[1].pos.z - In(55.0f);
    ValMatrix m = car->pose;
    f32 up = wheels[1]->GetTireRadius() - In(14.0f);
    f32 half = car->wheels[1].pos.x - In(30.25f);
    AddScaledVec3(&m.pos, m.pos, m.rot.z, back);
    AddScaledVec3(&m.pos, m.pos, m.rot.y, up);
    ValMatrix left = m;
    TAddS(&left.pos, &m.pos, &m.rot.x, -half);
    ValMatrix right = m;
    AddScaledVec3(&right.pos, m.pos, m.rot.x, half);
    ValVec3 ends[2];
    ends[0].x = half;
    ends[0].y = 0.0f;
    ends[0].z = 0.0f;
    ends[1].x = -half;
    ends[1].y = 0.0f;
    ends[1].z = 0.0f;
    DrawModelMasked(context->model, &m, (u32)mrCreateBoneVectorCommand(1, ends, 2), -1);
    DrawXraySuspensionSide(&context->sides[0], &left, &wheels[0]->mtx);
    DrawXraySuspensionSide(&context->sides[1], &right, &wheels[1]->mtx);
}
