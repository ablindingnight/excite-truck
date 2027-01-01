// The US game runs the debug camera controls but never shows the blimp view.
// 1. Each physics tick, even on pause, check player 1's controller. Skip this during a screenshot.
//    A connected Wii Remote steers a stored debug camera: tilt turns it and the directional pad
//    moves it. With A held, up and down change its field of view instead.
//    None of this steers the normal race camera.
// 2. The button for switching control schemes is unmapped. The keyboard supplies no replacement
//    input. Unused: keyboard movement and the fly controls with ground following and edge panning.
// 3. The replay saves and restores the blimp setting but offers no blimp controls. A developer's
//    replay tool (see replay.cpp) would select the view with F2 to F6, which the Wii Remote cannot send.
// Unused: the blimp view could move freely, aim at the target truck, follow it from behind, look
// from another truck toward it or put the camera in the target truck's own frame.
// Talks to: phystask, joy, rjoy, keybd, replay and cammgr.
// Originally imported from github.com/orangedude27/excite-truck (CC0), now typed C++.
#include "game/vidsetup.h"
#include "game/valmatrix_mul.h"
#include "types.h"
#include "game/blimpcam.h"

#include "game/common.h"
#include "game/camframe.h"
#include "game/camrec.h"
#include "game/carbody.h"
#include "game/vecmul.h"
#include "game/league.h"
#include "game/cammgr.h"
#include "game/keybd.h"
#include "game/joy.h"
#include "game/eventq.h"
#include "game/kernel.h"
#include "game/ground.h"
#include "game/gx.h"
#include "game/log.h"
#include "game/moduletag.h"
#include <revolution/MTX/vec.h>
#include "game/math_types.h"
#include "game/mathutil.h"
#include "game/camblend.h"
#include <math.h>
#include "game/clamp01.h"
#include "game/quat.h"
#include "game/vec3_inl.h"

// The unit's module tag, registered by its static initializer.

extern CamGate gFlyCamGate;

// Dead zone 0.2. Positive input is (f - 0.2) / 0.8 and negative input (f + 0.2) / 1.2, so full stick gives +1 one
// way and about -0.67 the other.
f32 ApplyFlyPadDeadzone(f32 f) {
    if (f > 0.0f) {
        return MaxF(0.0f, (f - 0.2f) / 0.8f);
    }
    return MinF(0.0f, (0.2f + f) / 1.2f);
}


extern u32 gFreeCamLastTime;        // the free camera's last update time (ms)
extern f32 gFreeCamYaw;        // its yaw
extern f32 gFreeCamPitch;        // its pitch

// Moves a frame by a vector in its own axes.
static __inline void CamMove(ValMatrix* f, const ValVec3* local) {
    ValVec3 world_move;
    const Mat3* rot = &f->rot;
    MulVecM(&world_move, local, rot);
    f->pos.x = f->pos.x + world_move.x;
    f->pos.y = f->pos.y + world_move.y;
    f->pos.z = f->pos.z + world_move.z;
}

// Unused: the fly controls would turn and move the camera, then pan near a screen edge if allowed.
// The pan preserves the height above ground measured after movement.
void UpdateFlyCam(void) {
    JoyStatus pad;
    s32 mouse_x;
    s32 mouse_y;
    s32 buttons;
    bool allowEdgePan;
    f32 turn;
    f32 dt;
    f32 speed;
    f32 h;
    CamGate gate;

    GetMouseState(&mouse_x, &mouse_y, &buttons);
    gate = gFlyCamGate;
    allowEdgePan = !gate || gate(mouse_x, mouse_y);
    dt = MinF((f32)(s32)(GetMilliseconds() - gFreeCamLastTime) / 1000.0f, 1.0f / 30.0f);
    gFreeCamLastTime = GetMilliseconds();
    ValVec3 right = gFreeCamPose.rot.x;
    right.y = 0.0f;
    ValVec3 fwd = gFreeCamPose.rot.z;
    fwd.y = 0.0f;
    if (ReadJoyStatus(&pad, 0)) {
        turn = M_PI;
        // As in UpdateDebugCamera, with no boost key here: the boost stays 1.
        f32 t = Ramp(pad.ax7, -1.0f, 1.0f);
        t = Lerp(1.0f, 6.0f, t);
        f32 boost = 1.0f;
        speed = boost * (100.0f * t);
        gFreeCamYaw += turn * (dt * ApplyFlyPadDeadzone(pad.x));
        if (gFreeCamYaw > (2.0f * M_PI)) {
            gFreeCamYaw -= 2.0f * M_PI;
        } else if (gFreeCamYaw < (-2.0f * M_PI)) {
            gFreeCamYaw += 2.0f * M_PI;
        }
        gFreeCamPitch =
            Clamp(gFreeCamPitch + turn * (dt * ApplyFlyPadDeadzone(pad.y)), -DegToRad(60.0f), DegToRad(60.0f));
        RVec3 local_move(speed * (dt * ApplyFlyPadDeadzone(pad.ax3)), 0.0f,
                         speed * (dt * -ApplyFlyPadDeadzone(pad.ax2)));
        CamMove(&gFreeCamPose, &local_move);
    }
    f32 rate = 100.0f;
    f32 side = 0.0f;
    f32 vert = 0.0f;
    if (IsKeyDown(0x1E)) {
        vert = 1.0f;
    } else if (IsKeyDown(0x2C)) {
        vert = -1.0f;
    }
    RVec3 in2(dt * (side * rate), 0.0f, dt * (vert * rate));
    CamMove(&gFreeCamPose, &in2);
    h = gFreeCamPose.pos.y - GetGroundHeightNoHint(gFreeCamPose.pos.x, gFreeCamPose.pos.z);
    if (allowEdgePan) {
        f32 t = Clamp(InvLerp(20.0f, 500.0f, h), 0.0f, 1.0f);
        f32 px = 0.0f;
        f32 py = 0.0f;
        f32 pan = 50.0f * Lerp(1.0f, 20.0f, t);
        if (mouse_x < 0x50) {
            px = -1.0f + (f32)mouse_x / 80.0f;
        } else if (mouse_x > gScreenWidth - 0x50) {
            px = (f32)(mouse_x - (gScreenWidth - 0x50)) / 80.0f;
        }
        if (mouse_y < 0x3C) {
            py = -1.0f + (f32)mouse_y / 60.0f;
        } else if (mouse_y > gScreenHeight - 0x3C) {
            py = (f32)(mouse_y - (gScreenHeight - 0x3C)) / 60.0f;
        }
        gFreeCamPose.pos.x += right.x * (dt * (px * pan));
        gFreeCamPose.pos.y += right.y * (dt * (px * pan));
        gFreeCamPose.pos.z += right.z * (dt * (px * pan));
        gFreeCamPose.pos.x += fwd.x * (dt * (-py * pan));
        gFreeCamPose.pos.y += fwd.y * (dt * (-py * pan));
        gFreeCamPose.pos.z += fwd.z * (dt * (-py * pan));
    }
    gFreeCamPose.pos.y += h - (gFreeCamPose.pos.y - GetGroundHeightNoHint(gFreeCamPose.pos.x, gFreeCamPose.pos.z));
    gFreeCamPose.rot.Identity();
    ValVec3 yawE;
    yawE.Set(0.0f, gFreeCamYaw, 0.0f);
    TurnEuler(&gFreeCamPose.rot, yawE);
    ValVec3 pitchE;
    pitchE.Set(-gFreeCamPitch, 0.0f, 0.0f);
    TurnEuler(&gFreeCamPose.rot, pitchE);
}

// The view from another truck and the view in the target's frame keep a separate pose on camera reset.
// Entering this pair from another blimp setting starts with an identity pose.
BOOL IsIndependentBlimpCameraMode(s32 x) {
    switch (x) {
        case 3:
        case 4:
            return TRUE;
        default:
            return FALSE;
    }
}


// The blimp camera: a fixed offset behind and above the car it follows. Its axes and offset are laid out as a
// pose (the stick modes fly it like one).
typedef struct BlimpCam {
    // Unused car-relative pose. Mode 2 would move it with the pad, but the replay controls never select that mode.
    ValMatrix pose;  // offset 0x0
    // Unused in US play. Mode 2 would blend rotation by 5% for the same car unless flag 4 bypassed smoothing.
    Quat rot;        // offset 0x30
    // Unused in US play. Mode 2 would move halfway toward the same car unless flag 4 bypassed smoothing.
    ValVec3 pos;      // offset 0x40
    // Unused in US play. Mode 2 with flag 1 would keep the camera at least one unit above ground.
    s16 hint;        // offset 0x4C
    // Unused in US play. Mode 2 would snap to a new target before smoothing later updates. Mode 3 also records the ID.
    s32 car;         // offset 0x50
    u8 pad54[4];
} BlimpCam;

s32 gBlimpCamMode;
u32 gBlimpCamFlags;
CamGate gFlyCamGate;
s32 gDebugCamControlMode;
s32 gBlimpSourceCar;  // the car blimp mode 3 looks from (-1: none)
f32 gFreeCamYaw;
f32 gFreeCamPitch;
u32 gFreeCamLastTime;
u8 gDebugCamModeButtonHeld;

BlimpCam gBlimpCamState;
// The applied frame and the keyboard camera's motion are three separate objects.
ValMatrix gBlimpCamFrame;

// Scales the camera vector in place by the supplied factor.
static __inline void CamScl(ValVec3* v, f32 k) {
    ScaleVector(v, *v, k);
}
// Returns true only when all three camera vector components equal zero exactly.
static __inline int CamIsZero(const ValVec3* v) {
    return 0.0f == v->x && 0.0f == v->y && 0.0f == v->z;
}


// The orbit camera's two keyboard axes from the d-pad bits. Forward/back (z) tests its plus
// key first, strafe (x) its minus key first. Strafe is returned, forward/back goes out through z.
static inline f32 OrbitKeys(JoyStatus& pad, f32 speed, f32& z) {
    f32 x = 0.0f;
    z = 0.0f;
    if (pad.dir & 1) {
        z = speed;
    } else if (pad.dir & 4) {
        z = -speed;
    }
    if (pad.dir & 8) {
        x = -speed;
    } else if (pad.dir & 2) {
        x = speed;
    }
    return x;
}


/* A row of four rates */
struct Rate4 {
    // Unused keyboard rates for (shift << 1) | ctrl. Control mode 0 changes to 1 before the only lookup.
    f32 v[4];
};

static const Rate4 mr0 = {{1.0f, 0.1f, 10.0f, 0.01f}};
static const Rate4 tr0 = {{0.05f, 0.0125f, 0.15f, 0.0025f}};

// A level move vector, x and z with no height.
static __inline void SetFlat(ValVec3* v, f32 x, f32 z) {
    f32 y = 0.0f;
    v->Set(x, y, z);
}
// Each physics tick except during a screenshot, read the controller and update the stored debug pose.
// A connected Wii Remote turns and moves it with tilt and the pad. No button switches to fly controls.
void UpdateDebugCamera(int player) {
    JoyStatus pad;
    JoyStatus keys;
    ValMatrix tgt;
    ValVec3 move;
    ValVec3 spin;
    Rate4 moveRate;
    Rate4 turnRate;
    ValVec3 up;
    Quat q;
    Quat smoothed_rot;
    // Read controller/keyboard input, cycle camera control mode, and handle fly-cam.
    if (IsTakingScreenshot()) {
        return;
    }
    if (ReadJoyStatus(&pad, player ? GetPlayerController(0) : 0)) {
        s32 button_index = GetJoyButtonMap()[10];
        if (button_index >= 0) {
            u8 down = pad.buttons[button_index];
            if (down && !gDebugCamModeButtonHeld) {
                gDebugCamControlMode = (gDebugCamControlMode + 1) % 3;
            }
            gDebugCamModeButtonHeld = down;
        }
    }
    if (ReadKeyState(&keys)) {
        pad = keys;
    }
    if (gDebugCamControlMode == 0) {
        gDebugCamControlMode = (gDebugCamControlMode + 1) % 3;
    }
    if (gDebugCamControlMode == 2) {
        UpdateFlyCam();
        return;
    }
    // Keyboard free-camera: damped translation, Euler rotation, and FOV keys. Never runs: a control mode of 0 is
    // moved to 1 above.
    if (gDebugCamControlMode == 0) {
        f32 dt;
        int shift;
        int ctrl;
        f32 speed;
        f32 turn;
        move.x = 0.0f;
        move.y = 0.0f;
        move.z = 0.0f;
        spin.x = 0.0f;
        spin.y = 0.0f;
        spin.z = 0.0f;
        static RVec3 velocity(0.0f, 0.0f, 0.0f);
        static RVec3 lastSpin(0.0f, 0.0f, 0.0f);
        static s32 gKeyCamLastTime;  // the keyboard camera's last update time (ms)
        dt = MinF((f32)(GetMilliseconds() - gKeyCamLastTime) / 1000.0f, 1.0f / 30.0f);
        gKeyCamLastTime = GetMilliseconds();
        CamScl(&velocity, 0.7f);
        CamScl(&lastSpin, 0.7f);
        shift = IsKeyDown(0xFD);
        ctrl = IsKeyDown(0xFE) || IsKeyDown(0x3A);
        moveRate = mr0;
        turnRate = tr0;
        f32 frames = dt / (1.0f / 30.0f);
        speed = frames * moveRate.v[(shift << 1) | ctrl];
        turn = frames * turnRate.v[(shift << 1) | ctrl];
        if (IsKeyDown(0x1E)) {
            move.z = speed;
        } else if (IsKeyDown(0x2C)) {
            move.z = -speed;
        }
        if (IsKeyDown(0x51)) {
            move.x = speed;
        } else if (IsKeyDown(0x4F)) {
            move.x = -speed;
        }
        if (IsKeyDown(0x53)) {
            move.y = speed / 2.0f;
        } else if (IsKeyDown(0x52)) {
            move.y = -speed / 2.0f;
        }
        if (IsKeyDown(0x4D)) {
            if (IsKeyDown(0x4F)) {
                spin.y = turn / 2.0f;
            } else {
                spin.y = turn;
            }
        } else if (IsKeyDown(0x4B)) {
            if (IsKeyDown(0x51)) {
                spin.y = -turn / 2.0f;
            } else {
                spin.y = -turn;
            }
        }
        if (IsKeyDown(0x48)) {
            spin.x = turn / 2.0f;
        } else if (IsKeyDown(0x50)) {
            spin.x = -turn / 2.0f;
        }
        if (IsKeyDown(0x47)) {
            spin.z = turn;
        } else if (IsKeyDown(0x49)) {
            spin.z = -turn;
        }
        f32 step = DegToRad(0.25f);
        f32 lo = DegToRad(15.0f);
        f32 hi = DegToRad(140.0f);
        if (IsKeyDown(0x37)) {
            gCameraFov += step;
        } else if (IsKeyDown(0xB5)) {
            gCameraFov -= step;
        }
        gCameraFov = Clamp(gCameraFov, lo, hi);
        // Keyboard motion carried into the free camera pose
        if (!CamIsZero(&spin)) {
            lastSpin = spin;
        }
        if (!CamIsZero(&move)) {
            velocity = move;
        }
        CamMove(&gFreeCamPose, &velocity);
        TurnEuler(&gFreeCamPose.rot, lastSpin);
    } else if (pad.info.b & 0x10) {
        // Orbit: the left stick turns about the vertical and tilts, the d-pad moves.
        const f32 yawUnit = 30.0f * (M_PI / 180.0f);
        ValVec3 yawE;
        ValVec3 pitchE;
        ValVec3 v;
        static u32 gOrbitCamLastTime;  // the orbit camera's last update time (ms)
        static f32 gOrbitCamYaw;
        static f32 gOrbitCamPitch;
        u32 now = GetMilliseconds();
        u32 last = gOrbitCamLastTime;
        f32 dt;
        const f32 minStep = 0.1f;  // at least 0.1 s per update
        f32 speed;
        f32 lo;
        f32 yawRate;
        f32 fovRate;
        f32 hi;
        f32 yaw;
        f32 s;
        f32 target;
        f32 x;
        f32 z;
        gOrbitCamLastTime = now;
        dt = MaxF(0.001f * (f32)(now - last), minStep);
        yawRate = dt;
        yawRate *= yawUnit;
        speed = 4.0f * (0.25f * (10.0f * dt));
        fovRate = dt * DegToRad(2.0f);
        lo = DegToRad(15.0f);
        hi = DegToRad(140.0f);
        if (pad.buttons[4]) {
            speed = 0.0f;
            f32 dir = 0.0f;
            if (pad.dir & 1) {
                dir = -1.0f;
            }
            if (pad.dir & 4) {
                dir = 1.0f;
            }
            gCameraFov = Clamp(gCameraFov + dir * fovRate, lo, hi);
        } else if (pad.buttons[5]) {
            speed *= 0.2f;
        } else if (pad.buttons[2]) {
            speed *= 5.0f;
        }
        // Orbit yaw and smoothed pitch
        yaw = gOrbitCamYaw;
        if (pad.x > 0.0f) {
            s = Clamp(1.2f * pad.x - 0.2f, 0.0f, 1.0f);
        } else {
            s = Clamp(0.2f + 1.2f * pad.x, -1.0f, 0.0f);
        }
        yaw += yawRate * s;
        target = pad.y * DegToRad(60.0f);
        gOrbitCamPitch = target + 0.95f * (gOrbitCamPitch - target);
        gFreeCamPose.rot.Identity();
        yawE.Set(0.0f, yaw, 0.0f);
        TurnEuler(&gFreeCamPose.rot, yawE);
        pitchE.Set(-gOrbitCamPitch, 0.0f, 0.0f);
        TurnEuler(&gFreeCamPose.rot, pitchE);
        x = OrbitKeys(pad, speed, z);
        SetFlat(&v, x, z);
        CamMove(&gFreeCamPose, &v);
        gOrbitCamYaw = yaw;
    } else {
        // Stick flight of the current camera; the trigger and a button boost it.
        static u32 gPadCamLastTime;  // the pad camera's last update time (ms)
        u32 now = GetMilliseconds();
        u32 last = gPadCamLastTime;
        f32 dt;
        f32 fovRate;
        f32 turn;
        f32 speed;
        f32 lo;
        f32 hi;
        f32 t;
        f32 boost;
        f32 roll;
        f32 lift;
        gPadCamLastTime = now;
        dt = MaxF(0.001f * (f32)(now - last), 0.1f);  // at least 0.1 s per update
        turn = dt * DegToRad(30.0f);
        speed = 0.25f * (10.0f * dt);
        fovRate = dt * DegToRad(2.0f);
        lo = DegToRad(15.0f);
        hi = DegToRad(140.0f);
        t = Ramp(pad.ax7, -1.0f, 1.0f);
        t = Lerp(1.0f, 6.0f, t);
        boost = 1.0f;
        if (pad.buttons[6]) {
            boost = 4.0f;
        }
        speed *= boost * t;
        roll = 0.0f;
        if (pad.dir & 8) {
            roll = speed;
        } else if (pad.dir & 2) {
            roll = (-1.0f * speed);
        }
        lift = 0.0f;
        if (pad.dir & 1) {
            lift = speed;
        }
        if (pad.dir & 4) {
            lift = (-1.0f * speed);
        }
        // Adjust FOV when holding button 5; otherwise apply movement for the blimp mode.
        if (pad.buttons[5]) {
            gCameraFov = Clamp(gCameraFov + pad.y * fovRate, lo, hi);
        } else {
            switch (gBlimpCamMode) {
            case 0:
            case 4:
                {
                    ValVec3 e;
                    ValVec3 v;
                    e.Set(turn * -ApplyFlyPadDeadzone(pad.y), turn * ApplyFlyPadDeadzone(pad.x), roll * turn);
                    TurnEuler(&gFreeCamPose.rot, e);
                    v.Set(pad.ax3 * speed, 0.1f * (lift * speed), -pad.ax2 * speed);
                    CamMove(&gFreeCamPose, &v);
                }
                break;
            case 1: {
                ValVec3 v;
                ValVec3 v2;
                v.Set(0.0f, speed * -ApplyFlyPadDeadzone(pad.y), 0.0f);
                CamMove(&gFreeCamPose, &v);
                v2.Set(pad.ax3 * speed, 0.1f * (lift * speed), -pad.ax2 * speed);
                CamMove(&gFreeCamPose, &v2);
                break;
            }
            case 3: {
                ValMatrix* f = &gBlimpCamFrame;
                f32 s = speed * ApplyFlyPadDeadzone(pad.ax3);
                gFreeCamPose.pos.AddScaled(f->rot.x, s);
                gFreeCamPose.pos.x += f->rot.y.x * (0.1f * (lift * speed));
                gFreeCamPose.pos.y += f->rot.y.y * (0.1f * (lift * speed));
                gFreeCamPose.pos.z += f->rot.y.z * (0.1f * (lift * speed));
                s = speed * -ApplyFlyPadDeadzone(pad.ax2);
                gFreeCamPose.pos.AddScaled(f->rot.z, s);
                break;
            }
            case 2:
                {
                    ValVec3 e;
                    ValVec3 v;
                    e.Set(turn * -ApplyFlyPadDeadzone(pad.y), turn * ApplyFlyPadDeadzone(pad.x), roll * turn);
                    TurnEuler(&gBlimpCamState.pose.rot, e);
                    v.Set(pad.ax3 * speed, 0.1f * (lift * speed), -pad.ax2 * speed);
                    CamMove(&gBlimpCamState.pose, &v);
                }
                break;
            default:
                GamePanic("blimpcam: invalid mode %d", gBlimpCamMode);
                break;
            }
        }
    }
    // Mode 1: aim the camera directly at the target race car.
    if (gBlimpCamMode == 1 && player) {
        CarBody* car = GetRaceCarRec(GetCameraTarget(0));
        if (!car) {
            return;
        }
        SubtractVec3(&gFreeCamPose.rot.z, car->mtx.pos, gFreeCamPose.pos);
        up.Set(0.0f, 1.0f, 0.0f);
        if (Sq(gFreeCamPose.rot.z.x) + Sq(gFreeCamPose.rot.z.z) > 0.01f) {
            ValMatrix* const frame = &gFreeCamPose;
            PSVECCrossProduct(&up, &frame->rot.z, &frame->rot.x);
            PSVECCrossProduct(&frame->rot.z, &frame->rot.x, &frame->rot.y);
            Orthonormalize(frame);
        }
    } else if (gBlimpCamMode == 2 && player) {
        // Mode 2: follow the target car with smoothed orientation/position and ground clamp.
        const ValMatrix* f;
        s32 id = GetCameraTarget(0);
        CarBody* car = GetRaceCarRec(id);
        if (car && (gBlimpCamFlags & 4)) {
            tgt = car->mtx;
        } else if (car) {
            f = &car->mtx;
            MtxToQuat(f->rot, &q);
            // Follow smoothing or a fresh pose for a new car
            if (id == gBlimpCamState.car) {
                ValVec3 p;

                QuatSlerp(&smoothed_rot, &gBlimpCamState.rot, &q, 0.05f);
                if (!(gBlimpCamFlags & 2)) {
                    WriteQuaternionMatrix(tgt.rot, &smoothed_rot);
                } else {
                    tgt.rot.Identity();
                }
                p.Set(Lerp(gBlimpCamState.pos.x, car->mtx.pos.x, 0.5f),
                      Lerp(gBlimpCamState.pos.y, car->mtx.pos.y, 0.5f),
                      Lerp(gBlimpCamState.pos.z, car->mtx.pos.z, 0.5f));
                tgt.pos = p;
                gBlimpCamState.rot = smoothed_rot;
                gBlimpCamState.pos = p;
            } else {
                tgt = car->mtx;
                gBlimpCamState.rot = q;
                gBlimpCamState.pos = car->mtx.pos;
            }
        } else {
            tgt.Identity();
            gBlimpCamState.rot.x = 0.0f;
            gBlimpCamState.rot.y = 0.0f;
            gBlimpCamState.rot.z = 0.0f;
            gBlimpCamState.rot.w = 1.0f;
            gBlimpCamState.pos.x = 0.0f;
            gBlimpCamState.pos.y = 0.0f;
            gBlimpCamState.pos.z = 0.0f;
        }
        MulRigidMtx(&gFreeCamPose, gBlimpCamState.pose, &tgt);
        if (gBlimpCamFlags & 1) {
            f32 floor = 1.0f + GetGroundHeightWithHint(&gBlimpCamState.hint, gFreeCamPose.pos.x, gFreeCamPose.pos.z);
            gFreeCamPose.pos.y = MaxF(gFreeCamPose.pos.y, floor);
        }
        gBlimpCamState.car = id;
    } else if (gBlimpCamMode == 3 && player && gBlimpSourceCar >= 0) {
        gBlimpCamState.car = GetCameraTarget(0);
    }
}

// Unused: the view from another truck adds the stored offset in world axes and aims at the target.
// The target-relative view composes the pose with the truck's frame. Other views copy the pose directly.
void UpdateBlimpCamera(CamRec* c) {
    if (c->reset && !IsIndependentBlimpCameraMode(gBlimpCamMode)) {
        gFreeCamPose = c->pose;
        gCameraFov = c->lastFov;
    }
    switch (gBlimpCamMode) {
    case 3:
        if (gBlimpSourceCar >= 0) {
            s32 idx;
            CarBody* source_car;
            CarBody* target_car;
            ValMatrix f;
            idx = GetCameraTarget(0);
            source_car = GetRaceCarRec(gBlimpSourceCar);
            target_car = GetRaceCarRec(idx);
            f = source_car->mtx;
            AddVec3(&f.pos, f.pos, gFreeCamPose.pos);
            CalculateCameraMatrix(&c->pose, f.pos, target_car->mtx.pos, RVec3(0.0f, 1.0f, 0.0f));
        } else {
            c->pose.Identity();
        }
        break;
    case 4: {
        ValMatrix* car = &GetRaceCarRec(GetCameraTarget(0))->mtx;
        MulRigidMtx(&c->pose, gFreeCamPose, car);
        break;
    }
    default:
        c->pose = gFreeCamPose;
        break;
    }
    c->fov = gCameraFov;
    c->vel.x = 0.0f;
    c->vel.y = 0.0f;
    c->vel.z = 0.0f;
    gBlimpCamFrame = c->pose;
}

// Returns the current blimp camera mode.
s32 GetBlimpCamMode(void) {
    return gBlimpCamMode;
}

// Asking for the same setting again advances the source truck and returns. The view from another
// truck also advances it on entry. Skip the target once, wrapping to the first truck at the end.
void SetDebugCameraMode(s32 mode) {
    if (mode == 3 || gBlimpCamMode == mode) {
        s32 first = GetCameraTarget(0);
        if (!GetRaceCarRec(++gBlimpSourceCar)) {
            gBlimpSourceCar = 0;
        }
        if (gBlimpSourceCar == first) {
            if (!GetRaceCarRec(++gBlimpSourceCar)) {
                gBlimpSourceCar = 0;
            }
        }
        DebugPrint("blimpcam: car %d look at car %d", gBlimpSourceCar, first);
    }
    if (gBlimpCamMode == mode) {
        return;
    }
    if (mode == 2) {
        CarBody* car;
        gBlimpCamState.pose.pos.x = 0.0f;
        gBlimpCamState.pose.pos.y = 5.0f;
        gBlimpCamState.pose.pos.z = -10.0f;
        gBlimpCamState.pose.rot.x.x = 1.0f;
        gBlimpCamState.pose.rot.x.y = 0.0f;
        gBlimpCamState.pose.rot.x.z = 0.0f;
        ScaleVector(&gBlimpCamState.pose.rot.z, gBlimpCamState.pose.pos, -1.0f);
        PSVECNormalize(&gBlimpCamState.pose.rot.z, &gBlimpCamState.pose.rot.z);
        PSVECCrossProduct(&gBlimpCamState.pose.rot.z, &gBlimpCamState.pose.rot.x, &gBlimpCamState.pose.rot.y);
        gBlimpCamState.car = GetCameraTarget(0);
        car = GetRaceCarRec(gBlimpCamState.car);
        if (car) {
            const ValMatrix* f = &car->mtx;
            MtxToQuat(f->rot, &gBlimpCamState.rot);
            gBlimpCamState.pos = car->mtx.pos;
        } else {
            gBlimpCamState.rot.x = 0.0f;
            gBlimpCamState.rot.y = 0.0f;
            gBlimpCamState.rot.z = 0.0f;
            gBlimpCamState.rot.w = 1.0f;
            gBlimpCamState.pos.x = 0.0f;
            gBlimpCamState.pos.y = 0.0f;
            gBlimpCamState.pos.z = 0.0f;
        }
    } else if (IsIndependentBlimpCameraMode(mode) && !IsIndependentBlimpCameraMode(gBlimpCamMode)) {
        gFreeCamPose.Identity();
    } else if (!IsIndependentBlimpCameraMode(mode) && IsIndependentBlimpCameraMode(gBlimpCamMode)) {
        CarBody* car = GetRaceCarRec(GetCameraTarget(0));
        if (car) {
            gFreeCamPose = car->mtx;
        }
    }
    gBlimpCamMode = mode;
    ResetGroundHint(&gBlimpCamState.hint);
}

// Replaces all blimp camera flags with the supplied mask.
void SetBlimpCamFlags(u32 hi) {
    gBlimpCamFlags = hi;
}

// Returns the complete blimp camera flag mask.
u32 GetBlimpCamFlags(void) {
    return gBlimpCamFlags;
}

// Replaces the fly camera's edge pan callback and returns the old one.
CamGate SetFlyCamGate(CamGate value) {
    CamGate old = gFlyCamGate;
    gFlyCamGate = value;
    return old;
}
