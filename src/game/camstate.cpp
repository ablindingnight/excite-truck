// Camera states (0x80273B4C-0x80276068): the physics camera's per-mode state objects and their
// update routines.
// Written against raw field offsets; the large routines are still stubs. Names are guesses.
#include "game/common.h"
#include "game/carbody.h"
#include "game/rvec.h"
#include <revolution/MTX/vec.h>
#include "game/camframe.h"
#include "game/camrec.h"
#include "game/math_types.h"
#include "game/plainvec.h"
#include <string.h>
#include "game/mathutil.h"
// Helpers unproven (names and existence): the forms that keep retail's operand order and unfolded identities where a
// plain literal does not.
static inline void CsAddScaled(f32* o, const f32* a, const f32* d, f32 s) { o[0] = a[0] + d[0] * s; o[1] = a[1] + d[1] * s; o[2] = a[2] + d[2] * s; }



extern "C" {
void GetCurrentNamedCamPose(u8* a, u8* b);
void fn_802704D4(int a, u8* p);
}

ModuleTag lbl_8055F570;

extern "C" {

void fn_80273B4C(u8* p) {
    CamRec* cr = (CamRec*)p;
    CarBody* car = cr->car;
    if (car) {
        f32 euler[3];
        f32 side = car->f260C ? -1.0f : 1.0f;
        f32 zero = 0.0f;
        f32 ang = Mul(zero, 0.7853982f);
        euler[0] = zero;
        euler[1] = ang * side;
        euler[2] = zero;
        Mat3 rot;
        Mat3FromEuler(&rot, (const Vec3*)euler);
        Mat3Mul(&cr->pose.Mat(), &rot, &cr->pose.Mat());
    }
}

// CFrame: common.h's PlainValMatrix.

static inline void MulVec(CVec3* out, const CVec3* in, const PlainValMatrix* m) {
    if (out == in) {
        f32 x = Dot3(in->x, m->basis[0].x, in->y, m->basis[1].x, in->z, m->basis[2].x);
        f32 y = Dot3(in->x, m->basis[0].y, in->y, m->basis[1].y, in->z, m->basis[2].y);
        f32 z = Dot3(in->x, m->basis[0].z, in->y, m->basis[1].z, in->z, m->basis[2].z);
        out->x = x;
        out->y = y;
        out->z = z;
    } else {
        out->x = Dot3(in->x, m->basis[0].x, in->y, m->basis[1].x, in->z, m->basis[2].x);
        out->y = Dot3(in->x, m->basis[0].y, in->y, m->basis[1].y, in->z, m->basis[2].y);
        out->z = Dot3(in->x, m->basis[0].z, in->y, m->basis[1].z, in->z, m->basis[2].z);
    }
}

int GetGroundAtXZ(const s16* hint, f32* pos, f32* normal, int* flags, f32 x, f32 z);

double cos(double x);

f32 fn_8018AE3C(CarBody* car);
f32 fn_8018AE44(CarBody* car);
f32 fn_8018AE4C(CarBody* car);

// Chase camera: follows the car's camera mount (the second one when the car is flipped), levels the
// up vector like AdjustCameraForGround, and adds the car's bounce unless snapping.
// Helper names unproven: the frame row is a scale then an added scale, as in the target.
static inline void ScV(f32* o, const f32* a, f32 s) {
    o[0] = a[0] * s;
    o[1] = a[1] * s;
    o[2] = a[2] * s;
}
static inline void AddSV(f32* o, const f32* a, f32 s) {
    o[0] += a[0] * s;
    o[1] += a[1] * s;
    o[2] += a[2] * s;
}
void CalculateCameraPoseFromCar(u8* p) {
    CamRec* c = (CamRec*)p;
    Mat3 rot;
    Mat3 flip;
    CVec3 n;
    CVec3 pos;
    CsVec bounce;
    f32 euler[3];
    f32 flipEuler[3];
    CVec3 w;
    if (c->b138) {
        c->v28.x = 0.0f;
        c->v28.y = 1.0f;
        c->v28.z = 0.0f;
        c->v34.x = 0.0f;
        c->v34.y = 0.0f;
        c->v34.z = 0.0f;
    }
    c->pose = c->carFrame;
    CarBody* car = c->car;
    MulVec(&w, car->f260C ? (const CVec3*)&car->f5D0 : (const CVec3*)&car->f5C4, (const PlainValMatrix*)&c->pose);
    c->pose.origin.x = c->pose.origin.x + w.x;
    c->pose.origin.y = c->pose.origin.y + w.y;
    c->pose.origin.z = c->pose.origin.z + w.z;
    int flags = 0;
    static f32 cosLimit = (f32)cos(0.5235987901687622);
    if (!GetGroundAtXZ(c->car->hint, &pos.x, &n.x, &flags, c->carFrame.origin.x, c->carFrame.origin.z)) {
        n.x = c->carFrame.basis[1].x;
        n.y = c->carFrame.basis[1].y;
        n.z = c->carFrame.basis[1].z;
    } else {
        f32 t = (PSVECDotProduct(&n, &c->carFrame.basis[1]) - cosLimit) / (1.0f - cosLimit);
        f32 s = 0.0f > t ? 0.0f : t;
        n.x = n.x * s;
        n.y = n.y * s;
        n.z = n.z * s;
        n.x = n.x + c->carFrame.basis[1].x * (1.0f - s);
        n.y = n.y + c->carFrame.basis[1].y * (1.0f - s);
        n.z = n.z + c->carFrame.basis[1].z * (1.0f - s);
    }
    f32 k = c->b138 ? 0.0f : 0.95f;
    c->v28.x = c->v28.x * k;
    c->v28.y = c->v28.y * k;
    c->v28.z = c->v28.z * k;
    c->v28.x = c->v28.x + n.x * (1.0f - k);
    c->v28.y = c->v28.y + n.y * (1.0f - k);
    c->v28.z = c->v28.z + n.z * (1.0f - k);
    ScV(&c->pose.basis[1].x, &c->v28.x, 0.5f);
    AddSV(&c->pose.basis[1].x, &c->carFrame.basis[1].x, 0.5f);
    PSVECCrossProduct(&c->pose.basis[1], &c->pose.basis[2], &c->pose.basis[0]);
    PSVECCrossProduct(&c->pose.basis[0], &c->pose.basis[1], &c->pose.basis[2]);
    Orthonormalize(&((CamRec*)p)->pose);
    if (!c->b138) {
        ScV(&c->v34.x, &c->v34.x, 0.96f);
        bounce.Set(fn_8018AE3C(c->car), fn_8018AE44(c->car), fn_8018AE4C(c->car));
        CsAddScaled(&c->v34.x, &c->v34.x, &bounce.x, 0.04000002f);
        f32 f = 5.0f * (-0.005f * fn_8018AE4C(c->car));
        c->pose.origin.x = c->pose.origin.x + c->carFrame.basis[2].x * f;
        c->pose.origin.y = c->pose.origin.y + c->carFrame.basis[2].y * f;
        c->pose.origin.z = c->pose.origin.z + c->carFrame.basis[2].z * f;
        f32 g = 2.0f * (5.0f * (-0.005f * (fn_8018AE44(c->car) - 0.9f * c->v34.y)));
        c->pose.origin.x = c->pose.origin.x + c->carFrame.basis[1].x * g;
        c->pose.origin.y = c->pose.origin.y + c->carFrame.basis[1].y * g;
        c->pose.origin.z = c->pose.origin.z + c->carFrame.basis[1].z * g;
    }
    fn_80273B4C(p);
    euler[0] = c->car->f5C0;
    euler[1] = 0.0f;
    euler[2] = 0.0f;
    Mat3FromEuler(&rot, (const Vec3*)euler);
    Mat3Mul(&c->pose.Mat(), &rot, &c->pose.Mat());
    if (c->car->f260C) {
        flipEuler[0] = 0.0f;
        flipEuler[1] = 3.1415927f;
        flipEuler[2] = 0.0f;
        Mat3FromEuler(&flip, (const Vec3*)flipEuler);
        Mat3Mul(&c->pose.Mat(), &flip, &c->pose.Mat());
    }
}


void UpdateCameraFrameFromCar(u8* p);

// Camera frame (0x58) = the car-relative frame (0xC0), moved by a lift that follows the car's 0x2458 value;
// flag 0x260C on the car takes UpdateCameraFrameFromCar instead.
void UpdateCameraFrame(u8* p) {
    CamRec* cr = (CamRec*)p;
    CarBody* car = cr->car;
    if (car->f260C) {
        UpdateCameraFrameFromCar(p);
        return;
    }
    CVec3 v;
    CVec3 w;
    cr->pose = cr->carFrame;
    f32 h = car->wheels[1].local[2] - 1.397f;
    v.Set(0.0f, 0.8f, -0.1f + h);
    MulVec(&w, &v, (PlainValMatrix*)&cr->pose);
    cr->pose.origin.x = cr->pose.origin.x + w.x;
    cr->pose.origin.y = cr->pose.origin.y + w.y;
    cr->pose.origin.z = cr->pose.origin.z + w.z;
    fn_80273B4C(p);
}

void fn_8027445C(u8* p) { UpdateCameraFrame(p); }


// Camera frame (0x58) = the car-relative frame (0xC0) turned about y by pi and lifted.
void UpdateCameraFrameFromCar(u8* p) {
    CamRec* cr = (CamRec*)p;
    Mat3 rot;
    f32 euler[3];
    CVec3 v;
    CVec3 w;
    cr->pose = cr->carFrame;
    euler[0] = 0.0f;
    euler[1] = 3.1415927f;
    euler[2] = 0.0f;
    Mat3FromEuler(&rot, (const Vec3*)euler);
    Mat3Mul(&cr->pose.Mat(), &rot, &cr->pose.Mat());
    v.x = 0.0f;
    v.y = 0.8f;
    v.z = 0.0f;
    MulVec(&w, &v, (PlainValMatrix*)&cr->pose);
    cr->pose.origin.x = cr->pose.origin.x + w.x;
    cr->pose.origin.y = cr->pose.origin.y + w.y;
    cr->pose.origin.z = cr->pose.origin.z + w.z;
}

void UpdateOverheadCamera(u8* unused, u8* p) {
    CamRec* cr = (CamRec*)p;
    f32 zero = 0.0f;
    f32 one = 1.0f;
    cr->pose.basis[0].y = zero;
    cr->pose.basis[0].x = one;
    cr->pose.basis[0].z = zero;
    cr->pose.basis[1].x = zero;
    cr->pose.basis[1].y = one;
    cr->pose.basis[1].z = zero;
    cr->pose.basis[2].x = zero;
    cr->pose.basis[2].y = zero;
    cr->pose.basis[2].z = one;
    cr->pose.origin.x = zero;
    cr->pose.origin.y = zero;
    cr->pose.origin.z = zero;
    f32 axis[3];
    axis[0] = 1.5707964f;
    axis[1] = zero;
    axis[2] = zero;
    Mat3 rot;
    Mat3FromEuler(&rot, (const Vec3*)axis);
    Mat3Mul(&cr->pose.Mat(), &rot, &cr->pose.Mat());
    cr->pose.origin.x = cr->carFrame.origin.x;
    cr->pose.origin.y = cr->carFrame.origin.y;
    cr->pose.origin.z = cr->carFrame.origin.z;
    f32 h;
    if (cr->mode == 10) {
        h = 10.1f;
    } else {
        h = 50.0f;
    }
    cr->pose.origin.y += h;
    cr->vel.y = 0.0f;
}

double tan(double x);
double atan(double x);
extern f32 __float_epsilon[];  // epsilon

// Aims the camera frame (0x58) from its position (0x7C) at the look point (0x4C), with world y as up
// (the car's forward axis when looking straight down). A positive `dist` pulls the camera toward that
// distance by `stiff`; the fov follows from `width` / `zoom` and the remaining distance unless `fov` is
// given.
static inline f32 CsTanHalf(f32 a) { return (f32)tan(a / 2.0f); }
static inline f32 CsAtanTwice(f32 t) { return 2.0f * (f32)atan(t); }
void UpdateCameraOrientation(u8* p, f32 fov, f32 dist, f32 zoom, f32 stiff) {
    CamRec* cr = (CamRec*)p;
    f32 dx = cr->v4C.x - cr->pose.origin.x;
    f32 dy = cr->v4C.y - cr->pose.origin.y;
    f32 dz = cr->v4C.z - cr->pose.origin.z;
    cr->pose.basis[2].x = dx;
    cr->pose.basis[2].y = dy;
    cr->pose.basis[2].z = dz;
    f64 absX = __fabs(dx);
    f32 absXFloat = (f32)absX;
    if (absXFloat <= __float_epsilon[0]) {
        f64 absZ = __fabs(dz);
        f32 absZFloat = (f32)absZ;
        if (absZFloat <= __float_epsilon[0]) {
            cr->pose.basis[2].x = cr->carFrame.basis[2].x;
            cr->pose.basis[2].z = cr->carFrame.basis[2].z;
        }
    }
    CsVec up(0.0f, 1.0f, 0.0f);
    PSVECCrossProduct(&up, &cr->pose.basis[2], &cr->pose.basis[0]);
    PSVECCrossProduct(&cr->pose.basis[2], &cr->pose.basis[0], &cr->pose.basis[1]);
    Orthonormalize(&((CamRec*)p)->pose);
    f32 d = PSVECDistance(&cr->pose.origin, &cr->v4C);
    if (dist > 0.0f) {
        f32 k = (1.0f - stiff) * (d - dist);
        cr->pose.origin.x = cr->pose.origin.x + cr->pose.basis[2].x * k;
        cr->pose.origin.y = cr->pose.origin.y + cr->pose.basis[2].y * k;
        cr->pose.origin.z = cr->pose.origin.z + cr->pose.basis[2].z * k;
    }
    d = PSVECDistance(&cr->pose.origin, &cr->v4C);
    f32 lo = 0.32724923f;
    f32 v = 1.9634954f;
    f32 half = 1.1780972f;
    f32 inv = zoom > 0.1f ? 1.0f / zoom : 1.0f;
    f32 w = 30.5f * inv;
    f32 a = CsAtanTwice(w / d * CsTanHalf(half));
    v = v < a ? v : a;
    v = v > lo ? v : lo;
    if (fov > 0.0f) {
        cr->fov = fov;
        cr->f194 = fov;
    } else {
        f32 prev = cr->f194;
        f32 f = Lerp(prev, v, 1.0f);
        cr->fov = f;
        cr->f194 = f;
    }
    cr->vel.x = 0.0f;
    cr->vel.y = 0.0f;
    cr->vel.z = 0.0f;
}


// Moves the camera by `move` in the car frame, then levels its up vector (0x28) toward the ground
// normal below the target (or the car's up axis), and rebuilds the frame around it.
void AdjustCameraForGround(u8* p, const CVec3* move) {
    CamRec* c = (CamRec*)p;
    if (c->b138) {
        c->v28.x = 0.0f;
        c->v28.y = 1.0f;
        c->v28.z = 0.0f;
        c->v34.x = 0.0f;
        c->v34.y = 0.0f;
        c->v34.z = 0.0f;
    }
    CVec3 n;
    CVec3 pos;
    CVec3 w;
    c->pose = c->carFrame;
    MulVec(&w, move, (const PlainValMatrix*)&c->pose);
    c->pose.origin.x = c->pose.origin.x + w.x;
    c->pose.origin.y = c->pose.origin.y + w.y;
    c->pose.origin.z = c->pose.origin.z + w.z;
    int flags = 0;
    static f32 cosLimit = (f32)cos(0.5235987901687622);
    if (!GetGroundAtXZ(c->car->hint, &pos.x, &n.x, &flags, c->carFrame.origin.x, c->carFrame.origin.z)) {
        n.x = c->carFrame.basis[1].x;
        n.y = c->carFrame.basis[1].y;
        n.z = c->carFrame.basis[1].z;
    } else {
        f32 t = (PSVECDotProduct(&n, &c->carFrame.basis[1]) - cosLimit) / (1.0f - cosLimit);
        f32 s = 0.0f > t ? 0.0f : t;
        n.x = n.x * s;
        n.y = n.y * s;
        n.z = n.z * s;
        n.x = n.x + c->carFrame.basis[1].x * (1.0f - s);
        n.y = n.y + c->carFrame.basis[1].y * (1.0f - s);
        n.z = n.z + c->carFrame.basis[1].z * (1.0f - s);
    }
    f32 k = c->b138 ? 0.0f : 0.9f;
    c->v28.x = c->v28.x * k;
    c->v28.y = c->v28.y * k;
    c->v28.z = c->v28.z * k;
    c->v28.x = c->v28.x + n.x * (1.0f - k);
    c->v28.y = c->v28.y + n.y * (1.0f - k);
    c->v28.z = c->v28.z + n.z * (1.0f - k);
    ScV(&c->pose.basis[1].x, &c->v28.x, 0.5f);
    AddSV(&c->pose.basis[1].x, &c->carFrame.basis[1].x, 0.5f);
    PSVECCrossProduct(&c->pose.basis[1], &c->pose.basis[2], &c->pose.basis[0]);
    PSVECCrossProduct(&c->pose.basis[0], &c->pose.basis[1], &c->pose.basis[2]);
    Orthonormalize(&((CamRec*)p)->pose);
}

void fn_80274E94(u8* p) { UpdateCameraOrientation(p, -1.0f, -1.0f, -1.0f, 0.0f); }

void fn_80274EA8(u8* p) {
    CamRec* cr = (CamRec*)p;
    f32 d[3];
    d[0] = cr->pose.origin.x - cr->carFrame.origin.x;
    d[1] = cr->pose.origin.y - cr->carFrame.origin.y;
    d[2] = cr->pose.origin.z - cr->carFrame.origin.z;
    f32 m = PSVECMag((const Vec*)d);
    if (m > 183.0f) {
        f32 s = -(m - 183.0f) / m;
        cr->pose.origin.x = cr->pose.origin.x + d[0] * s;
        cr->pose.origin.y = cr->pose.origin.y + d[1] * s;
        cr->pose.origin.z = cr->pose.origin.z + d[2] * s;
    }
    UpdateCameraOrientation(p, -1.0f, 25.0f, 6.0f, 0.15f);
}

double sin(double x);
double cos(double x);

// CamVec: rvec.h's RVec3.
// Helper name unproven: a point plus an offset, written straight into its destination (retail stores the three sums
// directly into the frame offset's position; the operator form goes through a temporary).
static inline void AddInto(RVec3& out, const CVec3& a, const RVec3& b) {
    out.x = a.x + b.x;
    out.y = a.y + b.y;
    out.z = a.z + b.z;
}

struct CamPreset {
    Vec off;
    Vec rot;
    f32 fov;
};

void TransformPointByMtx(u8* out, const RVec3* v, const u8* frame);

// A camera frame offset: rotation then translation (one 48-byte local; helper name unproven).
struct CamRotOff {
    Mat3 rot;    // offset 0x0
    RVec3 pos;  // offset 0x24
};

// Rotation from the rotation vector w (axis * angle), Rodrigues' formula; identity for a tiny angle.
static inline void RotFromVec(Mat3* r, const RVec3& w) {
    f32 a = PSVECMag(&w);
    if (a > 0.0001f) {
        // The squares are named, k*x and k*y are written in each entry, and the y and z diagonal entries are
        // computed ahead of their rows (rigid RigidBody::Update, FACTS 2026-11-17 13:25).
        // Declaration order unproven: it is what the allocator needs. c..yDiag and inv are numbered below s, and k
        // between s and y, so that in every caller y and z leave the interference graph in the first simplify scan
        // (under 32 neighbours) while s and x stay: retail's x, s, [caller value], z, y in f31 down.
        f32 c;
        f32 zz;
        f32 yy;
        f32 xx;
        f32 zDiag;
        f32 yDiag;
        f32 inv;
        f32 s;
        f32 k;
        f32 y;
        f32 x;
        f32 z;
        inv = 1.0f / a;
        x = inv * w.x;
        y = inv * w.y;
        z = inv * w.z;
        s = (f32)sin(a);
        c = (f32)cos(a);
        xx = x * x;
        yy = y * y;
        zz = z * z;
        k = 1.0f - c;
        r->m[0][0] = c + k * xx;
        r->m[0][1] = y * (k * x) + s * z;
        r->m[0][2] = z * (k * x) - s * y;
        yDiag = c + k * yy;
        r->m[1][0] = y * (k * x) - s * z;
        r->m[1][1] = yDiag;
        r->m[1][2] = z * (k * y) + s * x;
        zDiag = c + k * zz;
        r->m[2][0] = z * (k * x) + s * y;
        r->m[2][1] = z * (k * y) - s * x;
        r->m[2][2] = zDiag;
    } else {
        r->m[0][0] = 1.0f;
        r->m[0][1] = 0.0f;
        r->m[0][2] = 0.0f;
        r->m[1][0] = 0.0f;
        r->m[1][1] = 1.0f;
        r->m[1][2] = 0.0f;
        r->m[2][0] = 0.0f;
        r->m[2][1] = 0.0f;
        r->m[2][2] = 1.0f;
    }
}

// Rotation (0x58, 3x3) from the rotation vector w (axis * angle), Rodrigues' formula; identity for a
// tiny angle. t goes to 0xBC.
void UpdateCameraPose(u8* p, const f32* w, f32 t) {
    CamRec* cr = (CamRec*)p;
    RotFromVec(&cr->pose.Mat(), *(const RVec3*)w);
    cr->fov = t;
}

void fn_8026E850(f32* pos, const f32* target, u8* cam, const f32* up);

// Re-aims the camera, then slides it along its view axis toward `dist` from the target.
void AdjustCameraPosition(u8* p, f32 k, f32 dist) {
    CamRec* cr = (CamRec*)p;
    f32 d[3];
    f32 up[3];
    up[0] = 0.0f;
    up[1] = 1.0f;
    up[2] = 0.0f;
    fn_8026E850((f32*)&cr->pose.origin, (f32*)&cr->carFrame.origin, p, up);
    d[0] = cr->carFrame.origin.x - cr->pose.origin.x;
    d[1] = cr->carFrame.origin.y - cr->pose.origin.y;
    d[2] = cr->carFrame.origin.z - cr->pose.origin.z;
    f32 e = PSVECDotProduct(&cr->pose.basis[2], (const Vec*)d) - dist;
    f32 t = e * k;
    f32 x = cr->pose.origin.x + cr->pose.basis[2].x * t;
    f32 y = cr->pose.origin.y + cr->pose.basis[2].y * t;
    f32 z = cr->pose.origin.z + cr->pose.basis[2].z * t;
    cr->pose.origin.x = x;
    cr->pose.origin.y = y;
    cr->pose.origin.z = z;
}

// A fixed camera placement: offset from the car frame, rotation vector in degrees, field of view.
// Camera frame = the car frame (0xC0) turned by the preset rotation and moved to its offset.
void SetupFixedCameraPose(u8* p) {
    CamRec* cr = (CamRec*)p;
    CamPreset c = {{0.0f, 1.1f, 0.9f}, {8.0f, 0.0f, 0.0f}, 86.25f};
    cr->pose = cr->carFrame;
    CamRotOff f;
    f.pos.Set(c.off.x, c.off.y, c.off.z);
    RotFromVec(&f.rot, RVec3(DegToRad(c.rot.x), DegToRad(c.rot.y), DegToRad(c.rot.z)));
    TransformPointByMtx((u8*)&cr->pose.origin, &f.pos, (u8*)&cr->carFrame);
    Mat3Mul(&cr->pose.Mat(), &f.rot, &cr->carFrame.Mat());
    f32 fovv = c.fov;
    cr->fov = 0.017453292f * fovv;
}

// As SetupFixedCameraPose, but the offset follows the car's first point (0x2450) instead of the preset's.
// Snapshot the car point before changing the frame; the sum borrows that stable value.
void fn_80275410(u8* p) {
    CamRec* cr = (CamRec*)p;
    const CamPreset k = {{1.7f, 0.4f, -0.3f}, {8.0f, -21.0f, 0.0f}, 65.25f};
    CamPreset c = k;
    CamRotOff f;  // rotation and offset are one 48-byte local, as in SetupFixedCameraPose (retail: offset right above the rotation)
    const CVec3 point = *(CVec3*)cr->car->wheels[1].local;
    cr->pose = cr->carFrame;
    AddInto(f.pos, point, RVec3(0.8f, 0.65f, -1.75f));
    RotFromVec(&f.rot, RVec3(DegToRad(c.rot.x), DegToRad(c.rot.y), DegToRad(c.rot.z)));
    TransformPointByMtx((u8*)&cr->pose.origin, &f.pos, (u8*)&cr->carFrame);
    Mat3Mul(&cr->pose.Mat(), &f.rot, &cr->carFrame.Mat());
    f32 fovv = c.fov;
    cr->fov = 0.017453292f * fovv;
}

// As SetupFixedCameraPose, but the offset follows the car's second point (0x2538) instead of the preset's.
void fn_802756A4(u8* p) {
    CamRec* cr = (CamRec*)p;
    const CamPreset k = {{1.9f, 0.7f, 0.1f}, {0.7f, 193.0f, -21.9f}, 64.3f};
    CamPreset c = k;
    CamRotOff f;  // rotation and offset are one 48-byte local, as in SetupFixedCameraPose (retail: offset right above the rotation)
    const CVec3 point = *(CVec3*)cr->car->wheels[3].local;
    cr->pose = cr->carFrame;
    AddInto(f.pos, point, RVec3(0.85f, 0.9f, 2.0f));
    RotFromVec(&f.rot, RVec3(DegToRad(c.rot.x), DegToRad(c.rot.y), DegToRad(c.rot.z)));
    TransformPointByMtx((u8*)&cr->pose.origin, &f.pos, (u8*)&cr->carFrame);
    Mat3Mul(&cr->pose.Mat(), &f.rot, &cr->carFrame.Mat());
    f32 fovv = c.fov;
    cr->fov = 0.017453292f * fovv;
}

void fn_80275938(u8* p) {
    CamRec* cr = (CamRec*)p;
    CamPreset c = {{-1.0f, 0.9f, -3.2f}, {5.8f, 63.6f, 1.8f}, 87.75f};
    cr->pose = cr->carFrame;
    CamRotOff f;
    f.pos.Set(c.off.x, c.off.y, c.off.z);
    RotFromVec(&f.rot, RVec3(DegToRad(c.rot.x), DegToRad(c.rot.y), DegToRad(c.rot.z)));
    TransformPointByMtx((u8*)&cr->pose.origin, &f.pos, (u8*)&cr->carFrame);
    Mat3Mul(&cr->pose.Mat(), &f.rot, &cr->carFrame.Mat());
    f32 fovv = c.fov;
    cr->fov = 0.017453292f * fovv;
}

double fmod(double x, double y);
double sin(double x);
double cos(double x);
int SnapToGroundWithHint(u8* ground, f32* pos);
extern f32 gPhysicsTime;         // game time
f32 lbl_8055F588;         // last ground height


// Orbits the camera around its target at `radius`, keeping it above the ground.

void OrbitCameraAroundCar(u8* p, f32 radius, f32 height, f32 speed) {
    CamRec* cr = (CamRec*)p;
    cr->f15C = fmod(speed * gPhysicsTime, 6.2831854820251465);
    f32 s = radius * (f32)sin(cr->f15C);
    f32 c = radius * (f32)cos(cr->f15C);
    CsVec pos;
    CsVec off;
    off.x = c;
    off.y = 0.0f;
    off.z = s;
    pos.x = cr->carFrame.origin.x + off.x;
    pos.y = cr->carFrame.origin.y + off.y;
    pos.z = cr->carFrame.origin.z + off.z;
    if (!SnapToGroundWithHint((u8*)&cr->h1EC, &pos.x)) {
        pos.y = 2.0f + lbl_8055F588;
        CsVec t(Lerp(pos.x, cr->carFrame.origin.x, 0.5f), Lerp(pos.y, cr->carFrame.origin.y, 0.5f),
                Lerp(pos.z, cr->carFrame.origin.z, 0.5f));
        pos = t;
    } else {
        lbl_8055F588 = pos.y;
    }
    pos.y += height;
    f32 up[3];
    up[0] = 0.0f;
    up[1] = 1.0f;
    up[2] = 0.0f;
    fn_8026E850(&pos.x, (f32*)&cr->carFrame.origin, p, up);
    cr->fov = 1.0471976f;
}


// As SetupFixedCameraPose, but relative to a level frame at the target: forward = the car's forward axis,
// up = world y made perpendicular.
void CalculateCameraPoseFromCarFrame(u8* p) {
    CamRec* cr = (CamRec*)p;
    CamPreset c = {{-28.5f, 9.1f, -9.1f}, {16.3f, 70.4f, -13.4f}, 18.75f};
    cr->pose = cr->carFrame;
    CamRotOff g;  // declared before f: retail has f below g on the stack
    PlainValMatrix f;
    f.origin.x = cr->carFrame.origin.x;
    f.origin.y = cr->carFrame.origin.y;
    f.origin.z = cr->carFrame.origin.z;
    f.basis[2].x = cr->carFrame.basis[2].x;
    f.basis[2].y = cr->carFrame.basis[2].y;
    f.basis[2].z = cr->carFrame.basis[2].z;
    f.basis[1].x = 0.0f;
    f.basis[1].y = 1.0f;
    f.basis[1].z = 0.0f;
    PSVECCrossProduct(&f.basis[1], &f.basis[2], &f.basis[0]);
    PSVECCrossProduct(&f.basis[2], &f.basis[0], &f.basis[1]);
    g.pos.Set(c.off.x, c.off.y, c.off.z);
    RotFromVec(&g.rot, RVec3(DegToRad(c.rot.x), DegToRad(c.rot.y), DegToRad(c.rot.z)));
    TransformPointByMtx((u8*)&cr->pose.origin, &g.pos, (u8*)&f);
    Mat3Mul(&cr->pose.Mat(), &g.rot, (Mat3*)&f);
    f32 fovv = c.fov;
    cr->fov = 0.017453292f * fovv;
}

void RestoreSavedCameraPose(u8* p) {
    CamRec* cr = (CamRec*)p;
    cr->pose = cr->saved;
    cr->fov = cr->f1D4;
}

void fn_80276044(u8* p) { GetCurrentNamedCamPose(p + 0x58, p + 0xBC); }

void fn_80276054(u8* p) { fn_802704D4(4, p); }

}  // extern "C"
