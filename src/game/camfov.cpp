// Camera field of view (0x8026E870-0x80270AE8): per-mode FOV and distance tables, the widescreen
// FOV correction and the camera blend helpers ("physcam: %d != %d (tv = %d)"). Names are guesses
// apart from the strings.
#include "game/common.h"
#include "game/phystask.h"
#include "game/physics.h"
#include "game/loading.h"
#include "game/ground.h"
#include "game/log.h"
#include "game/tadds.h"
#include "game/tscale.h"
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



extern f32 gCamLiftParams[];

extern CamRect gCamRects[4];

extern "C" {


// Places the camera at `pos` looking at `target` with `up` as the up hint; nothing changes the frame
// when the target is too close or straight above/below.
void SetupCameraLookAt(const CVec3& pos, const CVec3& target, CamRec* cr, const RVec3& up) {
    cr->pose.origin.x = pos.x;
    cr->pose.origin.y = pos.y;
    cr->pose.origin.z = pos.z;
    CsVec d;
    d.x = target.x - cr->pose.origin.x;
    d.y = target.y - cr->pose.origin.y;
    d.z = target.z - cr->pose.origin.z;
    if (PSVECDotProduct(&d, &d) < 1.0f) {
        return;
    }
    if (AbsF(d.x) < 0.01f && AbsF(d.z) < 0.01f) {
        return;
    }
    cr->pose.basis.z.x = d.x;
    cr->pose.basis.z.y = d.y;
    cr->pose.basis.z.z = d.z;
    PSVECCrossProduct(&up, &cr->pose.basis.z, &cr->pose.basis.x);
    PSVECCrossProduct(&cr->pose.basis.z, &cr->pose.basis.x, &cr->pose.basis.y);
    Orthonormalize(&cr->pose);
}

// Mode set as a bit mask over modes 4..23 (the original tests a mask, not a switch).
#define CAM_MODE_BIT(m) (1 << ((m) - 4))

int IsCameraModeValid(int mode) {
    int r = 0;
    u32 i = mode - 4;
    if (i <= 19 && ((1 << i) & (CAM_MODE_BIT(4) | CAM_MODE_BIT(5) | CAM_MODE_BIT(6) | CAM_MODE_BIT(8) | CAM_MODE_BIT(23)))) {
        r = 1;
    }
    return r;
}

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

// Camera pitch offset by mode. Draft: the original compiles to a jump table over 4..23.
f32 CalculateCameraPitchOffset(int mode, f32 t) {
    // The target's jump table covers modes 4-23, so mode 4 and at least one more mode in 8-22 had their own
    // labels on the default value (MWCC builds a table from six labels on); which one besides 4 is unknown.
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

f32 ScaleFovForSplitScreen(f32 fov) {
    if (GetPhysViewCount() > 1) {
        f32 half = fov / 2.0f;
        f32 newHalf = (f32)atan(0.4f * (f32)tan(half));
        fov = 2.0f * newHalf;
    }
    return fov;
}

// The AI driver of a car (aicar.cpp); slot 0x10 returns its current behaviour.
class CamDriver {
public:
    virtual void v08(void);
    virtual void v0C(int a);
    virtual u8* v10(void);
};

}  // extern "C"
extern "C" {
CamDriver* GetDeityCar(int id);
extern f32 gLowSpeedFov;  // fov range by speed
extern f32 gReferenceFov;
extern f32 gBoostFov;  // boost fov
extern f32 gNormalFov;  // normal fov

static inline int Boosting(CarBody* car) { return car->boostTime > 0.001f; }
// Mul: a product whose constant arrives as an inline parameter (a literal written in a multiply is always the
// first operand; retail has the variable first at these sites). AddScaledF: o = a + d * s; retail loads the scale once.
static inline int Above(f32 v, f32 k) { return v > k; }

// The view angle for the camera: blended from the last one (0x194) toward the speed-based angle, or
// toward the boost angle while boosting (not while an AI driver is in mode 1).
f32 CalculateCameraFieldOfView(const CamRec* cr) {
    f32 fov;
    f32 r = ScaleFovForSplitScreen(!Boosting(cr->car) ? gNormalFov : gBoostFov);
    f32 lo = gLowSpeedFov;
    fov = ScaleFovForSplitScreen(Lerp(lo, gReferenceFov, cr->speedFrac));
    CarBody* car = cr->car;
    int boost = 0;
    int on = Boosting(car) || car->usingBoost;
    if (on && Above(car->throttleInput, 0.5f)) {
        boost = 1;
    }
    if (cr->prevMode != cr->mode) {
        r = boost ? r : fov;
    } else if (IsPhysicsPaused() || IsLoadingActive() || cr->car->airborne < 1) {
        r = cr->lastFov;
    } else if (boost && *(s32*)(GetDeityCar(cr->car->index)->v10() + 0x24) != 1) {
        r = cr->lastFov + 0.05f * (r - cr->lastFov);
    } else {
        r = cr->lastFov + 0.02f * (fov - cr->lastFov);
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


// Shared easing for the camera height and zoom terms.
#include "game/ease.h"

// Applies the player's event zoom: lowers the eye according to the tracked height,
// then increases its distance from the target as the zoom eases in.

// Unit01: v mapped from lo..hi and clamped to 0..1 (retail keeps the subtraction of a zero lo).
void ApplyCameraZoomOffsets(s32* cam, f32 lift, f32* pos, f32* target) {
    CamRect* height_tracking = gCamRects;  // the base stays in r3 and the scaled index is added to it (retail); &lbl[*cam] swaps the two
    height_tracking += *cam;
    f32 e = Ease(height_tracking->v[3]);
    f32 t = Ramp(height_tracking->v[1], 0.0f, 20.0f);
    f32 k = Lerp(0.0f, 1.0f, t);
    pos[1] = pos[1] + lift * (-4.0f * (k * e));
    CsVec look_dir;
    look_dir.x = target[0] - pos[0];
    look_dir.y = target[1] - pos[1];
    look_dir.z = target[2] - pos[2];
    f32 s = -1.0f - 0.5f * Ease(height_tracking->v[3]);
    pos[0] = target[0] + look_dir.x * s;
    pos[1] = target[1] + look_dir.y * s;
    pos[2] = target[2] + look_dir.z * s;
}

int GetGroundHeightAndNormal(const f32* pos, f32* h, f32* outN, s32* outTri, int (*filter)(s32));
f32 GetCamZoomTimer(int i);
int IsCamGroundType(s32 n);

// The ground height at (x, z), raised to any obstacle top found there.
/* Helper name unproven */
static inline f32 GroundAt(const s16* hint, f32 x, f32 y, f32 z) {
    f32 h = GetGroundHeightKeepHint(hint, x, z);
    CsVec q;
    q.Set(x, y, z);
    f32 top;
    if (GetGroundHeightAndNormal(&q.x, &top, 0, 0, IsCamGroundType)) {
        h = h > top ? h : top;
    }
    return h;
}

/* Helper name unproven: the ground height averaged over four corners around a point that arrives BY VALUE. The caller
   passes the components of its const local: x (offset 0 of an unreferenced local) is pasted by the inliner as a
   converted read, which is generated before the 10.0 constant in the two sums; y and z get parameter objects.
   This replaces the (f32)c.x casts and the y/z locals (FACTS 2026-11-17 12:06). */
static inline f32 GroundAvg(const s16* hint, f32 x, f32 y, f32 z) {
    f32 h0 = GroundAt(hint, x + 10.0f, y, z + 10.0f);
    f32 h1 = GroundAt(hint, x - 10.0f, y, z + 10.0f);
    f32 h2 = GroundAt(hint, x - 10.0f, y, z - 10.0f);
    f32 h3 = GroundAt(hint, x + 10.0f, y, z - 10.0f);
    return 0.25f * (h0 + (h1 + (h2 + h3)));
}

/* Helper name unproven */
static inline void EaseGroundHeight(f32 t, bool onGround, f32 h, CamRect* r) {
    f32 lo;
    f32 hi;
    f32 up;
    f32 down;
    up = 0.016683351f * Lerp(400.0f, 20.0f, t);
    down = onGround ? 400.0f * 0.016683351f : 20.0f * 0.016683351f;
    if (h < r->v[1]) {
        lo = r->v[1] - down;
        h = h > lo ? h : lo;
        r->v[1] = h;
    } else {
        hi = r->v[1] + up;
        h = h < hi ? h : hi;
        r->v[1] = h;
    }
}

// Tracks the ground height and event zoom for each player, eases those values,
// then adjusts the eye and target before applying the event zoom.
void UpdateCameraHeightTracking(CamRec* cr, f32* pos, f32* target) {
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
    car = cr->car;
    r = &gCamRects[cr->view_index];
    if (!IsPhysicsPaused()) {
        hint = car->hint;
        onGround = car->airborne > 0;
        const CVec3 c = car->mtx.pos;
        avg = GroundAvg(hint, c.x, c.y, c.z);
        if (onGround) {
            r->v[0] = avg - c.y;
            r->v[2] = 0.0f;
        } else {
            r->v[2] += 0.016683351f;
        }
        h = r->v[0] + (c.y - avg);
        rv = r->v[2];
        t = Ramp(rv, 0.0f, 1.0f);
        EaseGroundHeight(t, onGround, h, r);
        zoom = GetCamZoomTimer(car->index) > 0.0f;
        if (zoom) {
            v = 2.5f * 0.016683351f + r->v[3];
            r->v[3] = v < 1.0f ? v : 1.0f;
        } else {
            v = r->v[3] - 0.5f * 0.016683351f;
            r->v[3] = v > 0.0f ? v : 0.0f;
        }
    }
    lift = MaxF(0.0f, r->v[1]);
    f32 span = 0.2f;  /* Unused local, unproven: retail creates 0.2 in the pool here with no code that reads it. */
    top = MaxF(gCamLiftParams[3], 0.1f + gCamLiftParams[2]);
    k = LerpRange(gCamLiftParams[2], top, 0.0f, 1.0f, lift);
    pos[1] = pos[1] + gCamLiftParams[0] * k;
    target[1] = target[1] + gCamLiftParams[1] * k;
    ApplyCameraZoomOffsets(&cr->view_index, MinF(1.0f, 5.0f * k), pos, target);
}

int IsCamGroundType(s32 n) { return n <= 8; }

extern f32 __float_epsilon[];  // FLT_EPSILON
int SnapToGroundKeepHint(const s16* hint, f32* pos);

extern f32 gPhysicsTime;        // race time

// Extra eye distance by mode (wider on a wide screen).
static inline f32 BackOffset(int mode, int wide) {
    switch (mode) {
    case 8:
        return wide ? 6.0f : 1.75f;
    default:
        return wide ? 4.0f : 0.0f;
    }
}

// Places a follow camera (mode, previous mode): resets the trailing frame on a mode change or in the air,
// blends the target height and the eye distance between the two modes, side-steps the eye when the car
// moves sideways, keeps it above the ground and aims it.
static inline f32 CarHeight(CarBody* car) { return car->chase_camera_height; }  /* Helper name unproven */
static inline f32 CarScale(CarBody* car) { return car->scale; }  /* Helper name unproven */
void UpdateChaseCameraMode(int mode, int prev, CamRec* c) {
    int wide = GetPhysViewCount() > 1;
    f32 off = BackOffset(mode, wide);
    int seven = mode == 7;
    f32 carDistance = c->car->chase_camera_dist;
    f32 dist = carDistance + off;
    f32 lift = c->car->chase_camera_height;
    int air = c->car->f2688 > 0.0f;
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
            TAddS(&c->trailPose.origin, &c->trailPose.origin, &c->carFrame.basis.z, -20.0f);
            if (!seven) {
                c->trailPose.origin.y += 10.0f;
            } else {
                c->trailPose.origin.y = c->trailPose.origin.y - 10.0f;
            }
            c->zoomTime = 0.0f;
        }
    }
    f32 t = 1.6f * c->blendTime;
    t = 1.0f < t ? 1.0f : t;
    t = t > 0.0f ? t : 0.0f;
    f32 ease = Ease(t);
    if (mode == 23) {
        if (!IsPhysicsPaused()) {
            c->zoomTime += 0.016683351f;
        }
        ease = 1.0f;
    }
    CsVec tgt;
    CsVec d;
    tgt.x = c->carFrame.origin.x;
    tgt.y = c->carFrame.origin.y;
    tgt.z = c->carFrame.origin.z;
    c->fov = CalculateViewAngleScale(c, &dist);
    f32 target_height = GetCamModeTargetHeight(mode);
    f32 previous_height = GetCamModeTargetHeight(c->blendFromMode);
    tgt.y = tgt.y + CarScale(c->car) * (lift + Lerp(previous_height, target_height, ease));
    c->pose = c->trailPose;
    SetupCameraLookAt(c->pose.origin, tgt, c, RVec3(0.0f, 1.0f, 0.0f));
    d.Set(0.0f, 0.0f, 0.0f);
    int still = 0;
    if (PSVECDotProduct(&c->vel, &c->vel) < 1.0f) {
        still = 1;
        d.x = c->vel.x;
        d.y = c->vel.y;
        d.z = c->vel.z;
    } else {
        f32 inv = 1.0f / PSVECMag(&c->vel);
        d.x = c->vel.x * inv;
        d.y = c->vel.y * inv;
        d.z = c->vel.z * inv;
    }
    if (!IsPhysicsPaused()) {
        if (still || PSVECDotProduct(&d, &c->pose.basis.z) >= 0.0f) {
            f32 k = -9.0f * 0.016683351f * PSVECDotProduct(&d, &c->pose.basis.x);
            c->pose.origin.x = c->pose.origin.x + c->pose.basis.x.x * k;
            c->pose.origin.y = c->pose.origin.y + c->pose.basis.x.y * k;
            c->pose.origin.z = c->pose.origin.z + c->pose.basis.x.z * k;
        } else {
            f32 k = -9.0f * 0.016683351f *
                    (PSVECDotProduct(&d, &c->pose.basis.x) > 0.0f ? 1.0f : -1.0f);
            c->pose.origin.x = c->pose.origin.x + c->pose.basis.x.x * k;
            c->pose.origin.y = c->pose.origin.y + c->pose.basis.x.y * k;
            c->pose.origin.z = c->pose.origin.z + c->pose.basis.x.z * k;
        }
    }
    SetupCameraLookAt(c->pose.origin, tgt, c, RVec3(0.0f, 1.0f, 0.0f));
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
    f32 target_pitch = CalculateCameraPitchOffset(mode, c->zoomTime);
    f32 previous_pitch = CalculateCameraPitchOffset(c->blendFromMode, c->zoomTime);
    f32 pitch = Lerp(previous_pitch, target_pitch, ease);
    f32 back = pitch * (k * scale) - dist;
    c->pose.origin.x = tgt.x + c->pose.basis.z.x * back;
    c->pose.origin.y = tgt.y + c->pose.basis.z.y * back;
    c->pose.origin.z = tgt.z + c->pose.basis.z.z * back;
    c->trailPose = c->pose;
    c->pose.origin.y = c->pose.origin.y - 0.1f;
    if (seven || c->car->look_back) {
        TScale(&c->pose.origin, &c->carFrame.origin, 2.0f);
        c->pose.origin.x = c->pose.origin.x - c->trailPose.origin.x;
        c->pose.origin.y = c->pose.origin.y - c->trailPose.origin.y;
        c->pose.origin.z = c->pose.origin.z - c->trailPose.origin.z;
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
        c->pose.origin.y = c->pose.origin.y + (h + 2.0f * lift) * CarScale(c->car);
        c->pose.origin.y = c->pose.origin.y > (1.0f + c->carFrame.origin.y) ? c->pose.origin.y : (1.0f + c->carFrame.origin.y);
        SetupCameraLookAt(c->pose.origin, tgt, c, RVec3(0.0f, 1.0f, 0.0f));
    }
    f32 gap;
    if (seven) {
        gap = 2.2f;
    } else {
        gap = 0.5f;
    }
    c->f190 = gPhysicsTime;
    y = c->pose.origin.y;
    if (!SnapToGroundKeepHint(c->car->hint, &c->pose.origin.x)) {
        c->pose.origin.y = y;
        c->eyeLift = Ft(30.0f) - 0.97f * (Ft(30.0f) - c->eyeLift);
    } else {
        c->pose.origin.y = c->pose.origin.y + gap;
        if (c->pose.origin.y < y) {
            c->pose.origin.y = y;
        }
        c->eyeLift *= 0.97f;
    }
    f32 bumpv = c->eyeLift;
    f32 v = Ft(30.0f) < bumpv ? Ft(30.0f) : bumpv;
    v = v > 0.0f ? v : 0.0f;
    c->eyeLift = v;
    c->pose.origin.y = c->pose.origin.y + c->eyeLift;
    UpdateCameraHeightTracking(c, &c->pose.origin.x, &tgt.x);
    SetupCameraLookAt(c->pose.origin, tgt, c, RVec3(0.0f, 1.0f, 0.0f));
    if (!IsPhysicsPaused()) {
        f32 b2 = 0.016683351f + c->blendTime;
        c->blendTime = b2 < 100.0f ? b2 : 100.0f;
    }
}

f32 EaseQuadratic(f32 t, f32 a) {
    return (1.0f - a) * t + a * Sq(t);
}

s32 GetCarGear(CarBody* body);

// Updates the chase camera, including its pose and field of view. Mode 4 has a separate
// trailing-frame path when the view count exceeds four or the TV flag is set.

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
        CVec3 target = c->carFrame.origin;
        target.y += 1.5f;
        if (prev != mode && prev <= 11) {
            DebugPrint("physcam: %d != %d (tv = %d)", prev, mode, 11);
            c->trailPose = c->carFrame;
            TAddS(&c->trailPose.origin, &c->trailPose.origin, &c->carFrame.basis.z, -10.0f);
        }
        f32 along = PSVECDotProduct(&c->carFrame.basis.z, &c->carVel);
        // The original computes a travel direction here and never uses it (its compares survive).
        f32 dir = 0.0f;
        if (along > Mph(8.0f) || along < -Mph(12.0f)) {
            dir = along > 0.0f ? 1.0f : -1.0f;
        }
        f32 on = GetCarGear(c->car) < 0 ? -1.0f : 1.0f;
        if (c->car->look_back) {
            on *= -1.0f;
        }
        c->f19C = c->f19C + 0.1f * (on - c->f19C);
        CVec3* forward;
        int reverse = c->f19C < 0.0f;
        int back = PSVECDotProduct(&c->trailPose.basis.z, &c->carVel) < 0.0f;
        if (PSVECDotProduct(&c->trailPose.basis.z, &c->carFrame.basis.z) < 0.0f) {
            back = !back;
        }
        CVec3 d;
        if (!back) {
            d.x = target.x - c->trailPose.origin.x;
            d.y = target.y - c->trailPose.origin.y;
            d.z = target.z - c->trailPose.origin.z;
        } else {
            d.x = target.x - c->trailPose.origin.x;
            d.y = target.y - c->trailPose.origin.y;
            d.z = target.z - c->trailPose.origin.z;
            f32 m = 2.0f * PSVECDotProduct(&d, &c->trailPose.basis.z);
            CVec3 q;
            q.x = c->trailPose.origin.x + c->trailPose.basis.z.x * m;
            q.y = c->trailPose.origin.y + c->trailPose.basis.z.y * m;
            q.z = c->trailPose.origin.z + c->trailPose.basis.z.z * m;
            d.x = q.x - target.x;
            d.y = q.y - target.y;
            d.z = q.z - target.z;
        }
        f32 len = PSVECMag(&d);
        len = len > 0.1f ? len : 0.1f;
        f32 inv = 1.0f / len;
        c->trailPose.basis.z.x = d.x * inv;
        c->trailPose.basis.z.y = d.y * inv;
        c->trailPose.basis.z.z = d.z * inv;
        f32 t = Ramp(PSVECMag(&c->carVel), Mph(3.0f), Mph(63.0f));
        f32 s = EaseQuadratic(t, -0.5f);
        s = s + 0.9f * (c->headingEase - s);
        c->headingEase = s;
        CVec3 f = c->carFrame.basis.z;
        if (reverse) {
            f.x *= -1.0f;
            f.y *= -1.0f;
            f.z *= -1.0f;
        }
        f.y *= 0.2f;
        f32 m = PSVECMag(&f);
        m = 0.05f > m ? 0.05f : m;
        f32 inv2 = 1.0f / m;
        f.x *= inv2;
        f.y *= inv2;
        f.z *= inv2;
        if (PSVECDotProduct(&f, &c->trailPose.basis.z) > -0.95f) {
            f32 w = s + 0.7f * (1.0f - s);
            c->trailPose.basis.z = RVec3(Lerp(f.x, c->trailPose.basis.z.x, w), Lerp(f.y, c->trailPose.basis.z.y, w), Lerp(f.z, c->trailPose.basis.z.z, w));
        } else {
            RVec3 side(c->trailPose.basis.z.z, c->trailPose.basis.z.y, -c->trailPose.basis.z.x);
            f32 kk = 0.1f * (PSVECDotProduct(&side, &f) > 0.0f ? 1.0f : -1.0f);
            c->trailPose.basis.z.x = c->trailPose.basis.z.x + side.x * kk;
            c->trailPose.basis.z.y = c->trailPose.basis.z.y + side.y * kk;
            c->trailPose.basis.z.z = c->trailPose.basis.z.z + side.z * kk;
        }
        forward = &c->trailPose.basis.z;
        f32 n = PSVECMag((const Vec*)&forward->x);
        n = 0.05f > n ? 0.05f : n;
        f32 inv3 = 1.0f / n;
        forward->x = forward->x * inv3;
        forward->y = forward->y * inv3;
        forward->z = forward->z * inv3;
        TAddS(&c->trailPose.origin, &target, forward, -13.0f);
        CVec3 fw = c->trailPose.basis.z;
        f32 out = -dist;
        c->pose.origin.x = c->carFrame.origin.x + fw.x * out;
        c->pose.origin.y = c->carFrame.origin.y + fw.y * out;
        c->pose.origin.y += lift;
        f32 viewZ = c->carFrame.origin.z + fw.z * out;
        c->pose.origin.z = viewZ;
        CVec3 eye = c->pose.origin;
        if (SnapToGroundKeepHint(c->car->hint, &eye.x)) {
            f32 g = 0.5f + eye.y;
            eye.y = c->pose.origin.y > g ? c->pose.origin.y : g;
        } else {
            eye = c->pose.origin;
        }
        SetupCameraLookAt(eye, target, c, RVec3(0.0f, 1.0f, 0.0f));
    }
}

void ResetCameraHeightParameters(void) {
    gCamLiftParams[0] = 8.0f;
    gCamLiftParams[1] = 0.0f;
    gCamLiftParams[2] = 0.0f;
    gCamLiftParams[3] = 80.0f;
}

void ResetCameraHeightTracking(void) {
    f32 z = 0.0f;
    f32* q = (f32*)gCamRects;
    for (int i = 0; i < 4; i++) {
        q[0] = z;
        q[1] = z;
        q[3] = z;
        q[2] = z;
        q += 4;
    }
}

void UpdateChaseCameraForMode(int to, int from, CamRec* cam) { UpdatePhysicsChaseCamera(to, from, cam); }

void UpdateChaseCameraUsingPreviousMode(int to, CamRec* cam) { UpdateChaseCameraForMode(to, cam->prevMode, cam); }

f32 GetCameraPitchOffset(int mode, f32 t) { return CalculateCameraPitchOffset(mode, t); }

// Chase camera: keeps a trailing frame behind the car's frame, eases the view direction toward the
// car's heading, places the eye behind the target above the ground and aims it.
void UpdateChaseCameraView(CamRec* c) {
    f32 on;
    f32 s;
    f32 lift;
    int wide = GetPhysViewCount() > 1;
    f32 dist = AddScaledF(wide ? 8.0f : 4.0f, 1.0f - Mul(0.35f, c->speedFrac), c->car->chase_camera_dist);
    lift = CarHeight(c->car) + 2.1f;
    if (c->prevMode != 9) {
        c->trailPose = c->carFrame;
        TAddS(&c->trailPose.origin, &c->trailPose.origin, &c->carFrame.basis.z, -10.0f);
    }
    on = c->car->look_back ? 1.0f : 0.0f;
    c->fov = CalculateViewAngleScale(c, &dist);
    CVec3 target = c->carFrame.origin;
    target.y += (wide ? 2.5f : 2.0f) * CarScale(c->car);
    if ((f32)__fabs(on - c->f19C) <= __float_epsilon[0]) {
        f32 altitude = c->car->forwardSpeed;
        int below = altitude < -0.1f;
        int moving = !((f32)__fabs(on) <= __float_epsilon[0]);
        CVec3 d;
        d.x = target.x - c->trailPose.origin.x;
        d.y = target.y - c->trailPose.origin.y;
        d.z = target.z - c->trailPose.origin.z;
        f32 len = PSVECMag(&d);
        len = len > 0.1f ? len : 0.1f;
        f32 inv = 1.0f / len;
        c->trailPose.basis.z.x = d.x * inv;
        c->trailPose.basis.z.y = d.y * inv;
        c->trailPose.basis.z.z = d.z * inv;
        f32 t = Ramp(PSVECMag(&c->carVel), Mph(3.0f), Mph(63.0f));
        f32 k;
        if ((moving && !below) || (below && !moving)) {
            k = t;
            k *= 0.1f;
        } else {
            k = EaseQuadratic(t, -0.5f);
        }
        s = k + 0.9f * (c->headingEase - k);
        c->headingEase = s;
        CVec3 f = c->carFrame.basis.z;
        if (moving) {
            f.x *= -1.0f;
            f.y *= -1.0f;
            f.z *= -1.0f;
        }
        f.y *= 0.2f;
        f32 m = PSVECMag(&f);
        m = 0.05f > m ? 0.05f : m;
        f32 inv2 = 1.0f / m;
        f.x *= inv2;
        f.y *= inv2;
        f.z *= inv2;
        f32 w = s + 0.7f * (1.0f - s);
        c->trailPose.basis.z = RVec3(Lerp(f.x, c->trailPose.basis.z.x, w), Lerp(f.y, c->trailPose.basis.z.y, w), Lerp(f.z, c->trailPose.basis.z.z, w));
    } else {
        c->trailPose.basis.z.x *= -1.0f;
        c->trailPose.basis.z.y *= -1.0f;
        c->trailPose.basis.z.z *= -1.0f;
    }
    f32 back = -13.0f * CarScale(c->car);
    c->trailPose.origin.x = target.x + c->trailPose.basis.z.x * back;
    c->trailPose.origin.y = target.y + c->trailPose.basis.z.y * back;
    c->trailPose.origin.z = target.z + c->trailPose.basis.z.z * back;
    f32 out = -dist * CarScale(c->car);
    c->pose.origin.x = c->carFrame.origin.x + c->trailPose.basis.z.x * out;
    c->pose.origin.y = c->carFrame.origin.y + c->trailPose.basis.z.y * out;
    c->pose.origin.z = c->carFrame.origin.z + c->trailPose.basis.z.z * out;
    c->pose.origin.y = c->pose.origin.y + lift * c->car->scale;
    CVec3 eye = c->pose.origin;
    if (SnapToGroundKeepHint(c->car->hint, &eye.x)) {
        f32 g = (0.5f + eye.y) * CarScale(c->car);
        eye.y = c->pose.origin.y > g ? c->pose.origin.y : g;
    } else {
        eye = c->pose.origin;
    }
    UpdateCameraHeightTracking(c, &eye.x, &target.x);
    SetupCameraLookAt(eye, target, c, RVec3(0.0f, 1.0f, 0.0f));
    c->f19C = on;
}

}  // extern "C"


// The four view angles are set by the static initialiser in retail (not constant data): 75, 95, 125 and 110 degrees.
f32 gLowSpeedFov = DegToRad(75.0f);
f32 gReferenceFov = DegToRad(95.0f);  // reference field of view
f32 gBoostFov = DegToRad(125.0f);
f32 gNormalFov = DegToRad(110.0f);
f32 gCamLiftParams[4];  // lift terms
CamRect gCamRects[4];
