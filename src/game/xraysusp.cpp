// X-ray suspension view (0x801EF190-0x801EFF4C): the car's front suspension drawn through the body. A
// context ("xray_context") holds the chassis model and, per side, a spinning hub model ("spin_l.mod" /
// "spin_r.mod") and the joints of the upper and lower mounts, shock, shaft and spring. Each frame the
// mounts are aimed at the wheel, the shock and shaft follow, and the spring is stretched between its
// ends. Names are guesses apart from the strings.
#include "game/common.h"
#include "game/mathutil.h"
#include <revolution/MTX/vec.h>
#include "game/math_types.h"
#include "game/tadds.h"

void* operator new(size_t size, const char* tag);

struct Joint;

extern "C" {
int mrModelLoad(const char* name, int a, int b);  // load a model
void mrModelUnload(int model);                        // release a model
void GetModelBounds(int model, f32* x0, f32* x1, f32* y0, f32* y1, f32* z0, f32* z1);  // bounds
void DrawWholeModel(int model, const ValMatrix* m);
void DrawModelMasked(int model, const ValMatrix* m, int a, int b);
int fn_802C7A34(int a, const ValVec3* v, int n);
Joint* CreateJoint(int model, const char* name, int flags);
Joint* CreateChildJoint(Joint* parent, const char* name, int flags);
void FreeJoint(Joint* j);
void GetJointWorldPosition(ValVec3* out, const Joint* j, const ValMatrix* root);
void DrawJointModel(const Joint* j, const ValMatrix* root);
int GetJointInstance(const Joint* j);
void SetJointRotationZ(Joint* j, f32 angle);
void SetJointRotation(Joint* j, const Mat3* r);
f32 GetTireRadius(void* w);
}  // extern "C"
f32 Dot(float, float, float, float, float, float);
extern "C" {
double atan2(double y, double x);
double cos(double x);
double sin(double x);
}

static inline void Mul(Mat3* out, const Mat3* l, const Mat3* r) {
    if (out == l || out == r) {
        f32 m00 = Dot(r->m[0][0], l->m[0][0], r->m[1][0], l->m[0][1], r->m[2][0], l->m[0][2]);
        f32 m10 = Dot(r->m[0][0], l->m[1][0], r->m[1][0], l->m[1][1], r->m[2][0], l->m[1][2]);
        f32 m20 = Dot(r->m[0][0], l->m[2][0], r->m[1][0], l->m[2][1], r->m[2][0], l->m[2][2]);
        f32 m01 = Dot(r->m[0][1], l->m[0][0], r->m[1][1], l->m[0][1], r->m[2][1], l->m[0][2]);
        f32 m11 = Dot(r->m[0][1], l->m[1][0], r->m[1][1], l->m[1][1], r->m[2][1], l->m[1][2]);
        f32 m21 = Dot(r->m[0][1], l->m[2][0], r->m[1][1], l->m[2][1], r->m[2][1], l->m[2][2]);
        f32 m02 = Dot(r->m[0][2], l->m[0][0], r->m[1][2], l->m[0][1], r->m[2][2], l->m[0][2]);
        f32 m12 = Dot(r->m[0][2], l->m[1][0], r->m[1][2], l->m[1][1], r->m[2][2], l->m[1][2]);
        f32 m22 = Dot(r->m[0][2], l->m[2][0], r->m[1][2], l->m[2][1], r->m[2][2], l->m[2][2]);
        out->m[0][0] = m00;
        out->m[1][0] = m10;
        out->m[2][0] = m20;
        out->m[0][1] = m01;
        out->m[1][1] = m11;
        out->m[2][1] = m21;
        out->m[0][2] = m02;
        out->m[1][2] = m12;
        out->m[2][2] = m22;
    } else {
        out->m[0][0] = Dot(r->m[0][0], l->m[0][0], r->m[1][0], l->m[0][1], r->m[2][0], l->m[0][2]);
        out->m[1][0] = Dot(r->m[0][0], l->m[1][0], r->m[1][0], l->m[1][1], r->m[2][0], l->m[1][2]);
        out->m[2][0] = Dot(r->m[0][0], l->m[2][0], r->m[1][0], l->m[2][1], r->m[2][0], l->m[2][2]);
        out->m[0][1] = Dot(r->m[0][1], l->m[0][0], r->m[1][1], l->m[0][1], r->m[2][1], l->m[0][2]);
        out->m[1][1] = Dot(r->m[0][1], l->m[1][0], r->m[1][1], l->m[1][1], r->m[2][1], l->m[1][2]);
        out->m[2][1] = Dot(r->m[0][1], l->m[2][0], r->m[1][1], l->m[2][1], r->m[2][1], l->m[2][2]);
        out->m[0][2] = Dot(r->m[0][2], l->m[0][0], r->m[1][2], l->m[0][1], r->m[2][2], l->m[0][2]);
        out->m[1][2] = Dot(r->m[0][2], l->m[1][0], r->m[1][2], l->m[1][1], r->m[2][2], l->m[1][2]);
        out->m[2][2] = Dot(r->m[0][2], l->m[2][0], r->m[1][2], l->m[2][1], r->m[2][2], l->m[2][2]);
    }
}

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

// The suspension view: carmodel allocates 4 bytes ("xray_model") and calls these by hand.
struct XraySusp {
    XrayContext* ctx;  // offset 0x0
};

struct XrayCar {
    ValMatrix mtx;  // offset 0x0
    u8 pad30[0xE8 - 0x30];
    f32 track;      // offset 0xE8: half the track width
    u8 padEC[0xF0 - 0xEC];
    f32 wheelbase;  // offset 0xF0
};

ModuleTag lbl_8055EBD8;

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

void UpdateWheelSuspension(XraySide* s, const ValMatrix* root, const ValMatrix* wheel);

}  // extern "C"

extern "C" {

XraySusp* InitializeXraySuspension(XraySusp* x, const char* model) {
    XrayContext*& ctx = x->ctx;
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
    return x;
}

XraySusp* fn_801EF428(XraySusp* x, int del) {
    if (x) {
        XrayContext*& ctx = x->ctx;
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
        if (del > 0) {
            delete x;
        }
    }
    return x;
}

}  // extern "C"


static inline void Sub(ValVec3* out, const ValVec3* a, const ValVec3* b) {
    out->x = a->x - b->x;
    out->y = a->y - b->y;
    out->z = a->z - b->z;
}

extern "C" {

// Poses side 's': its hub at the wheel and the suspension joints aimed at it.
static inline f32 Atan2F(f32 y, f32 x) { return (f32)atan2(y, x); }

void UpdateWheelSuspension(XraySide* s, const ValMatrix* root, const ValMatrix* wheel) {
    ValMatrix w;
    ValMatrix hub;
    Mat3 rot;
    Mat3 scale;
    Mat3 m;
    Mat3 r;
    ValVec3 d;
    ValVec3 q;
    ValVec3 p;
    ValVec3 turn;
    Mat3* pr;
    w = *wheel;
    f32 k = 0.2159f * -s->side;
    w.origin.x += root->basis[0].x * k;
    w.origin.y += root->basis[0].y * k;
    w.origin.z += root->basis[0].z * k;
    hub = w;
    if (s->side > 0.0f) {
        turn.x = 0.0f;
        turn.y = 3.1415927f;
        turn.z = 0.0f;
        Mat3FromEuler(&r, (const Vec3*)&turn);
        Mat3Mul((Mat3*)&hub, &r, (Mat3*)&hub);
    }
    DrawWholeModel(s->hub, &hub);
    f32 quarter = DegToRad(45.0f);
    TAddS(&p, &w.origin, &w.basis[1], 0.3f);
    GetJointWorldPosition(&q, s->mountU, root);
    Sub(&d, &p, &q);
    PSVECNormalize((const Vec*)&d, (Vec*)&d);
    f32 a = Atan2F(PSVECDotProduct((const Vec*)&d, (const Vec*)&root->basis[1]), s->side * PSVECDotProduct((const Vec*)&d, (const Vec*)&root->basis[0]));
    SetJointRotationZ(s->mountU, s->side * a - s->side * quarter);
    TAddS(&p, &w.origin, &w.basis[1], -0.2f);
    GetJointWorldPosition(&q, s->mountL, root);
    Sub(&d, &p, &q);
    PSVECNormalize((const Vec*)&d, (Vec*)&d);
    a = (f32)atan2(PSVECDotProduct((const Vec*)&d, (const Vec*)&root->basis[1]), s->side * PSVECDotProduct((const Vec*)&d, (const Vec*)&root->basis[0]));
    f32 lower = s->side * a;
    SetJointRotationZ(s->mountL, lower);
    GetJointWorldPosition(&q, s->shaft, root);
    GetJointWorldPosition(&p, s->shock, root);
    Sub(&d, &p, &q);
    PSVECNormalize((const Vec*)&d, (Vec*)&d);
    f32 shock = -s->side * (f32)atan2(s->side * PSVECDotProduct((const Vec*)&d, (const Vec*)&root->basis[0]), PSVECDotProduct((const Vec*)&d, (const Vec*)&root->basis[1]));
    SetJointRotationZ(s->shaft, shock - lower);
    SetJointRotationZ(s->shock, shock);
    GetJointWorldPosition(&q, s->spring, root);
    GetJointWorldPosition(&p, s->springEnd, root);
    Sub(&d, &p, &q);
    f32 c;
    f32 stretch = PSVECDotProduct((const Vec*)&d, (const Vec*)&root->basis[1]) / s->springLen;
    pr = &rot;
    c = cos(-lower);
    f32 sn = sin(-lower);
    rot.m[0][0] = c;
    rot.m[0][1] = sn;
    rot.m[0][2] = 0.0f;
    rot.m[1][0] = -sn;
    rot.m[1][1] = c;
    rot.m[1][2] = 0.0f;
    rot.m[2][0] = 0.0f;
    rot.m[2][1] = 0.0f;
    rot.m[2][2] = 1.0f;
    scale.m[0][0] = 1.0f;
    scale.m[0][1] = 0.0f;
    scale.m[0][2] = 0.0f;
    scale.m[1][0] = 0.0f;
    scale.m[1][1] = stretch;
    scale.m[1][2] = 0.0f;
    scale.m[2][0] = 0.0f;
    scale.m[2][1] = 0.0f;
    scale.m[2][2] = 1.0f;
    Mat3* ps = &scale;
    Mat3* pm = &m;
    Mul(pm, ps, pr);
    SetJointRotation(s->spring, &m);
    DrawJointModel(s->mountU, root);
    DrawJointModel(s->mountL, root);
    DrawJointModel(s->shaft, root);
    DrawJointModel(s->spring, root);
    DrawJointModel(s->shock, root);
}

}  // extern "C"

struct XrayWheel {
    u8 pad0[0x18];
    ValMatrix mtx;  // offset 0x18
};

extern "C" void fn_801EFC90(XraySusp* x, const ValMatrix* carMtx, void** __restrict wheels) {
    XrayContext*& ctx = x->ctx;
    const XrayCar* car = (const XrayCar*)carMtx;
    f32 back = car->wheelbase - 1.397f;
    ValMatrix m = car->mtx;
    f32 up = GetTireRadius(wheels[1]) - 0.3556f;
    f32 half;
    half = car->track - 0.76835f;
    TAddS(&m.origin, &m.origin, &m.basis[2], back);
    TAddS(&m.origin, &m.origin, &m.basis[1], up);
    ValMatrix left = m;
    TAddS(&left.origin, &m.origin, &m.basis[0], -half);
    ValMatrix right = m;
    TAddS(&right.origin, &m.origin, &m.basis[0], half);
    ValVec3 ends[2];
    ends[0].x = half;
    ends[0].y = 0.0f;
    ends[0].z = 0.0f;
    ends[1].x = -half;
    ends[1].y = 0.0f;
    ends[1].z = 0.0f;
    DrawModelMasked(ctx->model, &m, fn_802C7A34(1, ends, 2), -1);
    UpdateWheelSuspension(&ctx->sides[0], &left, &((XrayWheel*)wheels[0])->mtx);
    UpdateWheelSuspension(&ctx->sides[1], &right, &((XrayWheel*)wheels[1])->mtx);
}
