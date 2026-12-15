// Camera states (0x80273B4C-0x80276068): the physics camera's per-mode state objects and their
// update routines. Names are guesses.
#include "game/rmtx.h"
#include "game/common.h"
#include "game/moduletag.h"
#include "game/carbody.h"
#include "game/rvec.h"
#include "game/units.h"
#include <revolution/MTX/vec.h>
#include "game/camblend.h"
#include "game/camframe.h"
#include "game/camrec.h"
#include "game/math_types.h"
#include "game/plainvec.h"
#include <string.h>
#include "game/mathutil.h"
#include "game/vecmul.h"
#include "game/rotvec.h"
#include "game/tscale.h"
#include <math.h>


extern "C" {
void GetCurrentNamedCamPose(CamPose* out, f32* fov);
void UpdateChaseCameraUsingPreviousMode(int a, u8* p);
}


extern "C" {

void fn_80273B4C(CamRec* cr) {
    CarBody* car = cr->car;
    if (car) {
        f32 side = car->look_back ? -1.0f : 1.0f;
        f32 zero = 0.0f;
        f32 ang = zero * DegToRad(45.0f);
        Mat3 rot;
        Mat3FromEuler(&rot, RVec3(zero, ang * side, zero));
        Mat3Mul(&cr->pose.basis, &rot, &cr->pose.basis);
    }
}

// CFrame: common.h's PlainValMatrix.


int GetGroundAtXZ(const s16* hint, f32* pos, f32* normal, int* flags, f32 x, f32 z);


f32 fn_8018AE3C(CarBody* car);
f32 fn_8018AE44(CarBody* car);
f32 fn_8018AE4C(CarBody* car);

// Chase camera: follows the car's camera mount (the second one when the car is flipped), levels the
// up vector like AdjustCameraForGround, and adds the car's bounce unless snapping.
void CalculateCameraPoseFromCar(CamRec* c) {
    Mat3 rot;
    Mat3 flip;
    CVec3 n;
    CVec3 pos;
    CsVec bounce;
    Vec3 euler;
    Vec3 flipEuler;
    CVec3 w;
    if (c->reset) {
        c->smoothed_up.x = 0.0f;
        c->smoothed_up.y = 1.0f;
        c->smoothed_up.z = 0.0f;
        c->smoothed_bounce.x = 0.0f;
        c->smoothed_bounce.y = 0.0f;
        c->smoothed_bounce.z = 0.0f;
    }
    c->pose = c->carFrame;
    CarBody* car = c->car;
    MulVecM(&w, car->look_back ? (const CVec3*)&car->lookback_head_pos_x : (const CVec3*)&car->head_pos_x, &c->pose.basis);
    c->pose.origin.x = c->pose.origin.x + w.x;
    c->pose.origin.y = c->pose.origin.y + w.y;
    c->pose.origin.z = c->pose.origin.z + w.z;
    int flags = 0;
    static f32 cosLimit = (f32)cos(DegToRad(30.0f));
    if (!GetGroundAtXZ(c->car->hint, &pos.x, &n.x, &flags, c->carFrame.origin.x, c->carFrame.origin.z)) {
        n.x = c->carFrame.basis.y.x;
        n.y = c->carFrame.basis.y.y;
        n.z = c->carFrame.basis.y.z;
    } else {
        f32 t = (PSVECDotProduct(&n, &c->carFrame.basis.y) - cosLimit) / (1.0f - cosLimit);
        f32 s = 0.0f > t ? 0.0f : t;
        n.x = n.x * s;
        n.y = n.y * s;
        n.z = n.z * s;
        n.x = n.x + c->carFrame.basis.y.x * (1.0f - s);
        n.y = n.y + c->carFrame.basis.y.y * (1.0f - s);
        n.z = n.z + c->carFrame.basis.y.z * (1.0f - s);
    }
    f32 k = c->reset ? 0.0f : 0.95f;
    c->smoothed_up.x = c->smoothed_up.x * k;
    c->smoothed_up.y = c->smoothed_up.y * k;
    c->smoothed_up.z = c->smoothed_up.z * k;
    c->smoothed_up.x = c->smoothed_up.x + n.x * (1.0f - k);
    c->smoothed_up.y = c->smoothed_up.y + n.y * (1.0f - k);
    c->smoothed_up.z = c->smoothed_up.z + n.z * (1.0f - k);
    TScale(&c->pose.basis.y, &c->smoothed_up, 0.5f);
    TAddSTo(&c->pose.basis.y, &c->carFrame.basis.y, 0.5f);
    PSVECCrossProduct(&c->pose.basis.y, &c->pose.basis.z, &c->pose.basis.x);
    PSVECCrossProduct(&c->pose.basis.x, &c->pose.basis.y, &c->pose.basis.z);
    Orthonormalize(&c->pose);
    if (!c->reset) {
        TScale(&c->smoothed_bounce, &c->smoothed_bounce, 0.96f);
        bounce.Set(fn_8018AE3C(c->car), fn_8018AE44(c->car), fn_8018AE4C(c->car));
        TAddSTo(&c->smoothed_bounce, &bounce, 1.0f - 0.96f);
        f32 f = 5.0f * (-0.005f * fn_8018AE4C(c->car));
        c->pose.origin.x = c->pose.origin.x + c->carFrame.basis.z.x * f;
        c->pose.origin.y = c->pose.origin.y + c->carFrame.basis.z.y * f;
        c->pose.origin.z = c->pose.origin.z + c->carFrame.basis.z.z * f;
        f32 g = 2.0f * (5.0f * (-0.005f * (fn_8018AE44(c->car) - 0.9f * c->smoothed_bounce.y)));
        c->pose.origin.x = c->pose.origin.x + c->carFrame.basis.y.x * g;
        c->pose.origin.y = c->pose.origin.y + c->carFrame.basis.y.y * g;
        c->pose.origin.z = c->pose.origin.z + c->carFrame.basis.y.z * g;
    }
    fn_80273B4C(c);
    euler.x = c->car->head_pitch;
    euler.y = 0.0f;
    euler.z = 0.0f;
    Mat3FromEuler(&rot, euler);
    Mat3Mul(&c->pose.basis, &rot, &c->pose.basis);
    if (c->car->look_back) {
        flipEuler.x = 0.0f;
        flipEuler.y = 3.1415927f;
        flipEuler.z = 0.0f;
        Mat3FromEuler(&flip, flipEuler);
        Mat3Mul(&c->pose.basis, &flip, &c->pose.basis);
    }
}


void UpdateCameraFrameFromCar(CamRec* p);

// Camera frame (0x58) = the car-relative frame (0xC0), moved by a lift that follows the car's 0x2458 value;
// flag 0x260C on the car takes UpdateCameraFrameFromCar instead.
void UpdateCameraFrame(CamRec* cr) {
    CarBody* car = cr->car;
    if (car->look_back) {
        UpdateCameraFrameFromCar(cr);
        return;
    }
    CVec3 local_offset;
    CVec3 world_offset;
    cr->pose = cr->carFrame;
    f32 h = car->wheels[1].local[2] - In(55.0f);
    local_offset.Set(0.0f, 0.8f, -0.1f + h);
    MulVecM(&world_offset, &local_offset, &cr->pose.basis);
    cr->pose.origin.x = cr->pose.origin.x + world_offset.x;
    cr->pose.origin.y = cr->pose.origin.y + world_offset.y;
    cr->pose.origin.z = cr->pose.origin.z + world_offset.z;
    fn_80273B4C(cr);
}

void fn_8027445C(CamRec* p) { UpdateCameraFrame(p); }


// Camera frame (0x58) = the car-relative frame (0xC0) turned about y by pi and lifted.
void UpdateCameraFrameFromCar(CamRec* cr) {
    Mat3 rot;
    f32 euler[3];
    CVec3 local_offset;
    CVec3 world_offset;
    cr->pose = cr->carFrame;
    euler[0] = 0.0f;
    euler[1] = 3.1415927f;
    euler[2] = 0.0f;
    Mat3FromEuler(&rot, *(const Vec3*)euler);
    Mat3Mul(&cr->pose.basis, &rot, &cr->pose.basis);
    local_offset.x = 0.0f;
    local_offset.y = 0.8f;
    local_offset.z = 0.0f;
    MulVecM(&world_offset, &local_offset, &cr->pose.basis);
    cr->pose.origin.x = cr->pose.origin.x + world_offset.x;
    cr->pose.origin.y = cr->pose.origin.y + world_offset.y;
    cr->pose.origin.z = cr->pose.origin.z + world_offset.z;
}

void UpdateOverheadCamera(u8* unused, CamRec* cr) {
    cr->pose.Identity();
    Mat3 rot;
    Mat3FromEuler(&rot, RVec3(1.5707964f, 0.0f, 0.0f));
    Mat3Mul(&cr->pose.basis, &rot, &cr->pose.basis);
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

extern f32 __float_epsilon[];  // epsilon

// Aims the camera frame (0x58) from its position (0x7C) at the look point (0x4C), with world y as up
// (the car's forward axis when looking straight down). A positive `dist` pulls the camera toward that
// distance by `stiff`; the fov follows from `width` / `zoom` and the remaining distance unless `fov` is
// given.
void UpdateCameraOrientation(CamRec* cr, f32 fov, f32 dist, f32 zoom, f32 stiff) {
    f32 dx = cr->look_at.x - cr->pose.origin.x;
    f32 dy = cr->look_at.y - cr->pose.origin.y;
    f32 dz = cr->look_at.z - cr->pose.origin.z;
    cr->pose.basis.z.x = dx;
    cr->pose.basis.z.y = dy;
    cr->pose.basis.z.z = dz;
    f32 absX = (f32)AbsD(dx);
    if (absX <= __float_epsilon[0]) {
        f32 absZ = (f32)AbsD(dz);
        if (absZ <= __float_epsilon[0]) {
            cr->pose.basis.z.x = cr->carFrame.basis.z.x;
            cr->pose.basis.z.z = cr->carFrame.basis.z.z;
        }
    }
    CsVec up(0.0f, 1.0f, 0.0f);
    PSVECCrossProduct(&up, &cr->pose.basis.z, &cr->pose.basis.x);
    PSVECCrossProduct(&cr->pose.basis.z, &cr->pose.basis.x, &cr->pose.basis.y);
    Orthonormalize(&cr->pose);
    f32 d = PSVECDistance(&cr->pose.origin, &cr->look_at);
    if (dist > 0.0f) {
        f32 k = (1.0f - stiff) * (d - dist);
        cr->pose.origin.x = cr->pose.origin.x + cr->pose.basis.z.x * k;
        cr->pose.origin.y = cr->pose.origin.y + cr->pose.basis.z.y * k;
        cr->pose.origin.z = cr->pose.origin.z + cr->pose.basis.z.z * k;
    }
    d = PSVECDistance(&cr->pose.origin, &cr->look_at);
    f32 lo = DegToRad(18.75f);
    f32 v = DegToRad(112.5f);
    f32 half = DegToRad(67.5f);
    f32 inv = zoom > 0.1f ? 1.0f / zoom : 1.0f;
    f32 w = Ft(100.0f) * inv;
    f32 a = 2.0f * (f32)atan(w / d * (f32)tan(half / 2.0f));
    v = v < a ? v : a;
    v = v > lo ? v : lo;
    if (fov > 0.0f) {
        cr->fov = fov;
        cr->lastFov = fov;
    } else {
        f32 prev = cr->lastFov;
        f32 f = Lerp(prev, v, 1.0f);
        cr->fov = f;
        cr->lastFov = f;
    }
    cr->vel.x = 0.0f;
    cr->vel.y = 0.0f;
    cr->vel.z = 0.0f;
}


// Moves the camera by `move` in the car frame, then levels its up vector (0x28) toward the ground
// normal below the target (or the car's up axis), and rebuilds the frame around it.
void AdjustCameraForGround(CamRec* c, const CVec3* move) {
    if (c->reset) {
        c->smoothed_up.x = 0.0f;
        c->smoothed_up.y = 1.0f;
        c->smoothed_up.z = 0.0f;
        c->smoothed_bounce.x = 0.0f;
        c->smoothed_bounce.y = 0.0f;
        c->smoothed_bounce.z = 0.0f;
    }
    CVec3 n;
    CVec3 pos;
    CVec3 w;
    c->pose = c->carFrame;
    MulVecM(&w, move, &c->pose.basis);
    c->pose.origin.x = c->pose.origin.x + w.x;
    c->pose.origin.y = c->pose.origin.y + w.y;
    c->pose.origin.z = c->pose.origin.z + w.z;
    int flags = 0;
    static f32 cosLimit = (f32)cos(DegToRad(30.0f));
    if (!GetGroundAtXZ(c->car->hint, &pos.x, &n.x, &flags, c->carFrame.origin.x, c->carFrame.origin.z)) {
        n.x = c->carFrame.basis.y.x;
        n.y = c->carFrame.basis.y.y;
        n.z = c->carFrame.basis.y.z;
    } else {
        f32 t = (PSVECDotProduct(&n, &c->carFrame.basis.y) - cosLimit) / (1.0f - cosLimit);
        f32 s = 0.0f > t ? 0.0f : t;
        n.x = n.x * s;
        n.y = n.y * s;
        n.z = n.z * s;
        n.x = n.x + c->carFrame.basis.y.x * (1.0f - s);
        n.y = n.y + c->carFrame.basis.y.y * (1.0f - s);
        n.z = n.z + c->carFrame.basis.y.z * (1.0f - s);
    }
    f32 k = c->reset ? 0.0f : 0.9f;
    c->smoothed_up.x = c->smoothed_up.x * k;
    c->smoothed_up.y = c->smoothed_up.y * k;
    c->smoothed_up.z = c->smoothed_up.z * k;
    c->smoothed_up.x = c->smoothed_up.x + n.x * (1.0f - k);
    c->smoothed_up.y = c->smoothed_up.y + n.y * (1.0f - k);
    c->smoothed_up.z = c->smoothed_up.z + n.z * (1.0f - k);
    TScale(&c->pose.basis.y, &c->smoothed_up, 0.5f);
    TAddSTo(&c->pose.basis.y, &c->carFrame.basis.y, 0.5f);
    PSVECCrossProduct(&c->pose.basis.y, &c->pose.basis.z, &c->pose.basis.x);
    PSVECCrossProduct(&c->pose.basis.x, &c->pose.basis.y, &c->pose.basis.z);
    Orthonormalize(&c->pose);
}

void UpdateTvZoomCamera(CamRec* p) { UpdateCameraOrientation(p, -1.0f, -1.0f, -1.0f, 0.0f); }

void UpdateTvCloseupCamera(CamRec* cr) {
    f32 d[3];
    d[0] = cr->pose.origin.x - cr->carFrame.origin.x;
    d[1] = cr->pose.origin.y - cr->carFrame.origin.y;
    d[2] = cr->pose.origin.z - cr->carFrame.origin.z;
    f32 m = PSVECMag((const Vec*)d);
    if (m > Ft(600.0f)) {
        f32 s = -(m - Ft(600.0f)) / m;
        cr->pose.origin.x = cr->pose.origin.x + d[0] * s;
        cr->pose.origin.y = cr->pose.origin.y + d[1] * s;
        cr->pose.origin.z = cr->pose.origin.z + d[2] * s;
    }
    UpdateCameraOrientation(cr, -1.0f, 25.0f, 6.0f, 0.15f);
}


// CamVec: rvec.h's RVec3.

struct CamPreset {
    Vec off;
    Vec rot;
    f32 fov;
};

void TransformPointByMtx(u8* out, const RVec3* v, const u8* frame);

// A camera frame offset: rotation then translation (one 48-byte local; helper name unproven).


// Rotation (0x58, 3x3) from the rotation vector w (axis * angle), Rodrigues' formula; identity for a
// tiny angle. t goes to 0xBC.
void UpdateCameraPose(CamRec* cr, const f32* rotation, f32 t) {
    SetRotVec(&cr->pose.basis, *(const Vec*)rotation);
    cr->fov = t;
}


// Re-aims the camera, then slides it along its view axis toward `dist` from the target.
void AdjustCameraPosition(CamRec* cr, f32 k, f32 dist) {
    f32 d[3];
    AimCamera(cr->pose.origin, cr->carFrame.origin, cr, RVec3(0.0f, 1.0f, 0.0f));
    d[0] = cr->carFrame.origin.x - cr->pose.origin.x;
    d[1] = cr->carFrame.origin.y - cr->pose.origin.y;
    d[2] = cr->carFrame.origin.z - cr->pose.origin.z;
    f32 distance_error = PSVECDotProduct(&cr->pose.basis.z, (const Vec*)d) - dist;
    f32 t = distance_error * k;
    cr->pose.origin.x += cr->pose.basis.z.x * t;
    cr->pose.origin.y += cr->pose.basis.z.y * t;
    cr->pose.origin.z += cr->pose.basis.z.z * t;
}

// A fixed camera placement: offset from the car frame, rotation vector in degrees, field of view.
// Camera frame = the car frame (0xC0) turned by the preset rotation and moved to its offset.
void SetupFixedCameraPose(CamRec* cr) {
    CamPreset preset = {{0.0f, 1.1f, 0.9f}, {8.0f, 0.0f, 0.0f}, 86.25f};
    cr->pose = cr->carFrame;
    RMtx local_frame;
    local_frame.pos.Set(preset.off.x, preset.off.y, preset.off.z);
    SetRotVec(&local_frame.rot, RVec3(DegToRad(preset.rot.x), DegToRad(preset.rot.y), DegToRad(preset.rot.z)));
    TransformPointByMtx((u8*)&cr->pose.origin, &local_frame.pos, (u8*)&cr->carFrame);
    Mat3Mul(&cr->pose.basis, &local_frame.rot, &cr->carFrame.basis);
    f32 fovv = preset.fov;
    cr->fov = 0.017453292f * fovv;
}

// As SetupFixedCameraPose, but the offset follows the car's first point (0x2450) instead of the preset's.
// Snapshot the car point before changing the frame; the sum borrows that stable value.
void SetupWheelCameraPose(CamRec* cr) {
    const CamPreset k = {{1.7f, 0.4f, -0.3f}, {8.0f, -21.0f, 0.0f}, 65.25f};
    CamPreset preset = k;
    RMtx local_frame;  // rotation and offset are one 48-byte local, as in SetupFixedCameraPose (retail: offset right above the rotation)
    const RVec3 point = *(RVec3*)cr->car->wheels[1].local;
    cr->pose = cr->carFrame;
    local_frame.pos = point;
    local_frame.pos += RVec3(0.8f, 0.65f, -1.75f);
    SetRotVec(&local_frame.rot, RVec3(DegToRad(preset.rot.x), DegToRad(preset.rot.y), DegToRad(preset.rot.z)));
    TransformPointByMtx((u8*)&cr->pose.origin, &local_frame.pos, (u8*)&cr->carFrame);
    Mat3Mul(&cr->pose.basis, &local_frame.rot, &cr->carFrame.basis);
    f32 fovv = preset.fov;
    cr->fov = 0.017453292f * fovv;
}

// As SetupFixedCameraPose, but the offset follows the car's second point (0x2538) instead of the preset's.
void SetupReverseWheelCameraPose(CamRec* cr) {
    const CamPreset k = {{1.9f, 0.7f, 0.1f}, {0.7f, 193.0f, -21.9f}, 64.3f};
    CamPreset preset = k;
    RMtx local_frame;  // rotation and offset are one 48-byte local, as in SetupFixedCameraPose (retail: offset right above the rotation)
    const RVec3 point = *(RVec3*)cr->car->wheels[3].local;
    cr->pose = cr->carFrame;
    local_frame.pos = point;
    local_frame.pos += RVec3(0.85f, 0.9f, 2.0f);
    SetRotVec(&local_frame.rot, RVec3(DegToRad(preset.rot.x), DegToRad(preset.rot.y), DegToRad(preset.rot.z)));
    TransformPointByMtx((u8*)&cr->pose.origin, &local_frame.pos, (u8*)&cr->carFrame);
    Mat3Mul(&cr->pose.basis, &local_frame.rot, &cr->carFrame.basis);
    f32 fovv = preset.fov;
    cr->fov = 0.017453292f * fovv;
}

void SetupButtCameraPose(CamRec* cr) {
    CamPreset preset = {{-1.0f, 0.9f, -3.2f}, {5.8f, 63.6f, 1.8f}, 87.75f};
    cr->pose = cr->carFrame;
    RMtx local_frame;
    local_frame.pos.Set(preset.off.x, preset.off.y, preset.off.z);
    SetRotVec(&local_frame.rot, RVec3(DegToRad(preset.rot.x), DegToRad(preset.rot.y), DegToRad(preset.rot.z)));
    TransformPointByMtx((u8*)&cr->pose.origin, &local_frame.pos, (u8*)&cr->carFrame);
    Mat3Mul(&cr->pose.basis, &local_frame.rot, &cr->carFrame.basis);
    f32 fovv = preset.fov;
    cr->fov = 0.017453292f * fovv;
}

int SnapToGroundWithHint(s16* hint, f32* pos);
extern f32 gPhysicsTime;         // game time
f32 gOrbitCamGroundY;


// Orbits the camera around its target at `radius`, keeping it above the ground.

void OrbitCameraAroundCar(CamRec* cr, f32 radius, f32 height, f32 speed) {
    cr->orbitAngle = BumpAngle(speed, gPhysicsTime);
    CsVec pos;
    CsVec off(radius * (f32)cos(cr->orbitAngle), 0.0f, radius * (f32)sin(cr->orbitAngle));
    pos.x = cr->carFrame.origin.x + off.x;
    pos.y = cr->carFrame.origin.y + off.y;
    pos.z = cr->carFrame.origin.z + off.z;
    if (!SnapToGroundWithHint(&cr->camGroundHint, &pos.x)) {
        pos.y = 2.0f + gOrbitCamGroundY;
        CsVec t(Lerp(pos.x, cr->carFrame.origin.x, 0.5f), Lerp(pos.y, cr->carFrame.origin.y, 0.5f),
                Lerp(pos.z, cr->carFrame.origin.z, 0.5f));
        pos = t;
    } else {
        gOrbitCamGroundY = pos.y;
    }
    pos.y += height;
    AimCamera(pos, cr->carFrame.origin, cr, RVec3(0.0f, 1.0f, 0.0f));
    cr->fov = DegToRad(60.0f);
}


// As SetupFixedCameraPose, but relative to a level frame at the target: forward = the car's forward axis,
// up = world y made perpendicular.
void CalculateCameraPoseFromCarFrame(CamRec* cr) {
    CamPreset preset = {{-28.5f, 9.1f, -9.1f}, {16.3f, 70.4f, -13.4f}, 18.75f};
    cr->pose = cr->carFrame;
    RMtx local_frame;  // declared before f: retail has f below g on the stack
    PlainValMatrix f;
    f.origin.x = cr->carFrame.origin.x;
    f.origin.y = cr->carFrame.origin.y;
    f.origin.z = cr->carFrame.origin.z;
    f.basis.z.x = cr->carFrame.basis.z.x;
    f.basis.z.y = cr->carFrame.basis.z.y;
    f.basis.z.z = cr->carFrame.basis.z.z;
    f.basis.y.x = 0.0f;
    f.basis.y.y = 1.0f;
    f.basis.y.z = 0.0f;
    PSVECCrossProduct(&f.basis.y, &f.basis.z, &f.basis.x);
    PSVECCrossProduct(&f.basis.z, &f.basis.x, &f.basis.y);
    local_frame.pos.Set(preset.off.x, preset.off.y, preset.off.z);
    SetRotVec(&local_frame.rot, RVec3(DegToRad(preset.rot.x), DegToRad(preset.rot.y), DegToRad(preset.rot.z)));
    TransformPointByMtx((u8*)&cr->pose.origin, &local_frame.pos, (u8*)&f);
    Mat3Mul(&cr->pose.basis, &local_frame.rot, &f.basis);
    f32 fovv = preset.fov;
    cr->fov = 0.017453292f * fovv;
}

void RestoreSavedCameraPose(CamRec* cr) {
    cr->pose = cr->saved;
    cr->fov = cr->saved_fov;
}

void UpdateNamedCameraView(CamRec* p) { GetCurrentNamedCamPose(&p->pose, &p->fov); }

void UpdateChaseCameraFromPreviousMode(u8* p) { UpdateChaseCameraUsingPreviousMode(4, p); }

}  // extern "C"
