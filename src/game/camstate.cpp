// Camera states: the physics camera's per-mode state objects and their update routines.
// Called by: cammgr, physcam.
#include "game/camfov.h"
#include "game/namedcam.h"
#include "game/camstate.h"
#include "game/ground.h"
#include "game/physics.h"
#include "game/valmatrix_mul.h"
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
#include <math.h>
#include "game/vec3_inl.h"




// Does not turn: the angle is 0 times 45 degrees.
void TurnCameraForLookBack(CamRec* cr) {
    CarBody* car = cr->car;
    if (car) {
        f32 side = car->look_back ? -1.0f : 1.0f;
        f32 zero = 0.0f;
        f32 ang = zero * DegToRad(45.0f);
        TurnEuler(&cr->pose.rot, RVec3(zero, ang * side, zero));
    }
}






// Unused: nothing selects camera mode 0 (kCamCarPose), the in-car view with the dashboard. Would put the camera at
// head_pos (lookback_head_pos while look_back is set), level the up vector like AdjustCameraForGround, add the car's
// bounce unless snapping, tilt by head_pitch and, while look_back is set, turn half a turn about y.
void CalculateCameraPoseFromCar(CamRec* c) {
    ValVec3 n;
    ValVec3 pos;
    RVec3 bounce;
    ValVec3 euler;
    ValVec3 flipEuler;
    ValVec3 w;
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
    MulVecM(&w, car->look_back ? &car->lookback_head_pos : &car->head_pos, &c->pose.rot);
    AddVec3(&c->pose.pos, c->pose.pos, w);
    // Fade the ground normal's weight to zero at 30 degrees from the car's up axis.
    s32 material = 0;
    static f32 cosLimit = (f32)cos(DegToRad(30.0f));
    if (!GetGroundAtXZ(c->car->hint, &pos, &n, &material, c->carFrame.pos.x, c->carFrame.pos.z)) {
        n.x = c->carFrame.rot.y.x;
        n.y = c->carFrame.rot.y.y;
        n.z = c->carFrame.rot.y.z;
    } else {
        f32 t = (PSVECDotProduct(&n, &c->carFrame.rot.y) - cosLimit) / (1.0f - cosLimit);
        f32 s = MaxF(0.0f, t);
        ScaleVector(&n, n, s);
        n.x = n.x + c->carFrame.rot.y.x * (1.0f - s);
        n.y = n.y + c->carFrame.rot.y.y * (1.0f - s);
        n.z = n.z + c->carFrame.rot.y.z * (1.0f - s);
    }
    f32 k = c->reset ? 0.0f : 0.95f;
    ScaleVector(&c->smoothed_up, c->smoothed_up, k);
    c->smoothed_up.x = c->smoothed_up.x + n.x * (1.0f - k);
    c->smoothed_up.y = c->smoothed_up.y + n.y * (1.0f - k);
    c->smoothed_up.z = c->smoothed_up.z + n.z * (1.0f - k);
    ScaleVector(&c->pose.rot.y, c->smoothed_up, 0.5f);
    AddScaledVec3(&c->pose.rot.y, c->pose.rot.y, c->carFrame.rot.y, 0.5f);
    PSVECCrossProduct(&c->pose.rot.y, &c->pose.rot.z, &c->pose.rot.x);
    PSVECCrossProduct(&c->pose.rot.x, &c->pose.rot.y, &c->pose.rot.z);
    Orthonormalize(&c->pose);
    // Use raw Z bounce along the car and subtract 90 percent of smoothed Y bounce from the up-axis input.
    if (!c->reset) {
        ScaleVector(&c->smoothed_bounce, c->smoothed_bounce, 0.96f);
        bounce.Set(c->car->GetBounceX(), c->car->GetBounceY(), c->car->GetBounceZ());
        AddScaledVec3(&c->smoothed_bounce, c->smoothed_bounce, bounce, 1.0f - 0.96f);
        f32 f = 5.0f * (-0.005f * c->car->GetBounceZ());
        AddScaledVec3(&c->pose.pos, c->pose.pos, c->carFrame.rot.z, f);
        f32 g = 2.0f * (5.0f * (-0.005f * (c->car->GetBounceY() - 0.9f * c->smoothed_bounce.y)));
        AddScaledVec3(&c->pose.pos, c->pose.pos, c->carFrame.rot.y, g);
    }
    TurnCameraForLookBack(c);
    euler.x = c->car->head_pitch;
    euler.y = 0.0f;
    euler.z = 0.0f;
    TurnEuler(&c->pose.rot, euler);
    if (c->car->look_back) {
        flipEuler.x = 0.0f;
        flipEuler.y = M_PI;
        flipEuler.z = 0.0f;
        TurnEuler(&c->pose.rot, flipEuler);
    }
}



// Camera pose = cr->carFrame moved, in its own axes, 0.8 up and along z by wheel 1's mount z less 55 in and 0.1;
// while car->look_back is set, UpdateCameraFrameFromCar runs instead.
void UpdateCameraFrame(CamRec* cr) {
    CarBody* car = cr->car;
    if (car->look_back) {
        UpdateCameraFrameFromCar(cr);
        return;
    }
    ValVec3 local_offset;
    ValVec3 world_offset;
    cr->pose = cr->carFrame;
    f32 h = car->wheels[1].local.z - In(55.0f);
    local_offset.Set(0.0f, 0.8f, -0.1f + h);
    MulVecM(&world_offset, &local_offset, &cr->pose.rot);
    AddVec3(&cr->pose.pos, cr->pose.pos, world_offset);
    TurnCameraForLookBack(cr);
}

// Unused mounted view wrapper. Would offset the camera from the wheel mount or switch frames for a rear view.
void UpdateCarMountedCamera(CamRec* p) { UpdateCameraFrame(p); }


// Camera frame (0x58) = the car-relative frame (0xC0) turned about y by pi and lifted.
void UpdateCameraFrameFromCar(CamRec* cr) {
    cr->pose = cr->carFrame;
    RVec3 euler(0.0f, M_PI, 0.0f);
    TurnEuler(&cr->pose.rot, euler);
    RVec3 local_offset(0.0f, 0.8f, 0.0f);
    ValVec3 world_offset;
    MulVecM(&world_offset, &local_offset, &cr->pose.rot);
    AddVec3(&cr->pose.pos, cr->pose.pos, world_offset);
}

// Overhead view (kCamOverhead, kCamOverhead2): above the car frame's position, 10.1 up for kCamOverhead and 50 for
// the other, turned a quarter turn about x; zeroes vel.y. The int is not read.
void UpdateOverheadCamera(int unused, CamRec* cr) {
    cr->pose.Identity();
    TurnEuler(&cr->pose.rot, RVec3(M_PI / 2.0f, 0.0f, 0.0f));
    cr->pose.pos.x = cr->carFrame.pos.x;
    cr->pose.pos.y = cr->carFrame.pos.y;
    cr->pose.pos.z = cr->carFrame.pos.z;
    f32 h;
    if (cr->mode == 10) {
        h = 10.1f;
    } else {
        h = 50.0f;
    }
    cr->pose.pos.y += h;
    cr->vel.y = 0.0f;
}


// Aims cr->pose from cr->pose.pos at cr->look_at with world y up (for a vertical sightline it takes the car's
// forward x and z). A positive `dist` moves it 1 - `stiff` of the gap toward that distance. A positive `fov` is
// used as is; else the angle comes from the remaining distance and 100 ft (divided by `zoom` when it is over 0.1),
// clamped to 18.75-112.5 degrees.
void UpdateCameraOrientation(CamRec* cr, f32 fov, f32 dist, f32 zoom, f32 stiff) {
    f32 dx = cr->look_at.x - cr->pose.pos.x;
    f32 dy = cr->look_at.y - cr->pose.pos.y;
    f32 dz = cr->look_at.z - cr->pose.pos.z;
    cr->pose.rot.z.x = dx;
    cr->pose.rot.z.y = dy;
    cr->pose.rot.z.z = dz;
    f32 absX = (f32)AbsD(dx);
    if (absX <= FLT_EPSILON) {
        f32 absZ = FAbs(dz);
        if (absZ <= FLT_EPSILON) {
            cr->pose.rot.z.x = cr->carFrame.rot.z.x;
            cr->pose.rot.z.z = cr->carFrame.rot.z.z;
        }
    }
    RVec3 up(0.0f, 1.0f, 0.0f);
    PSVECCrossProduct(&up, &cr->pose.rot.z, &cr->pose.rot.x);
    PSVECCrossProduct(&cr->pose.rot.z, &cr->pose.rot.x, &cr->pose.rot.y);
    Orthonormalize(&cr->pose);
    f32 d = PSVECDistance(&cr->pose.pos, &cr->look_at);
    if (dist > 0.0f) {
        f32 k = (1.0f - stiff) * (d - dist);
        AddScaledVec3(&cr->pose.pos, cr->pose.pos, cr->pose.rot.z, k);
    }
    d = PSVECDistance(&cr->pose.pos, &cr->look_at);
    f32 lo = DegToRad(18.75f);
    f32 v = DegToRad(112.5f);
    f32 half = DegToRad(67.5f);
    f32 inv = zoom > 0.1f ? 1.0f / zoom : 1.0f;
    f32 w = Ft(100.0f) * inv;
    f32 a = 2.0f * (f32)atan(w / d * (f32)tan(half / 2.0f));
    v = MinF(v, a);
    v = MaxF(v, lo);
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
void AdjustCameraForGround(CamRec* c, const ValVec3* move) {
    if (c->reset) {
        c->smoothed_up.x = 0.0f;
        c->smoothed_up.y = 1.0f;
        c->smoothed_up.z = 0.0f;
        c->smoothed_bounce.x = 0.0f;
        c->smoothed_bounce.y = 0.0f;
        c->smoothed_bounce.z = 0.0f;
    }
    ValVec3 n;
    ValVec3 pos;
    ValVec3 w;
    c->pose = c->carFrame;
    MulVecM(&w, move, &c->pose.rot);
    AddVec3(&c->pose.pos, c->pose.pos, w);
    s32 material = 0;
    static f32 cosLimit = (f32)cos(DegToRad(30.0f));
    if (!GetGroundAtXZ(c->car->hint, &pos, &n, &material, c->carFrame.pos.x, c->carFrame.pos.z)) {
        n.x = c->carFrame.rot.y.x;
        n.y = c->carFrame.rot.y.y;
        n.z = c->carFrame.rot.y.z;
    } else {
        f32 t = (PSVECDotProduct(&n, &c->carFrame.rot.y) - cosLimit) / (1.0f - cosLimit);
        f32 s = MaxF(0.0f, t);
        ScaleVector(&n, n, s);
        n.x = n.x + c->carFrame.rot.y.x * (1.0f - s);
        n.y = n.y + c->carFrame.rot.y.y * (1.0f - s);
        n.z = n.z + c->carFrame.rot.y.z * (1.0f - s);
    }
    f32 k = c->reset ? 0.0f : 0.9f;
    ScaleVector(&c->smoothed_up, c->smoothed_up, k);
    c->smoothed_up.x = c->smoothed_up.x + n.x * (1.0f - k);
    c->smoothed_up.y = c->smoothed_up.y + n.y * (1.0f - k);
    c->smoothed_up.z = c->smoothed_up.z + n.z * (1.0f - k);
    ScaleVector(&c->pose.rot.y, c->smoothed_up, 0.5f);
    AddScaledVec3(&c->pose.rot.y, c->pose.rot.y, c->carFrame.rot.y, 0.5f);
    PSVECCrossProduct(&c->pose.rot.y, &c->pose.rot.z, &c->pose.rot.x);
    PSVECCrossProduct(&c->pose.rot.x, &c->pose.rot.y, &c->pose.rot.z);
    Orthonormalize(&c->pose);
}

// Fallback TV starts 1.5 above ground and clamps its distance-based field of view to 18.75-112.5 degrees.
void UpdateTvZoomCamera(CamRec* p) { UpdateCameraOrientation(p, -1.0f, -1.0f, -1.0f, 0.0f); }

// The TV close-up camera (kTvCamCloseup): brought within Ft(600) of the car, then aimed at look_at, moved toward 25
// from it and given the fov for zoom 6 (UpdateCameraOrientation).
void UpdateTvCloseupCamera(CamRec* cr) {
    ValVec3 d;
    SubtractVec3(&d, cr->pose.pos, cr->carFrame.pos);
    f32 m = PSVECMag(&d);
    if (m > Ft(600.0f)) {
        f32 s = -(m - Ft(600.0f)) / m;
        AddScaledVec3(&cr->pose.pos, cr->pose.pos, d, s);
    }
    UpdateCameraOrientation(cr, -1.0f, 25.0f, 6.0f, 0.15f);
}


struct CamPreset {
    // No US TV camera uses this local offset. The two wheel presets would use wheel positions instead.
    Vec off;
    // No US TV camera uses this rotation vector. The preset routines convert its components from degrees to radians.
    Vec rot;
    // No US TV camera uses this field of view. Preset routines convert it from degrees to radians.
    f32 fov;
};


// Sets cr->pose.rot from rotation (axis * angle, Rodrigues' formula; identity for a tiny angle)
// and stores fov in cr->fov.
void UpdateCameraPose(CamRec* cr, const ValVec3& rotation, f32 fov) {
    SetRotVec(&cr->pose.rot, rotation);
    cr->fov = fov;
}


// Re-aims the camera, then slides it along its view axis toward `dist` from the target.
void AdjustCameraPosition(CamRec* cr, f32 k, f32 dist) {
    ValVec3 d;
    AimCamera(cr->pose.pos, cr->carFrame.pos, cr, RVec3(0.0f, 1.0f, 0.0f));
    SubtractVec3(&d, cr->carFrame.pos, cr->pose.pos);
    f32 distance_error = PSVECDotProduct(&cr->pose.rot.z, &d) - dist;
    f32 t = distance_error * k;
    cr->pose.pos.AddScaled(cr->pose.rot.z, t);
}

// A fixed camera placement: offset from the car frame, rotation vector in degrees, field of view.
// Camera frame = the car frame (0xC0) turned by the preset rotation and moved to its offset.
void SetupFixedCameraPose(CamRec* cr) {
    CamPreset preset = {{0.0f, 1.1f, 0.9f}, {8.0f, 0.0f, 0.0f}, 86.25f};
    cr->pose = cr->carFrame;
    ValMatrix local_frame;
    local_frame.pos.Set(preset.off.x, preset.off.y, preset.off.z);
    SetRotVec(&local_frame.rot, RVec3(DegToRad(preset.rot.x), DegToRad(preset.rot.y), DegToRad(preset.rot.z)));
    MulRigidMtx(&cr->pose, local_frame, &cr->carFrame);
    f32 fovv = preset.fov;
    cr->fov = DegToRad(fovv);
}

// The camera offset is wheels[1].local + (0.8, 0.65, -1.75) in the car frame;
// the preset gives only the rotation and fov.
// The wheel position is read before the car frame is copied into the camera pose.
void SetupWheelCameraPose(CamRec* cr) {
    CamPreset preset = {{1.7f, 0.4f, -0.3f}, {8.0f, -21.0f, 0.0f}, 65.25f};
    ValMatrix local_frame;  // rotation and offset are one 48-byte local, as in SetupFixedCameraPose
    const RVec3 point = cr->car->wheels[1].local;
    cr->pose = cr->carFrame;
    local_frame.pos = point;
    local_frame.pos += RVec3(0.8f, 0.65f, -1.75f);
    SetRotVec(&local_frame.rot, RVec3(DegToRad(preset.rot.x), DegToRad(preset.rot.y), DegToRad(preset.rot.z)));
    MulRigidMtx(&cr->pose, local_frame, &cr->carFrame);
    f32 fovv = preset.fov;
    cr->fov = DegToRad(fovv);
}

// The camera offset is wheels[3].local + (0.85, 0.9, 2.0) in the car frame;
// the preset gives only the rotation and fov.
// The wheel position is read before the car frame is copied into the camera pose.
void SetupReverseWheelCameraPose(CamRec* cr) {
    CamPreset preset = {{1.9f, 0.7f, 0.1f}, {0.7f, 193.0f, -21.9f}, 64.3f};
    ValMatrix local_frame;  // rotation and offset are one 48-byte local, as in SetupFixedCameraPose
    const RVec3 point = cr->car->wheels[3].local;
    cr->pose = cr->carFrame;
    local_frame.pos = point;
    local_frame.pos += RVec3(0.85f, 0.9f, 2.0f);
    SetRotVec(&local_frame.rot, RVec3(DegToRad(preset.rot.x), DegToRad(preset.rot.y), DegToRad(preset.rot.z)));
    MulRigidMtx(&cr->pose, local_frame, &cr->carFrame);
    f32 fovv = preset.fov;
    cr->fov = DegToRad(fovv);
}

// The TV butt camera (kTvCamButt): the car frame moved and turned by its own offset, rotation vector and fov
// preset, as SetupFixedCameraPose does.
void SetupButtCameraPose(CamRec* cr) {
    CamPreset preset = {{-1.0f, 0.9f, -3.2f}, {5.8f, 63.6f, 1.8f}, 87.75f};
    cr->pose = cr->carFrame;
    ValMatrix local_frame;
    local_frame.pos.Set(preset.off.x, preset.off.y, preset.off.z);
    SetRotVec(&local_frame.rot, RVec3(DegToRad(preset.rot.x), DegToRad(preset.rot.y), DegToRad(preset.rot.z)));
    MulRigidMtx(&cr->pose, local_frame, &cr->carFrame);
    f32 fovv = preset.fov;
    cr->fov = DegToRad(fovv);
}


f32 gOrbitCamGroundY;


// Orbits the camera around its target at `radius`, keeping it above the ground.

void OrbitCameraAroundCar(CamRec* cr, f32 radius, f32 height, f32 speed) {
    cr->orbitAngle = BumpAngle(speed, gPhysicsTime);
    RVec3 pos;
    RVec3 off(radius * (f32)cos(cr->orbitAngle), 0.0f, radius * (f32)sin(cr->orbitAngle));
    AddVec3(&pos, cr->carFrame.pos, off);
    if (!SnapToGroundWithHint(&cr->camGroundHint, &pos)) {
        pos.y = 2.0f + gOrbitCamGroundY;
        RVec3 t(Lerp(pos.x, cr->carFrame.pos.x, 0.5f), Lerp(pos.y, cr->carFrame.pos.y, 0.5f),
                Lerp(pos.z, cr->carFrame.pos.z, 0.5f));
        pos = t;
    } else {
        gOrbitCamGroundY = pos.y;
    }
    pos.y += height;
    AimCamera(pos, cr->carFrame.pos, cr, RVec3(0.0f, 1.0f, 0.0f));
    cr->fov = DegToRad(60.0f);
}


// As SetupFixedCameraPose, but relative to a level frame at the target: forward = the car's forward axis,
// up = world y made perpendicular.
void CalculateCameraPoseFromCarFrame(CamRec* cr) {
    CamPreset preset = {{-28.5f, 9.1f, -9.1f}, {16.3f, 70.4f, -13.4f}, 18.75f};
    cr->pose = cr->carFrame;
    ValMatrix local_frame;
    ValMatrix f;
    f.pos.x = cr->carFrame.pos.x;
    f.pos.y = cr->carFrame.pos.y;
    f.pos.z = cr->carFrame.pos.z;
    f.rot.z.x = cr->carFrame.rot.z.x;
    f.rot.z.y = cr->carFrame.rot.z.y;
    f.rot.z.z = cr->carFrame.rot.z.z;
    f.rot.y.x = 0.0f;
    f.rot.y.y = 1.0f;
    f.rot.y.z = 0.0f;
    PSVECCrossProduct(&f.rot.y, &f.rot.z, &f.rot.x);
    PSVECCrossProduct(&f.rot.z, &f.rot.x, &f.rot.y);
    local_frame.pos.Set(preset.off.x, preset.off.y, preset.off.z);
    SetRotVec(&local_frame.rot, RVec3(DegToRad(preset.rot.x), DegToRad(preset.rot.y), DegToRad(preset.rot.z)));
    MulRigidMtx(&cr->pose, local_frame, &f);
    f32 fovv = preset.fov;
    cr->fov = DegToRad(fovv);
}

// Copies the saved pose and field of view back into the active camera record.
void RestoreSavedCameraPose(CamRec* cr) {
    cr->pose = cr->saved;
    cr->fov = cr->saved_fov;
}

// Unused camera mode 0x21 would copy the live named pose and field of view after checking transition zero.
void UpdateNamedCameraView(CamRec* p) { GetCurrentNamedCamPose(&p->pose, &p->fov); }

// Unused camera mode 0x16 would start the mode 4 chase update from the saved previous mode.
void UpdateChaseCameraFromPreviousMode(CamRec* p) { UpdateChaseCameraUsingPreviousMode(4, p); }
