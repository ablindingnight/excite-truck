// Saved camera view. Of the pose routines here, RestoreSavedCameraPose is the one used in play (mode 0x15).
// 1. During loading in Excite Race, Challenge and Versus, loading.cpp works out the current tips camera from
//    camera3.val's tips_sequence. It saves the pose and field of view for view 0 and requests 0x15 for all views.
//    Tutorial does this on the lesson list too. Once a lesson is done it requests the finish camera (0x20)
//    until more than 4 game seconds after the result was set, then the saved view.
// 2. gameloop.cpp passes the request on next frame. Unless the crash camera takes over, cammgr.cpp calls here
//    to copy that view's saved position, axes and field of view. It zeroes camera velocity and blends the pose
//    for drawing. The saved view can move as the tips sequence plays.
//    Unless physics is frozen, ResetCameraManager saves the current named camera for each view. In Versus,
//    view 1 keeps that pose while the tips sequence updates view 0.
// Race chase (4) and replay chase (4 and 7) are in camfov.cpp, the crash orbit (5) in racerslot.cpp and the
// replay's left, right and up mounts in physcam.cpp. The finish camera can use GetTipsCamera directly (namedcam).
// Unused: the other routines here. No pad sends the debug keys for the cab, mounts or overhead views. The TV
// mode has neither jump points nor pre/post-race overlays to request it. No mode setter picks the other orbits,
// rear view 3, chase from previous mode 0x16 or named view 0x21. See CamMode in cammgr.h.
// Talks to: cammgr, camfov, namedcam, physcam.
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




// Unused: called only by the cab and mounted views. The turn angle is zero even when looking back.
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



// Unused: modes 1 and 2. From the truck frame move 0.8 m up and along z by wheel 1's mount z minus 55 in and
// 0.1 m. For look_back use UpdateCameraFrameFromCar instead.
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

// Unused: mode 1 and the fallback for the unselected ideal-line view. Uses the same mount as mode 2.
void UpdateCarMountedCamera(CamRec* p) { UpdateCameraFrame(p); }


// Unused: mode 3 and the mount's rear view. Turn half a turn about truck y and lift 0.8 m.
void UpdateCameraFrameFromCar(CamRec* cr) {
    cr->pose = cr->carFrame;
    RVec3 euler(0.0f, M_PI, 0.0f);
    TurnEuler(&cr->pose.rot, euler);
    RVec3 local_offset(0.0f, 0.8f, 0.0f);
    ValVec3 world_offset;
    MulVecM(&world_offset, &local_offset, &cr->pose.rot);
    AddVec3(&cr->pose.pos, cr->pose.pos, world_offset);
}

// Unused: mode 10 (initial value replaced before tracking) or 16. Look down from 10.1 or 50 m above the truck,
// respectively, and clear vertical velocity. The first argument is ignored.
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


// Unused: TV views. Aim at look_at with world y up (substitute truck forward x and z for a vertical sightline).
// For positive dist, move along that axis by (distance - dist) * (1 - stiff). Use positive fov as given, else
// match the view spanned by 67.5 degrees at 100 ft, clamping the angle at the new distance to 18.75-112.5 degrees.
// For zoom above 0.1, divide the reference distance by zoom first. Clear velocity.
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


// Unused: the TV mount. Offset in truck axes and smooth the up direction toward the ground normal below the
// truck, giving the ground no weight from 30 degrees off truck up. Mix equally with truck up and rebuild the axes.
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

// Unused: TV zoom and fallback. Aim from the supplied position with a distance-based field of view.
void UpdateTvZoomCamera(CamRec* p) { UpdateCameraOrientation(p, -1.0f, -1.0f, -1.0f, 0.0f); }

// Unused: TV close-up. Pull within 600 ft of the truck, then aim at look_at and move 85% of the way toward
// a distance of 25 m (zoom 6).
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


// Unused: fixed TV views. Apply the rotation vector (axis times angle in radians) and store the field of view.
void UpdateCameraPose(CamRec* cr, const ValVec3& rotation, f32 fov) {
    SetRotVec(&cr->pose.rot, rotation);
    cr->fov = fov;
}


// Unused: aim the TV camera at the truck and move a fraction k of the distance error along the view axis.
void AdjustCameraPosition(CamRec* cr, f32 k, f32 dist) {
    ValVec3 d;
    AimCamera(cr->pose.pos, cr->carFrame.pos, cr, RVec3(0.0f, 1.0f, 0.0f));
    SubtractVec3(&d, cr->carFrame.pos, cr->pose.pos);
    f32 distance_error = PSVECDotProduct(&cr->pose.rot.z, &d) - dist;
    f32 t = distance_error * k;
    cr->pose.pos.AddScaled(cr->pose.rot.z, t);
}

// Unused: fixed TV mount. Apply the preset offset and rotation in truck axes, converting angles from degrees.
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

// Unused: TV wheel mount. Read wheels[1].local before copying the truck frame. Add (0.8, 0.65, -1.75) metres
// in truck axes. The preset supplies rotation and field of view only.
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

// Unused: reverse TV wheel mount. Read wheels[3].local before copying the truck frame. Add (0.85, 0.9, 2.0)
// metres in truck axes. The preset supplies rotation and field of view only.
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

// Unused: the TV butt camera (kTvCamButt). Like SetupFixedCameraPose with its own preset.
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

// Unused: would circle the truck, with a 60-degree field of view, for one of three orbit views or the TV
// camera's circling shot. The game never selects any of these. If the ground could not be found, the camera
// would start 2 m above the last ground height found by any of them (zero until the first success), move
// halfway toward the truck, then rise by the usual amount for that view.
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


// Unused: TV preset relative to truck forward and world up. The cross products remove roll without normalizing.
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

// Mode 0x15: restore this view's saved pose and field of view. The tips camera is saved in view 0 (see top).
void RestoreSavedCameraPose(CamRec* cr) {
    cr->pose = cr->saved;
    cr->fov = cr->saved_fov;
}

// Unused: mode 0x21 would copy the live named pose and field of view after checking transition zero.
void UpdateNamedCameraView(CamRec* p) { GetCurrentNamedCamPose(&p->pose, &p->fov); }

// Unused: mode 0x16 would start the mode 4 chase update from the saved previous mode.
void UpdateChaseCameraFromPreviousMode(CamRec* p) { UpdateChaseCameraUsingPreviousMode(4, p); }
