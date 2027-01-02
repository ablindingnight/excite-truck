// The chase camera follows the truck, shifting sideways with its motion and aiming above it.
// Look-back puts the eye in front. Replay Down also looks back at the truck from in front.
// Replay Left, Right and Up use truck-mounted views instead. A crash orbit can take over from chase.
// A reset or terrain launch restarts the blend. A launch resets the chase position behind the truck.
// The camera keeps above the ground, follows the surrounding ground height and pulls back on a Turbo Jump.
// A race reset, including a restart, clears each view's height and zoom history.
// Speed sets a field of view from 75 to 95 degrees. Both boost targets require throttle above half.
// Timed boost targets 125 degrees and takes priority over the heat system's 110 degrees.
// Changing camera mode sets the angle at once, using boost when eligible even on the grid or in the air.
// In the same camera mode, pausing, waiting for loading or losing all wheel contact holds the angle.
// Otherwise each update moves it 5 percent of the way to the boost angle (off the grid, boosting on throttle)
// or 2 percent of the way to the speed angle (all other cases). Versus pulls the eye back and narrows both targets
// by multiplying the tangent of each half angle by 0.4 while both views are active.
// Talks to: cammgr, camstate, namedcam, physcam, phystask, carbody, deity, ground, replay.
#include "game/camfov.h"
#include "game/world.h"
#include "game/cammgr.h"
#include "game/common.h"
#include "game/deity.h"
#include "game/phystask.h"
#include "game/physics.h"
#include "game/loading.h"
#include "game/ground.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/carbody.h"
#include "game/mathutil.h"
#include "game/units.h"
#include "game/raceopts.h"
#include <revolution/MTX/vec.h>
#include "game/camframe.h"
#include "game/camrect.h"
#include "game/camrec.h"
#include "game/plainvec.h"
#include "game/rvec.h"
#include <string.h>
#include <math.h>
#include "game/clamp01.h"
#include "game/vec3_inl.h"
#include "game/nearzero.h"
// Shared easing for the camera height and zoom terms.
#include "game/ease.h"

extern f32 gCamLiftParams[];

extern CamRect gCamRects[kWorldViewSlots];

// Places the camera at `pos` looking at `target` with `up` as the up hint. The position is always set; the
// rotation is left as it was when the target is too close or straight above or below.
void SetupCameraLookAt(const ValVec3& pos, const ValVec3& target, CamRec* cr, const RVec3& up) {
    cr->pose.pos.x = pos.x;
    cr->pose.pos.y = pos.y;
    cr->pose.pos.z = pos.z;
    RVec3 d;
    SubtractVec3(&d, target, cr->pose.pos);
    if (PSVECDotProduct(&d, &d) < 1.0f) {
        return;
    }
    if (FAbs(d.x) < 0.01f && FAbs(d.z) < 0.01f) {
        return;
    }
    cr->pose.rot.z.x = d.x;
    cr->pose.rot.z.y = d.y;
    cr->pose.rot.z.z = d.z;
    PSVECCrossProduct(&up, &cr->pose.rot.z, &cr->pose.rot.x);
    PSVECCrossProduct(&cr->pose.rot.z, &cr->pose.rot.x, &cr->pose.rot.y);
    Orthonormalize(&cr->pose);
}

// Accepts camera modes 4, 5, 6, 8 and 23 for chase camera transitions.
int IsCameraModeValid(int mode) {
    return mode == 4 || mode == 5 || mode == 6 || mode == 8 || mode == 23;
}

// Extra look-at height for camera mode, added to the car's chase_camera_height; UpdateChaseCameraMode eases it from
// blendFromMode's value to mode's.
f32 GetCamModeTargetHeight(int mode) {
    switch (mode) {
    case 6:
        return 3.7f;
    case 4:
    case 8:
        return 1.9f;
    case 7:
        return 1.0f;
    }
    return 1.9f;
}

// The chase camera uses this offset to place the eye along its viewing direction.
f32 CalculateCameraPitchOffset(int mode, f32 t) {
    // Views use fixed offsets. Unused: the grid camera (mode 23) would change its offset with elapsed zoom time.
    switch (mode) {
    case 4:
    case 8:
    default:
        return -5.5f;
    case 5:
    case 7:
        return -10.0f;
    case 6:
        return -18.0f;
    case 23: {
        f32 pitch_offset = -18.0f + 5.0f * t;
        if (pitch_offset < -5.5f) {
            return pitch_offset;
        }
        return -5.5f;
    }
    }
}

// For split screen, CalculateCameraFieldOfView scales the tangent of the
// half angle by 0.4. A single view keeps the input angle.
f32 ScaleFovForSplitScreen(f32 fov) {
    if (GetPhysViewCount() > 1) {
        f32 half = fov / 2.0f;
        f32 newHalf = (f32)atan(0.4f * (f32)tan(half));
        fov = 2.0f * newHalf;
    }
    return fov;
}
extern f32 gLowSpeedFov;  // fov range by speed
extern f32 gReferenceFov;
extern f32 gBoostFov;  // boost fov
extern f32 gNormalFov;  // normal fov

// The view angle. On a camera mode change it jumps to its target (the grid is not checked); otherwise it holds
// cr->lastFov while paused, waiting for loading or airborne, and else blends toward the speed angle, or, when
// boosting on gas off the grid (race state mode 1), toward the boost angle if IsBoosting(), else the normal angle.
f32 CalculateCameraFieldOfView(const CamRec* cr) {
    f32 fov;
    f32 r = ScaleFovForSplitScreen(!cr->car->IsBoosting() ? gNormalFov : gBoostFov);
    f32 lo = gLowSpeedFov;
    fov = ScaleFovForSplitScreen(Lerp(lo, gReferenceFov, cr->speedFrac));
    CarBody* car = cr->car;
    int boost = (car->IsBoosting() || car->usingBoost) && car->OnGas();
    if (cr->prevMode != cr->mode) {
        r = boost ? r : fov;
    } else if (IsPhysicsPaused() || IsLoadingWaiting() || cr->car->groundedWheels < 1) {
        r = cr->lastFov;
    } else if (boost && GetDeityCar(cr->car->index)->State()->mode != 1) {
        r = Lerp(cr->lastFov, r, 0.05f);
    } else {
        r = Lerp(cr->lastFov, fov, 0.02f);
    }
    return r;
}

// Returns the view angle; scales *scale so that wider views keep the reference framing.
f32 CalculateViewAngleScale(const CamRec* p, f32* scale) {
    f32 ref;
    f32 fov = CalculateCameraFieldOfView(p);
    if (fov > gReferenceFov) {
        ref = cos(gReferenceFov / 4.0f);
        *scale *= (f32)cos(fov / 4.0f) / ref;
    }
    return fov;
}

// Applies the player's event zoom: lowers the eye according to the tracked height,
// then increases its distance from the target as the zoom eases in.

// Ramp clamps the tracked height over the first 20 units.
void ApplyCameraZoomOffsets(s32* cam, f32 lift, ValVec3* pos, ValVec3* target) {
    CamRect* height_tracking = &gCamRects[*cam];
    f32 e = Ease(height_tracking->v[3]);
    f32 k = LerpRange(0.0f, 20.0f, 0.0f, 1.0f, height_tracking->v[1]);
    pos->y = pos->y + lift * (-4.0f * (k * e));
    RVec3 look_dir;
    SubtractVec3(&look_dir, *target, *pos);
    f32 s = -1.0f - 0.5f * Ease(height_tracking->v[3]);
    AddScaledVec3(pos, *target, look_dir, s);
}

int IsCamGroundType(s32 n);

// The ground height at (x, z), raised to any obstacle top found there.
static inline f32 GroundAt(const s16* hint, f32 x, f32 y, f32 z) {
    f32 h = GetGroundHeightKeepHint(hint, x, z);
    RVec3 q;
    q.Set(x, y, z);
    f32 top;
    if (GetGroundHeightAndNormal(&q, &top, 0, 0, IsCamGroundType)) {
        h = MaxF(h, top);
    }
    return h;
}

// Average ground height at the four corners 10 units from this point in x/z.
static inline f32 GroundAvg(const s16* hint, f32 x, f32 y, f32 z) {
    f32 h0 = GroundAt(hint, x + 10.0f, y, z + 10.0f);
    f32 h1 = GroundAt(hint, x - 10.0f, y, z + 10.0f);
    f32 h2 = GroundAt(hint, x - 10.0f, y, z - 10.0f);
    f32 h3 = GroundAt(hint, x + 10.0f, y, z - 10.0f);
    return 0.25f * (h0 + (h1 + (h2 + h3)));
}

// Tracks the ground height and event zoom for each player, eases those values,
// then adjusts the eye and target before applying the event zoom.
void UpdateCameraHeightTracking(CamRec* cr, ValVec3* pos, ValVec3* target) {
    f32 avg;
    f32 v;
    f32 h;
    CarBody* car;
    bool onGround;
    const s16* hint;
    f32 lift;
    f32 zoom;
    f32 k;
    f32 t;
    f32 top;
    f32 rv;
    CamRect* r;
    f32 up;
    f32 down;
    f32 lo;
    f32 hi;
    car = cr->car;
    r = &gCamRects[cr->view_index];
    if (!IsPhysicsPaused()) {
        hint = car->hint;
        onGround = car->groundedWheels > 0;
        const ValVec3 c = car->mtx.pos;
        avg = GroundAvg(hint, c.x, c.y, c.z);
        if (onGround) {
            r->v[0] = avg - c.y;
            r->v[2] = 0.0f;
        } else {
            r->v[2] += kFrameTime;
        }
        h = r->v[0] + (c.y - avg);
        rv = r->v[2];
        t = Ramp(rv, 0.0f, 1.0f);
        // Move the tracked height toward h at a limited rate. The rise limit falls over the first second in the
        // air. The fall limit is higher on the ground than in the air.
        up = kFrameTime * Lerp(400.0f, 20.0f, t);
        if (onGround) {
            down = 400.0f * kFrameTime;
        } else {
            down = 20.0f * kFrameTime;
        }
        if (h < r->v[1]) {
            lo = r->v[1] - down;
            h = MaxF(h, lo);
            r->v[1] = h;
        } else {
            hi = r->v[1] + up;
            h = MinF(h, hi);
            r->v[1] = h;
        }
        zoom = GetCamZoomTimer(car->index) > 0.0f;
        if (zoom) {
            v = 2.5f * kFrameTime + r->v[3];
            r->v[3] = MinF(v, 1.0f);
        } else {
            v = r->v[3] - 0.5f * kFrameTime;
            r->v[3] = MaxF(v, 0.0f);
        }
    }
    lift = MaxF(0.0f, r->v[1]);
    f32 span = 0.2f;  // Unused local.
    top = MaxF(gCamLiftParams[3], 0.1f + gCamLiftParams[2]);
    k = LerpRange(gCamLiftParams[2], top, 0.0f, 1.0f, lift);
    pos->y = pos->y + gCamLiftParams[0] * k;
    target->y = target->y + gCamLiftParams[1] * k;
    ApplyCameraZoomOffsets(&cr->view_index, MinF(1.0f, 5.0f * k), pos, target);
}

// Only collision surfaces numbered 8 or lower can raise a chase camera sample above the hinted ground.
int IsCamGroundType(s32 n) { return n <= 8; }

// Extra eye distance by mode (farther when there is more than one view).
static inline f32 BackOffset(int mode, int splitScreen) {
    switch (mode) {
    case 8:
        return splitScreen ? 6.0f : 1.75f;
    default:
        return splitScreen ? 4.0f : 0.0f;
    }
}

// Unused height helper. Neither mode 9 nor the alternate mode 4 lift is selected in US races.
static inline f32 CarHeight(CarBody* car) { return car->chase_camera_height; }
// Chase target and eye heights use the car's fixed scale of one. The mode 9 distance adjustments are unused.
static inline f32 CarScale(CarBody* car) { return car->scale; }
// Places a follow camera (mode, previous mode): restarts the mode blend on a reset or terrain launch (snapping the
// trailing frame behind the car on the launch, on carReset or when prev is not a valid mode), blends the target height
// and eye distance between the modes, side-steps the eye as the car moves sideways, keeps it above ground and aims it.
void UpdateChaseCameraMode(int mode, int prev, CamRec* c) {
    int splitScreen = GetPhysViewCount() > 1;
    f32 off = BackOffset(mode, splitScreen);
    int seven = mode == kCamDown;
    f32 carDistance = c->car->chase_camera_dist;
    f32 dist = carDistance + off;
    f32 lift = c->car->chase_camera_height;
    int air = c->car->terrain_launch_time > 0.0f;
    // Reset blend state and snap the trailing camera position on mode reset or terrain launch.
    if (c->reset || air) {
        c->blendTime = 0.0f;
        if (!IsCameraModeValid(prev) && mode != 23) {
            c->blendFromMode = 4;
            c->zoomTime = 0.0f;
        } else {
            c->blendFromMode = prev;
        }
        if ((c->blendFromMode != 23 && mode != 23) || c->carReset) {
            c->zoomTime = 0.0f;
        }
        if (!IsCameraModeValid(prev) || c->carReset || air) {
            c->trailPose = c->carFrame;
            AddScaledVec3(&c->trailPose.pos, c->trailPose.pos, c->carFrame.rot.z, -20.0f);
            if (!seven) {
                c->trailPose.pos.y += 10.0f;
            } else {
                c->trailPose.pos.y = c->trailPose.pos.y - 10.0f;
            }
            c->zoomTime = 0.0f;
        }
    }
    // Mode 23 skips the mode blend but still advances its zoom clock while unpaused
    f32 t = 1.6f * c->blendTime;
    t = Clamp(t, 0.0f, 1.0f);
    f32 ease = Ease(t);
    if (mode == 23) {
        if (!IsPhysicsPaused()) {
            c->zoomTime += kFrameTime;
        }
        ease = 1.0f;
    }
    RVec3 tgt;
    RVec3 d;
    tgt.x = c->carFrame.pos.x;
    tgt.y = c->carFrame.pos.y;
    tgt.z = c->carFrame.pos.z;
    c->fov = CalculateViewAngleScale(c, &dist);
    tgt.y = tgt.y + CarScale(c->car) *
                        (lift + Lerp(GetCamModeTargetHeight(c->blendFromMode), GetCamModeTargetHeight(mode), ease));
    c->pose = c->trailPose;
    SetupCameraLookAt(c->pose.pos, tgt, c, RVec3(0.0f, 1.0f, 0.0f));
    // Swing the camera laterally toward the car's velocity direction before applying speed-based pullback.
    d.Set(0.0f, 0.0f, 0.0f);
    int still = 0;
    if (PSVECDotProduct(&c->vel, &c->vel) < 1.0f) {
        still = 1;
        d.x = c->vel.x;
        d.y = c->vel.y;
        d.z = c->vel.z;
    } else {
        f32 inv = 1.0f / PSVECMag(&c->vel);
        ScaleVector(&d, c->vel, inv);
    }
    if (!IsPhysicsPaused()) {
        if (still || PSVECDotProduct(&d, &c->pose.rot.z) >= 0.0f) {
            f32 k = -9.0f * kFrameTime * PSVECDotProduct(&d, &c->pose.rot.x);
            AddScaledVec3(&c->pose.pos, c->pose.pos, c->pose.rot.x, k);
        } else {
            f32 k = -9.0f * kFrameTime *
                    (PSVECDotProduct(&d, &c->pose.rot.x) > 0.0f ? 1.0f : -1.0f);
            AddScaledVec3(&c->pose.pos, c->pose.pos, c->pose.rot.x, k);
        }
    }
    SetupCameraLookAt(c->pose.pos, tgt, c, RVec3(0.0f, 1.0f, 0.0f));
    f32 k;
    f32 speed_fraction = c->speedFrac;
    switch (mode) {
    case 8:
        k = 1.0f - 0.25f * speed_fraction;
        break;
    default:
        k = 1.0f - 0.35f * speed_fraction;
        break;
    }
    f32 y;
    f32 scale = c->car->scale;
    f32 pitch = Lerp(CalculateCameraPitchOffset(c->blendFromMode, c->zoomTime),
                     CalculateCameraPitchOffset(mode, c->zoomTime), ease);
    f32 back = pitch * (k * scale) - dist;
    AddScaledVec3(&c->pose.pos, tgt, c->pose.rot.z, back);
    c->trailPose = c->pose;
    c->pose.pos.y = c->pose.pos.y - 0.1f;
    // Mirror the camera in front of the car during look-back, then snap above ground and smooth eye lift.
    if (seven || c->car->look_back) {
        ScaleVector(&c->pose.pos, c->carFrame.pos, 2.0f);
        SubtractVec3(&c->pose.pos, c->pose.pos, c->trailPose.pos);
        f32 h = 5.0f;
        switch (mode) {
        case 4:
            h = 4.3f;
            break;
        case 5:
            break;
        case 6:
            h = 8.0f;
            break;
        }
        c->pose.pos.y = c->pose.pos.y + (h + 2.0f * lift) * CarScale(c->car);
        c->pose.pos.y = c->pose.pos.y > (1.0f + c->carFrame.pos.y) ? c->pose.pos.y : (1.0f + c->carFrame.pos.y);
        SetupCameraLookAt(c->pose.pos, tgt, c, RVec3(0.0f, 1.0f, 0.0f));
    }
    // Ease eye lift toward 30 feet on a ground miss and toward zero on a hit
    f32 gap;
    if (seven) {
        gap = 2.2f;
    } else {
        gap = 0.5f;
    }
    c->f190 = gPhysicsTime;
    y = c->pose.pos.y;
    if (!SnapToGroundKeepHint(c->car->hint, &c->pose.pos)) {
        c->pose.pos.y = y;
        c->eyeLift = Ft(30.0f) - 0.97f * (Ft(30.0f) - c->eyeLift);
    } else {
        c->pose.pos.y = c->pose.pos.y + gap;
        if (c->pose.pos.y < y) {
            c->pose.pos.y = y;
        }
        c->eyeLift *= 0.97f;
    }
    f32 bumpv = c->eyeLift;
    c->eyeLift = Clamp(bumpv, 0.0f, Ft(30.0f));
    c->pose.pos.y = c->pose.pos.y + c->eyeLift;
    UpdateCameraHeightTracking(c, &c->pose.pos, &tgt);
    SetupCameraLookAt(c->pose.pos, tgt, c, RVec3(0.0f, 1.0f, 0.0f));
    if (!IsPhysicsPaused()) {
        f32 b2 = kFrameTime + c->blendTime;
        c->blendTime = MinF(b2, 100.0f);
    }
}

// Blends t with its square using a as the weight of the squared term, without clamping.
f32 EaseQuadratic(f32 t, f32 a) {
    return (1.0f - a) * t + a * Sq(t);
}

// Sets the chase camera's position, aim and field of view. The replay's Down view puts the camera
// in front of the truck. Unused: looking back in a race would also put it in front, but no button does that.
// A second way to follow the truck in normal chase would need more than four views or a TV race.
// The game has at most two views and no TV race.
void UpdatePhysicsChaseCamera(int mode, int prev, CamRec* c) {
    int tv = (GetPhysicsRaceOpts()->type >> 17) & 1;
    if ((GetPhysViewCount() <= 4 && !tv) || mode != 4) {
        UpdateChaseCameraMode(mode, prev, c);
    } else {
        f32 k = c->speedFrac;
        switch (mode) {
        case 8:
            k = 1.0f - 0.25f * k;
            break;
        default:
            k = 1.0f - 0.35f * k;
            break;
        }
        f32 radius = c->car->chase_camera_dist;
        f32 dist = 7.0f + radius * k;
        f32 lift = CarHeight(c->car) + 2.7f;
        c->fov = CalculateViewAngleScale(c, &dist);
        ValVec3 target = c->carFrame.pos;
        target.y += 1.5f;
        if (prev != mode && prev <= 11) {
            DebugPrint("physcam: %d != %d (tv = %d)", prev, mode, 11);
            c->trailPose = c->carFrame;
            AddScaledVec3(&c->trailPose.pos, c->trailPose.pos, c->carFrame.rot.z, -10.0f);
        }
        f32 along = PSVECDotProduct(&c->carFrame.rot.z, &c->carVel);
        // The original computes a travel direction here and never uses it (its compares survive).
        f32 dir = 0.0f;
        if (along > Mph(8.0f) || along < -Mph(12.0f)) {
            dir = along > 0.0f ? 1.0f : -1.0f;
        }
        f32 on = c->car->GetGear() < 0 ? -1.0f : 1.0f;
        if (c->car->look_back) {
            on *= -1.0f;
        }
        c->view_direction_state = Lerp(c->view_direction_state, on, 0.1f);
        ValVec3* forward;
        int reverse = c->view_direction_state < 0.0f;
        int back = PSVECDotProduct(&c->trailPose.rot.z, &c->carVel) < 0.0f;
        if (PSVECDotProduct(&c->trailPose.rot.z, &c->carFrame.rot.z) < 0.0f) {
            back = !back;
        }
        ValVec3 d;
        if (!back) {
            SubtractVec3(&d, target, c->trailPose.pos);
        } else {
            SubtractVec3(&d, target, c->trailPose.pos);
            f32 m = 2.0f * PSVECDotProduct(&d, &c->trailPose.rot.z);
            ValVec3 q;
            AddScaledVec3(&q, c->trailPose.pos, c->trailPose.rot.z, m);
            SubtractVec3(&d, q, target);
        }
        f32 len = PSVECMag(&d);
        len = MaxF(len, 0.1f);
        f32 inv = 1.0f / len;
        ScaleVector(&c->trailPose.rot.z, d, inv);
        f32 t = Ramp(PSVECMag(&c->carVel), Mph(3.0f), Mph(63.0f));
        f32 s = EaseQuadratic(t, -0.5f);
        s = Lerp(s, c->headingEase, 0.9f);
        c->headingEase = s;
        ValVec3 f = c->carFrame.rot.z;
        if (reverse) {
            ScaleVector(&f, f, -1.0f);
        }
        f.y *= 0.2f;
        f32 m = PSVECMag(&f);
        m = MaxF(0.05f, m);
        f32 inv2 = 1.0f / m;
        ScaleVector(&f, f, inv2);
        if (PSVECDotProduct(&f, &c->trailPose.rot.z) > -0.95f) {
            f32 w = Lerp(s, 1.0f, 0.7f);
            c->trailPose.rot.z = RVec3(Lerp(f.x, c->trailPose.rot.z.x, w), Lerp(f.y, c->trailPose.rot.z.y, w),
                                       Lerp(f.z, c->trailPose.rot.z.z, w));
        } else {
            RVec3 side(c->trailPose.rot.z.z, c->trailPose.rot.z.y, -c->trailPose.rot.z.x);
            f32 kk = 0.1f * (PSVECDotProduct(&side, &f) > 0.0f ? 1.0f : -1.0f);
            AddScaledVec3(&c->trailPose.rot.z, c->trailPose.rot.z, side, kk);
        }
        forward = &c->trailPose.rot.z;
        f32 n = PSVECMag(forward);
        n = MaxF(0.05f, n);
        f32 inv3 = 1.0f / n;
        ScaleVector(forward, *forward, inv3);
        AddScaledVec3(&c->trailPose.pos, target, *forward, -13.0f);
        ValVec3 fw = c->trailPose.rot.z;
        f32 out = -dist;
        c->pose.pos.x = c->carFrame.pos.x + fw.x * out;
        c->pose.pos.y = c->carFrame.pos.y + fw.y * out;
        c->pose.pos.y += lift;
        f32 viewZ = c->carFrame.pos.z + fw.z * out;
        c->pose.pos.z = viewZ;
        ValVec3 eye = c->pose.pos;
        if (SnapToGroundKeepHint(c->car->hint, &eye)) {
            f32 g = 0.5f + eye.y;
            eye.y = MaxF(c->pose.pos.y, g);
        } else {
            eye = c->pose.pos;
        }
        SetupCameraLookAt(eye, target, c, RVec3(0.0f, 1.0f, 0.0f));
    }
}

// Sets gCamLiftParams to 8.0f, 0.0f, 0.0f and 80.0f.
void ResetCameraHeightParameters(void) {
    gCamLiftParams[0] = 8.0f;
    gCamLiftParams[1] = 0.0f;
    gCamLiftParams[2] = 0.0f;
    gCamLiftParams[3] = 80.0f;
}

// Zeroes every viewport's height-tracking values in gCamRects (ResetCameraManager calls it).
void ResetCameraHeightTracking(void) {
    f32 z = 0.0f;
    f32* q = (f32*)gCamRects;
    for (int i = 0; i < kWorldViewSlots; i++) {
        q[0] = z;
        q[1] = z;
        q[3] = z;
        q[2] = z;
        q += 4;
    }
}

// Uses the caller's source mode for the chase blend so cycling views can supply the preceding view type.
void UpdateChaseCameraForMode(int to, int from, CamRec* cam) { UpdatePhysicsChaseCamera(to, from, cam); }

// Uses the camera's saved previous mode for the chase transition when the caller supplies only a destination.
void UpdateChaseCameraUsingPreviousMode(int to, CamRec* cam) { UpdateChaseCameraForMode(to, cam->prevMode, cam); }

// The return camera offsets by -5.5 along car Z if the next mode is invalid or the car has no active shapes.
f32 GetCameraPitchOffset(int mode, f32 t) { return CalculateCameraPitchOffset(mode, t); }

// Chase camera: keeps a trailing frame behind the car's frame, eases the view direction toward the
// car's heading, places the eye behind the target above the ground and aims it.
void UpdateChaseCameraView(CamRec* c) {
    f32 on;
    f32 s;
    f32 lift;
    int splitScreen = GetPhysViewCount() > 1;
    f32 dist = AddScaledF(splitScreen ? 8.0f : 4.0f, 1.0f - Mul(0.35f, c->speedFrac), c->car->chase_camera_dist);
    lift = CarHeight(c->car) + 2.1f;
    if (c->prevMode != 9) {
        c->trailPose = c->carFrame;
        AddScaledVec3(&c->trailPose.pos, c->trailPose.pos, c->carFrame.rot.z, -10.0f);
    }
    on = c->car->look_back ? 1.0f : 0.0f;
    c->fov = CalculateViewAngleScale(c, &dist);
    ValVec3 target = c->carFrame.pos;
    target.y += (splitScreen ? 2.5f : 2.0f) * CarScale(c->car);
    // Flip the trailing direction on a look-back change and ease it on steady frames.
    if (FAbs(on - c->view_direction_state) <= FLT_EPSILON) {
        f32 forwardSpeed = c->car->forwardSpeed;
        int reversing = forwardSpeed < -0.1f;
        int lookingBack = !NearZero(on);
        ValVec3 d;
        SubtractVec3(&d, target, c->trailPose.pos);
        f32 len = PSVECMag(&d);
        len = MaxF(len, 0.1f);
        f32 inv = 1.0f / len;
        ScaleVector(&c->trailPose.rot.z, d, inv);
        f32 t = Ramp(PSVECMag(&c->carVel), Mph(3.0f), Mph(63.0f));
        f32 k;
        if ((lookingBack && !reversing) || (reversing && !lookingBack)) {
            k = t;
            k *= 0.1f;
        } else {
            k = EaseQuadratic(t, -0.5f);
        }
        s = Lerp(k, c->headingEase, 0.9f);
        c->headingEase = s;
        ValVec3 f = c->carFrame.rot.z;
        if (lookingBack) {
            ScaleVector(&f, f, -1.0f);
        }
        f.y *= 0.2f;
        f32 m = PSVECMag(&f);
        m = MaxF(0.05f, m);
        f32 inv2 = 1.0f / m;
        ScaleVector(&f, f, inv2);
        f32 w = Lerp(s, 1.0f, 0.7f);
        c->trailPose.rot.z = RVec3(Lerp(f.x, c->trailPose.rot.z.x, w), Lerp(f.y, c->trailPose.rot.z.y, w),
                                   Lerp(f.z, c->trailPose.rot.z.z, w));
    } else {
        ScaleVector(&c->trailPose.rot.z, c->trailPose.rot.z, -1.0f);
    }
    // Offset the trail from the raised target and the eye from the car itself.
    f32 back = -13.0f * CarScale(c->car);
    AddScaledVec3(&c->trailPose.pos, target, c->trailPose.rot.z, back);
    f32 out = -dist * CarScale(c->car);
    AddScaledVec3(&c->pose.pos, c->carFrame.pos, c->trailPose.rot.z, out);
    c->pose.pos.y = c->pose.pos.y + lift * c->car->scale;
    ValVec3 eye = c->pose.pos;
    if (SnapToGroundKeepHint(c->car->hint, &eye)) {
        f32 g = (0.5f + eye.y) * CarScale(c->car);
        eye.y = MaxF(c->pose.pos.y, g);
    } else {
        eye = c->pose.pos;
    }
    UpdateCameraHeightTracking(c, &eye, &target);
    SetupCameraLookAt(eye, target, c, RVec3(0.0f, 1.0f, 0.0f));
    c->view_direction_state = on;
}

// The four view angles are set by the static initialiser (not constant data): 75, 95, 125 and 110 degrees.
f32 gLowSpeedFov = DegToRad(75.0f);
f32 gReferenceFov = DegToRad(95.0f);  // reference field of view
f32 gBoostFov = DegToRad(125.0f);
f32 gNormalFov = DegToRad(110.0f);
f32 gCamLiftParams[4];  // lift terms
CamRect gCamRects[kWorldViewSlots];
