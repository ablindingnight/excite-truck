// Racer slots: the four per-racer records built at start-up, the crash orbit camera and the
// distance-along-axis helper. Called by: awards, betarace, cammgr, racing.
#include "game/amaster.h"
#include "game/ground.h"
#include "game/cammgr.h"
#include "game/common.h"
#include "game/csreplay.h"
#include "game/racerslot.h"
#include "game/phystask.h"
#include "game/physics.h"
#include "game/moduletag.h"
#include "game/camblend.h"
#include "game/raceopts.h"
#include <revolution/MTX/vec.h>
#include "game/racer_camera_slot.h"
#include "game/camrec.h"
#include "game/carbody.h"
#include "game/springcar.h"
#include "game/idriver.h"
#include "macros.h"
#include <string.h>
#include <math.h>
#include "game/mathutil.h"
#include "game/ease.h"
#include "game/vec3_inl.h"
#include "game/vecmul.h"
// Passed to SetSlowMotionScale.
const f32 kRacerSlotSlowMotionScale = 3;






CameraRacerSlot gCameraRacerSlots[4];

// Returns the dot product of a minus b with the supplied axis, preserving the sign.
f32 DistanceAlongAxis(const ValVec3* a, const ValVec3* b, const ValVec3* axis) {
    ValVec3 d;
    SubtractVec3(&d, *a, *b);
    return PSVECDotProduct(&d, axis);
}

// Rotates the offset by the supplied matrix and adds it to the existing output position.
static inline void AddRotated(ValVec3* o, const Mat3& m, const ValVec3& v) {
    ValVec3 off;
    MulVecM(&off, &v, &m);
    AddVec3(o, *o, off);
}

// Crash orbit camera: while the player car is crashed and still racing, save the camera frame,
// check scenery on both sides, then orbit the car in slow motion. There is no real blend: its weight, 9000 times
// the orbit time, is 1 after the first physics tick, so the view and its 75-degree FOV cut to the orbit.
// Returns 1 while it owns the camera.
int UpdateCrashOrbitCamera(CamRec* cam, int i) {
    CarBody* car = cam->car;
    CameraRacerSlot* s = &gCameraRacerSlots[i];
    int ok = 1;
    if (car->type == 'PCAR') {
        IDriver* ctl = ((SpringCar*)car)->ctl;
        if (ctl->Flags() & 0x20) {
            ok = 0;
        }
    }
    // Bail out when the crash orbit does not apply, restoring normal physics speed if this slot was active.
    if (IsReplayPlaying() || cam->mode == 0x11 || cam->mode == 0x15 || (GetPhysicsRaceOpts()->type & 0x4000) || ok) {
        if (s->active) {
            SetPhysicsSpeedMode(kPhysicsRealTime);
        }
        s->t = 0.0f;
        s->active = 0;
        return 0;
    }
    int n = GetPhysViewCount();
    bool multi = n > 1;
    CarBody* c = cam->car;
    int done = !((f32)__fabs(c->damage) <= FLT_EPSILON) && IsCarRacing(c->index);
    if (!done) {
        s->t = 0.0f;
        if (s->active) {
            s->active = 0;
            if (!multi) {
                cam->reset = 1;
            }
            SetPhysicsSpeedMode(kPhysicsRealTime);
        }
        return 0;
    }
    if (multi) {
        s->active = 1;
        return 0;
    }
    if (IsCrashCameraActive()) {
        s->active = 0;
        SetPhysicsSpeedMode(kPhysicsRealTime);
        return 0;
    }
    // On crash entry, probe both sides for clearance and choose an orbit start angle and spin direction.
    if (!s->active) {
        f32 room[2] = {1000.0f, 1000.0f};
        for (int k = 0; k < 2; k++) {
            RVec3 from = cam->carFrame.pos;
            ValVec3 side;
            side.x = k ? -1.0f : 1.0f;
            side.y = 0.0f;
            side.z = 0.0f;
            ValVec3 dir;
            RVec3 nrm;
            RVec3 to;
            RVec3 hit;
            s32 tri;
            CollVolume* body;
            MulVecM(&dir, &side, &cam->carFrame.rot);
            AddScaledVec3(&from, from, dir, -0.5f);
            AddScaledVec3(&to, from, dir, 5.0f);
            if (CheckRayActivePhobs(&from, &to, &hit, &nrm, &tri, &body, 0)) {
                room[k] = DistanceAlongAxis(&hit, &from, &dir);
            }
        }
        // Lateral velocity picks the initial turn sign, but nearby obstacles let clearance override it
        cam->reset = 1;
        s->active = 1;
        s->frame = cam->lastPose;
        s->fov = cam->lastFov;
        s->yaw = atan2f(s->frame.rot.z.x, s->frame.rot.z.z);
        f32 turn = DegToRad(135.0f);
        turn = PSVECDotProduct(&cam->car->vel, &cam->carFrame.rot.x) > 0.0f ? turn : -turn;
        s->spin = turn;
        if (MinF(room[0], room[1]) < 10.0f) {
            if (room[0] > room[1]) {
                s->spin = -FAbs(s->spin);
            } else {
                s->spin = FAbs(s->spin);
            }
        }
        f32 swing = DegToRad(135.0f);  // 3*pi/4
        if (s->spin > 0.0f) {
            s->yaw += swing;
        } else {
            s->yaw -= swing;
        }
        s->spin *= -0.1f;
        s->target.x = cam->carFrame.pos.x;
        s->target.y = cam->carFrame.pos.y;
        s->target.z = cam->carFrame.pos.z;
        s->pos = s->target;
        s->vel.x = 0.0f;
        s->vel.y = 0.0f;
        s->vel.z = 0.0f;
        s->frameNo = gPhysicsFrame;
    } else {
        cam->reset = 0;
    }
    // Smoothly track the car, orbit behind it above ground height, and ease into the slow-motion camera pose (the
    // ease is over after one physics tick: a cut).
    s->t += kFrameTime * (gPhysicsFrame - s->frameNo);
    if (gPhysicsFrame != s->frameNo) {
        ValVec3 at = cam->carFrame.pos;
        AddScaledVec3(&at, at, cam->carFrame.rot.y, 0.7f);
        ValVec3 d;
        SubtractVec3(&d, at, s->pos);
        s->target = at;
        s->vel = RVec3(Lerp(s->vel.x, d.x, 0.2f), Lerp(s->vel.y, d.y, 0.2f), Lerp(s->vel.z, d.z, 0.2f));
        s->pos.AddScaled(s->vel, 1.0f);
    }
    ValMatrix f;
    f.pos = s->pos;
    f.rot.Identity();
    TurnEuler(&f.rot, RVec3(0.0f, s->yaw + s->t * s->spin, 0.0f));
    TurnEuler(&f.rot, RVec3(DegToRad(15.0f), 0.0f, 0.0f));
    AddRotated(&f.pos, f.rot, RVec3(0.0f, 0.0f, -6.0f));
    ValVec3 g = f.pos;
    if (SnapToGroundKeepHint(cam->car->hint, &g)) {
        g.y += 1.0f;
        f32 up = MaxF(0.0f, g.y - f.pos.y);
        f.pos.y += up;
        TurnEuler(&f.rot, RVec3((f32)atan(up / 6.0f), 0.0f, 0.0f));
    }
    SetSlowMotionScale(kRacerSlotSlowMotionScale);
    SetPhysicsSpeedMode(kPhysicsSlowMotion);
    f32 k = MinF(1.0f, 3000.0f * (3.0f * s->t));
    f32 e = Ease(k);
    InterpolateCameraMatrix(&cam->pose, &s->frame, &f, e);
    cam->fov = s->fov + e * (DegToRad(75.0f) - s->fov);
    cam->mode = 5;
    s->frameNo = gPhysicsFrame;
    return 1;
}

// Reports the view's crash camera flag, which can be set in split screen even when the orbit camera does not run.
int IsCameraRacerSlotActive(int i) { return gCameraRacerSlots[i].active; }
