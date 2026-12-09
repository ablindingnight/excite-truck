// Code 0x8026B844-0x8026E224, imported verbatim from the upstream project (github.com/orangedude27/excite-truck,
// CC0; file src/auto/text_8026B840_.c), where its functions match exactly.
// CLEANUP: automated-decompiler source with raw offsets and placeholder types; rewrite with real types
// before the PC port. Tricks are tagged MATCHING-AID.
// Compiled as C++ (2026-10-31): the original copies the pad struct member by member, which MWCC does only in C++.
// UpdateDebugCamera (the debug camera) is a draft, not yet matching; it reaches both .bss objects from one base register,
// which is still unexplained.
#include "types.h"
#include "game/common.h"
#include "game/moduletag.h"
#include <revolution/MTX/vec.h>
#include "game/math_types.h"
#include "game/mathutil.h"
#include "game/camblend.h"

// The unit's module tag, registered by its static initializer (the 8-byte function after the code, formerly the
// separate split unk_8026E224).

extern "C" {

extern void *gBlimpCamMode;
extern void *gBlimpCamFlags;
extern void *gFlyCamGate;


f32 ApplyFlyPadDeadzone(f32 f) {
    if (f > 0.0f) {
        return MaxF(0.0f, (f - 0.2f) / 0.8f);
    }
    return MinF(0.0f, (0.2f + f) / 1.2f);
}

// Camera frames (camframe.cpp's CamFrame: three axes and a position).
typedef struct CamVec {
    union {
        f32 v[3];
        struct {
            f32 x, y, z;
        };
    };
} CamVec;
typedef struct CamRot {
    CamVec axes[3];
} CamRot;
typedef struct CamFrame {
    CamRot rot;  // offset 0x0
    CamVec pos;  // offset 0x24
} CamFrame;
typedef struct CamView {
    u8 pad0[0x58];
    CamFrame frame;       // offset 0x58
    u8 pad88[0xBC - 0x88];
    f32 fov;              // offset 0xBC
    u8 padC0[0x120 - 0xC0];
    f32 shake[3];         // offset 0x120
    u8 pad12C[0x138 - 0x12C];
    u8 track;             // offset 0x138
    u8 pad139[0x194 - 0x139];
    f32 trackFov;         // offset 0x194
} CamView;
typedef struct CamCar {
    u8 pad0[0x3C];
    CamFrame frame;  // offset 0x3C
} CamCar;

extern CamFrame gFreeCamPose;  // the frame saved while tracking
extern f32 gCameraFov;       // its field of view
extern s32 gBlimpCamCar;       // the car the replay camera follows (-1: none)
s32 GetCameraTarget(s32 i);
CamCar* GetRaceCarRec(s32 car);
void TransformPointByMtx(CamVec* out, const CamVec* v, const CamFrame* m);

// The pad as ReadJoyStatus fills it (achview's ViewPad, keybd's KeyState): sticks, the analog trigger at 0x1C,
// buttons, d-pad bits.
typedef struct FreePad {
    f32 x0, y0, x1, y1, x2, y2, x3, y3;  // offset 0x0 (y3: the trigger)
    u8 keys[0x20];   // offset 0x20
    s32 w40;         // offset 0x40 (d-pad bits)
    s32 w44[6];      // offset 0x44
    s32 w5C;         // offset 0x5C
    u8 valid;        // offset 0x60

    FreePad(void) {}
} FreePad;
typedef int (*CamGate)(s32 x, s32 y);

extern u32 gFreeCamLastTime;        // the free camera's last update time (ms)
extern f32 gFreeCamYaw;        // its yaw
extern f32 gFreeCamPitch;        // its pitch
extern s32 gScreenWidth;        // screen width
extern s32 gScreenHeight;        // screen height
void GetMouseState(s32* x, s32* y, s32* buttons);
int ReadJoyStatus(FreePad* pad, int chan);
u32 GetMilliseconds(void);
int IsKeyDown(int key);
f32 GetGroundHeightNoHint(f32 x, f32 z);

static __inline void CamMulVec(CamVec* out, const CamVec* in, const CamRot* m) {
    if (out == in) {
        f32 x = Dot3(in->x, m->axes[0].x, in->y, m->axes[1].x, in->z, m->axes[2].x);
        f32 y = Dot3(in->x, m->axes[0].y, in->y, m->axes[1].y, in->z, m->axes[2].y);
        f32 z = Dot3(in->x, m->axes[0].z, in->y, m->axes[1].z, in->z, m->axes[2].z);
        out->x = x;
        out->y = y;
        out->z = z;
    } else {
        out->x = Dot3(in->x, m->axes[0].x, in->y, m->axes[1].x, in->z, m->axes[2].x);
        out->y = Dot3(in->x, m->axes[0].y, in->y, m->axes[1].y, in->z, m->axes[2].y);
        out->z = Dot3(in->x, m->axes[0].z, in->y, m->axes[1].z, in->z, m->axes[2].z);
    }
}

// The free (debug) camera: stick yaw/pitch and movement, trigger boost, keys up/down, the pointer at a screen
// edge pans (faster the higher the camera is), and the camera keeps its height above the ground.
/* Helper name unproven: stick look and move of the free camera; the boundary is needed (in place -1.58) */
static inline void ReadFlyPad(FreePad& pad, f32 dt, f32 turn, f32 speed, CamVec& in, CamVec& move) {
    f32 x;
    f32 z;
    gFreeCamYaw += turn * (dt * ApplyFlyPadDeadzone(pad.x0));
    if (gFreeCamYaw > 6.2831855f) {
        gFreeCamYaw -= 6.2831855f;
    } else if (gFreeCamYaw < -6.2831855f) {
        gFreeCamYaw += 6.2831855f;
    }
    gFreeCamPitch = MaxF(MinF(DegToRad(60.0f), gFreeCamPitch + turn * (dt * ApplyFlyPadDeadzone(pad.y0))), -DegToRad(60.0f));
    z = speed * (dt * -ApplyFlyPadDeadzone(pad.x1));
    x = speed * (dt * ApplyFlyPadDeadzone(pad.y1));
    in.x = x;
    in.y = 0.0f;
    in.z = z;
    const CamRot* rot = &gFreeCamPose.rot;
    CamMulVec(&move, &in, rot);
    gFreeCamPose.pos.x += move.x;
    gFreeCamPose.pos.y += move.y;
    gFreeCamPose.pos.z += move.z;
}

// The constants this unit reads are its own literals (its .sdata2 is created in retail order by the forms below).
// Helpers unproven (names and existence): each is the form that reproduces retail where a plain literal does not.
// CamUnit: v mapped from lo..hi to 0..1; retail creates 1.0 before lo and 1/(hi-lo).
static inline f32 CamUnit(f32 v, f32 lo, f32 hi) { return MaxF(MinF(1.0f, (v - lo) / (hi - lo)), 0.0f); }
// CamMulF: a product whose constant arrives as an inline parameter. A literal written in the multiply is always
// emitted as the first operand; retail has the variable first at these sites.
// CamSpeed: retail keeps the multiply by a scale of 1.0 (a literal 1.0f * x is folded away).
static inline f32 CamSpeed(f32 t, f32 scale) { return scale * (100.0f * Lerp(1.0f, 6.0f, t)); }
void UpdateFlyCam(void) {
    FreePad pad;
    Mat3 yawM;
    Mat3 pitchM;
    CamVec right;
    CamVec fwd;
    CamVec in;
    CamVec in2;
    Vec3 yawE;
    Vec3 pitchE;
    CamVec move;
    CamVec move2;
    s32 mx;
    s32 my;
    s32 buttons;
    int free;
    f32 turn;
    f32 dt;
    f32 speed;
    f32 h;
    CamGate gate;

    GetMouseState(&mx, &my, &buttons);
    gate = (CamGate)gFlyCamGate;
    free = 1;
    if (gate && !gate(mx, my)) {
        free = 0;
    }
    dt = MinF((f32)(s32)(GetMilliseconds() - gFreeCamLastTime) / 1000.0f, 1.0f / 30.0f);
    gFreeCamLastTime = GetMilliseconds();
    right = gFreeCamPose.rot.axes[0];
    right.y = 0.0f;
    fwd = gFreeCamPose.rot.axes[2];
    fwd.y = 0.0f;
    if (ReadJoyStatus(&pad, 0)) {
        turn = 3.1415927f;
        f32 t = CamUnit(pad.y3, -1.0f, 1.0f);
        speed = CamSpeed(t, 1.0f);
        ReadFlyPad(pad, dt, turn, speed, in, move);
    }
    {
        f32 rate = 100.0f;
        f32 side = 0.0f;
        f32 vert = 0.0f;
        if (IsKeyDown(0x1E)) {
            vert = 1.0f;
        } else if (IsKeyDown(0x2C)) {
            vert = -1.0f;
        }
        in2.x = dt * (side * rate);
        in2.y = 0.0f;
        in2.z = dt * (vert * rate);
        const CamRot* rot2 = &gFreeCamPose.rot;
        CamMulVec(&move2, &in2, rot2);
        gFreeCamPose.pos.x += move2.x;
        gFreeCamPose.pos.y += move2.y;
        gFreeCamPose.pos.z += move2.z;
    }
    h = gFreeCamPose.pos.y - GetGroundHeightNoHint(gFreeCamPose.pos.x, gFreeCamPose.pos.z);
    if (free) {
        f32 t = MaxF(MinF(1.0f, InvLerp(20.0f, 500.0f, h)), 0.0f);
        f32 px = 0.0f;
        f32 py = 0.0f;
        f32 pan = 50.0f * Lerp(1.0f, 20.0f, t);
        if (mx < 0x50) {
            px = -1.0f + (f32)mx / 80.0f;
        } else if (mx > gScreenWidth - 0x50) {
            px = (f32)(mx - (gScreenWidth - 0x50)) / 80.0f;
        }
        if (my < 0x3C) {
            py = -1.0f + (f32)my / 60.0f;
        } else if (my > gScreenHeight - 0x3C) {
            py = (f32)(my - (gScreenHeight - 0x3C)) / 60.0f;
        }
        gFreeCamPose.pos.x += right.x * (dt * (px * pan));
        gFreeCamPose.pos.y += right.y * (dt * (px * pan));
        gFreeCamPose.pos.z += right.z * (dt * (px * pan));
        gFreeCamPose.pos.x += fwd.x * (dt * (-py * pan));
        gFreeCamPose.pos.y += fwd.y * (dt * (-py * pan));
        gFreeCamPose.pos.z += fwd.z * (dt * (-py * pan));
    }
    gFreeCamPose.pos.y += h - (gFreeCamPose.pos.y - GetGroundHeightNoHint(gFreeCamPose.pos.x, gFreeCamPose.pos.z));
    // The rotation is reset and rebuilt through a Mat3 view. The cast is retail evidence (aids audit 2, 2026-11-16,
    // on the EXACT form): the identity stores keep one resolved base only when they go through a pointer variable
    // obtained by a cast (this view, rot->m[r][c] stores, or a cast pointer inside a helper: all exact); every
    // cast-free form (rot.axes[i] in place, .v[i], CamRot*/CamFrame*/CamVec* locals, CamRot& helper) and the unnamed
    // cast ((Mat3*)&...)->SetScale miss by 6 rows. Same mechanism as the SoundManager ctor. SetScale(1.0f) = identity.
    Mat3* rot = (Mat3*)&gFreeCamPose.rot;
    rot->SetScale(1.0f);
    yawE.Set(0.0f, gFreeCamYaw, 0.0f);
    Mat3FromEuler(&yawM, yawE);
    Mat3Mul(rot, &yawM, rot);
    pitchE.Set(-gFreeCamPitch, 0.0f, 0.0f);
    Mat3FromEuler(&pitchM, pitchE);
    Mat3Mul(rot, &pitchM, rot);
}

BOOL fn_8026BFF0(s32 x) {
    switch (x) { case 3: case 4: return TRUE; default: return FALSE; }
}



typedef struct CamQuat {
    f32 x, y, z, w;
} CamQuat;
// The blimp camera: a fixed offset behind and above the car it follows. Its axes and offset are laid out as a
// CamFrame (the stick modes fly it like one).
typedef struct BlimpCam {
    CamVec side;     // offset 0x0
    CamVec up;       // offset 0xC
    CamVec dir;      // offset 0x18
    CamVec offset;   // offset 0x24
    CamQuat rot;     // offset 0x30
    CamVec pos;      // offset 0x40
    s16 hint;        // offset 0x4C
    s32 car;         // offset 0x50
    u8 pad54[4];
} BlimpCam;

BlimpCam gBlimpCamState;
// The applied frame and the keyboard camera's motion: three separate objects (with the blimp camera the unit's
// functions reference three or more, so they share one base register as in the original).
CamFrame gBlimpCamFrame;
CamVec gFreeCamVelocity;  // velocity
CamVec gFreeCamSpin;  // spin

double sqrt(double x);
void DebugPrint(const char* fmt, ...);
void ResetGroundHint(s16* hint);

extern s32 gDebugCamControlMode;        // the debug camera's control mode (0 keyboard, 1 pad, 2 free camera)
extern u8 gDebugCamModeButtonHeld;         // the mode button last frame
extern s8 gKeyCamVelocityCleared;         // keyboard velocity cleared
extern s8 gKeyCamSpinCleared;         // keyboard spin cleared
extern s32 gKeyCamLastTime;        // the keyboard camera's last update time (ms)
extern u32 gOrbitCamLastTime;        // the orbit camera's last update time (ms)
extern f32 gOrbitCamYaw;        // its yaw
extern f32 gOrbitCamPitch;        // its pitch
extern u32 gPadCamLastTime;        // the pad camera's last update time (ms)
int IsTakingScreenshot(void);
int GetPlayerController(int player);
s32* GetJoyButtonMap(void);
int ReadKeyState(FreePad* out);
void QuatSlerp(CamQuat* out, CamQuat* a, CamQuat* b, f32 t);
f32 GetGroundHeightWithHint(s16* hint, f32 x, f32 z);
void GamePanic(const char* fmt, ...);

static __inline void MtxToQuatAxis(f32 (*m)[3], CamQuat* q) {
    f32* v = &q->x;
    int i = 0;
    int j;
    int k;
    f32 s;
    if (m[1][1] > m[0][0]) {
        i = 1;
    }
    if (m[2][2] > m[i][i]) {
        i = 2;
    }
    j = (i + 1) % 3;
    k = (j + 1) % 3;
    s = sqrt(1.0f + (m[i][i] - (m[j][j] + m[k][k])));
    v[i] = 0.5f * s;
    s = 0.5f / s;
    v[3] = s * (m[j][k] - m[k][j]);
    v[j] = s * (m[i][j] + m[j][i]);
    v[k] = s * (m[i][k] + m[k][i]);
}

static __inline void MtxToQuat(const CamFrame* f, CamQuat* q) {
    const f32(*m)[3] = (const f32(*)[3])f;
    f32 tr = f->rot.axes[2].z + (f->rot.axes[0].x + f->rot.axes[1].y);
    if (tr > 0.0f) {
        f32 s = sqrt(1.0f + tr);
        q->w = 0.5f * s;
        s = 0.5f / s;
        q->x = s * (m[1][2] - m[2][1]);
        q->y = s * (m[2][0] - m[0][2]);
        q->z = s * (m[0][1] - m[1][0]);
    } else {
        MtxToQuatAxis((f32(*)[3])m, q);
    }
}

static __inline void QuatToMtx(const CamQuat* q, CamRot* r) {
    f32 x2 = q->x + q->x;
    f32 y2 = q->y + q->y;
    f32 z2 = q->z + q->z;
    f32 xx = q->x * x2;
    f32 yy = q->y * y2;
    f32 zz = q->z * z2;
    f32 wx = q->w * x2;
    f32 yz = q->y * z2;
    f32 wy = q->w * y2;
    f32 xz = q->x * z2;
    f32 wz = q->w * z2;
    f32 xy = q->x * y2;
    r->axes[0].x = 1.0f - (yy + zz);
    r->axes[1].x = xy - wz;
    r->axes[2].x = xz + wy;
    r->axes[0].y = xy + wz;
    r->axes[1].y = 1.0f - (xx + zz);
    r->axes[2].y = yz - wx;
    r->axes[0].z = xz - wy;
    r->axes[1].z = yz + wx;
    r->axes[2].z = 1.0f - (xx + yy);
}

/* Helper name unproven */
static __inline void QuatCopy(CamQuat* d, const CamQuat* s) {
    d->x = s->x;
    d->y = s->y;
    d->z = s->z;
    d->w = s->w;
}
static __inline void CamSet(CamVec* v, f32 x, f32 y, f32 z) {
    v->x = x;
    v->y = y;
    v->z = z;
}
static __inline void CamScl(CamVec* v, f32 k) {
    v->x *= k;
    v->y *= k;
    v->z *= k;
}
static __inline void CamCopy(CamVec* d, const CamVec* s) {
    d->x = s->x;
    d->y = s->y;
    d->z = s->z;
}
static __inline int CamIsZero(const CamVec* v) {
    return 0.0f == v->x && 0.0f == v->y && 0.0f == v->z;
}
static __inline void CamIdentity(CamRot* r) {
    r->axes[0].x = 1.0f;
    r->axes[0].y = 0.0f;
    r->axes[0].z = 0.0f;
    r->axes[1].x = 0.0f;
    r->axes[1].y = 1.0f;
    r->axes[1].z = 0.0f;
    r->axes[2].x = 0.0f;
    r->axes[2].y = 0.0f;
    r->axes[2].z = 1.0f;
}
// Moves a frame by a vector in its own axes.
static __inline void CamMove(CamFrame* f, const CamVec* local) {
    CamVec w;
    const CamRot* rot = &f->rot;
    CamMulVec(&w, local, rot);
    f->pos.x = f->pos.x + w.x;
    f->pos.y = f->pos.y + w.y;
    f->pos.z = f->pos.z + w.z;
}

#define CAM_MAX(a, b) ((a) > (b) ? (a) : (b))

// The debug camera, once a frame: the mode button cycles keyboard / pad / free camera control of the saved
// frame (the pad modes move whichever camera is current), then the replay cameras follow their car.
/* Helper name unproven: the orbit camera's two keyboard axes from the d-pad bits. Forward/back (z) tests its plus
   key first, strafe (x) its minus key first (retail's order). One helper is retail's shape: the start value binds to
   the formal v (x keeps it), z is a plain copy taken before its branches, so z's tests are emitted first. */
static inline f32 OrbitKeys(FreePad& pad, f32 v, f32 speed, f32& z) {  // name unproven
    z = v;
    if (pad.w40 & 1) {
        z = speed;
    } else if (pad.w40 & 4) {
        z = -speed;
    }
    if (pad.w40 & 8) {
        v = -speed;
    } else if (pad.w40 & 2) {
        v = speed;
    }
    return v;
}
/* Helper name unproven */
static __inline void CamOrthonormal(CamRot& d) {
    CamVec a0;
    CamVec a1;
    CamVec a2;
    CamSet(&a0, d.axes[0].x, d.axes[0].y, d.axes[0].z);
    CamSet(&a2, d.axes[2].x, d.axes[2].y, d.axes[2].z);
    PSVECCrossProduct((const Vec*)&a2, (const Vec*)&a0, (Vec*)&a1);
    PSVECNormalize((const Vec*)&a0, (Vec*)&a0);
    PSVECNormalize((const Vec*)&a1, (Vec*)&a1);
    PSVECCrossProduct((const Vec*)&a0, (const Vec*)&a1, (Vec*)&a2);
    CamCopy(&d.axes[0], &a0);
    CamCopy(&d.axes[1], &a1);
    CamCopy(&d.axes[2], &a2);
}

/* Helper name unproven */
static __inline void CamAddRotated(CamVec& pos, const CamVec& v, const CamRot* rot) {
    CamVec w;
    CamMulVec(&w, &v, rot);
    pos.x = pos.x + w.x;
    pos.y = pos.y + w.y;
    pos.z = pos.z + w.z;
}

/* Helper name unproven: a row of four rates */
struct Rate4 {
    f32 v[4];
};

static const Rate4 mr0 = {{1.0f, 0.1f, 10.0f, 0.01f}};
static const Rate4 tr0 = {{0.05f, 0.0125f, 0.15f, 0.0025f}};

static inline void RotReset(CamFrame* fr) {  // name unproven
    CamVec* b = (CamVec*)fr;
    b[0].x = 1.0f;
    b[0].y = 0.0f;
    b[0].z = 0.0f;
    b[1].x = 0.0f;
    b[1].y = 1.0f;
    b[1].z = 0.0f;
    b[2].x = 0.0f;
    b[2].y = 0.0f;
    b[2].z = 1.0f;
}
static inline f32 ZeroN(void) { f32 r = 0.0f; return r; }  // name unproven
static inline CamFrame* GF(void) { CamFrame* f = (CamFrame*)&gFreeCamPose; return f; }  // name unproven
void UpdateDebugCamera(int player) {
    FreePad pad;
    FreePad keys;
    CamFrame tgt;
    CamVec move;
    CamVec spin;
    Rate4 moveRate;
    Rate4 turnRate;
    CamVec up;
    CamQuat q;
    CamQuat qs;
    if (IsTakingScreenshot()) {
        return;
    }
    if (ReadJoyStatus(&pad, player ? GetPlayerController(0) : 0)) {
        s32 b = GetJoyButtonMap()[10];
        if (b >= 0) {
            u8 down = pad.keys[b];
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
    if (gDebugCamControlMode == 0) {
        CamRot m;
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
        if (!gKeyCamVelocityCleared) {
            CamSet(&gFreeCamVelocity, 0.0f, 0.0f, 0.0f);
            gKeyCamVelocityCleared = 1;
        }
        if (!gKeyCamSpinCleared) {
            CamSet(&gFreeCamSpin, 0.0f, 0.0f, 0.0f);
            gKeyCamSpinCleared = 1;
        }
        dt = MinF((f32)(s32)(GetMilliseconds() - gKeyCamLastTime) / 1000.0f, 1.0f / 30.0f);
        gKeyCamLastTime = GetMilliseconds();
        CamScl(&gFreeCamVelocity, 0.7f);
        CamScl(&gFreeCamSpin, 0.7f);
        shift = IsKeyDown(0xFD);
        ctrl = IsKeyDown(0xFE) || IsKeyDown(0x3A);
        {
            moveRate = mr0;
            turnRate = tr0;
            f32 frames = dt / (1.0f / 30.0f);
            speed = frames * moveRate.v[(shift << 1) | ctrl];
            turn = frames * turnRate.v[(shift << 1) | ctrl];
        }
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
        {
            f32 step = DegToRad(0.25f);
            f32 lo = DegToRad(15.0f);
            f32 hi = DegToRad(140.0f);
            if (IsKeyDown(0x37)) {
                gCameraFov += step;
            } else if (IsKeyDown(0xB5)) {
                gCameraFov -= step;
            }
            gCameraFov = MaxF(MinF(hi, gCameraFov), lo);
        }
        if (!CamIsZero(&spin)) {
            CamCopy(&gFreeCamSpin, &spin);
        }
        if (!CamIsZero(&move)) {
            CamCopy(&gFreeCamVelocity, &move);
        }
        const CamRot* rot = &gFreeCamPose.rot;
        CamAddRotated(gFreeCamPose.pos, gFreeCamVelocity, rot);
        Mat3FromEuler((Mat3*)&m, *(const Vec3*)&gFreeCamSpin);
        Mat3Mul((Mat3*)&gFreeCamPose.rot, (const Mat3*)&m, (const Mat3*)&gFreeCamPose.rot);
    } else if (pad.w44[3] & 0x10) {
        // Orbit: the left stick turns about the vertical and tilts, the d-pad moves.
        const f32 yawUnit = 30.0f * 0.017453292f;
        CamRot yawM;
        CamRot pitchM;
        CamVec yawE;
        CamVec pitchE;
        CamVec v;
        u32 now = GetMilliseconds();
        u32 last = gOrbitCamLastTime;
        f32 dt;
        const f32 maxStep = 0.1f;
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
        dt = CAM_MAX(0.001f * (f32)(now - last), maxStep);
        yawRate = dt;
        yawRate *= yawUnit;
        speed = 4.0f * (0.25f * (10.0f * dt));
        fovRate = dt * DegToRad(2.0f);
        lo = DegToRad(15.0f);
        hi = DegToRad(140.0f);
        if (pad.keys[4]) {
            speed = 0.0f;
            f32 dir = 0.0f;
            if (pad.w40 & 1) {
                dir = -1.0f;
            }
            if (pad.w40 & 4) {
                dir = 1.0f;
            }
            gCameraFov = MaxF(MinF(hi, gCameraFov + dir * fovRate), lo);
        } else if (pad.keys[5]) {
            speed *= 0.2f;
        } else if (pad.keys[2]) {
            speed *= 5.0f;
        }
        yaw = gOrbitCamYaw;
        if (pad.x0 > 0.0f) {
            s = MaxF(MinF(1.0f, 1.2f * pad.x0 - 0.2f), 0.0f);
        } else {
            s = MaxF(MinF(0.0f, 0.2f + 1.2f * pad.x0), -1.0f);
        }
        yaw += yawRate * s;
        target = pad.y0 * DegToRad(60.0f);
        gOrbitCamPitch = target + 0.95f * (gOrbitCamPitch - target);
        RotReset(&gFreeCamPose);
        CamSet(&yawE, 0.0f, yaw, 0.0f);
        Mat3FromEuler((Mat3*)&yawM, *(const Vec3*)&yawE);
        Mat3Mul((Mat3*)&gFreeCamPose.rot, (const Mat3*)&yawM, (const Mat3*)&gFreeCamPose.rot);
        CamSet(&pitchE, -gOrbitCamPitch, 0.0f, 0.0f);
        Mat3FromEuler((Mat3*)&pitchM, *(const Vec3*)&pitchE);
        Mat3Mul((Mat3*)&gFreeCamPose.rot, (const Mat3*)&pitchM, (const Mat3*)&gFreeCamPose.rot);
        x = OrbitKeys(pad, 0.0f, speed, z);
        CamSet(&v, x, ZeroN(), z);
        CamMove(&gFreeCamPose, &v);
        gOrbitCamYaw = yaw;
    } else {
        // Stick flight of the current camera; the trigger and a button boost it.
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
        dt = CAM_MAX(0.001f * (f32)(now - last), 0.1f);
        turn = dt;
        turn *= DegToRad(30.0f);
        speed = 0.25f * (10.0f * dt);
        fovRate = dt * DegToRad(2.0f);
        lo = DegToRad(15.0f);
        hi = DegToRad(140.0f);
        t = CamUnit(pad.y3, -1.0f, 1.0f);
        t = Lerp(1.0f, 6.0f, t);
        boost = 1.0f;
        if (pad.keys[6]) {
            boost = 4.0f;
        }
        speed *= boost * t;
        roll = 0.0f;
        if (pad.w40 & 8) {
            roll = speed;
        } else if (pad.w40 & 2) {
            roll = (-1.0f * speed);
        }
        lift = 0.0f;
        if (pad.w40 & 1) {
            lift = speed;
        }
        if (pad.w40 & 4) {
            lift = (-1.0f * speed);
        }
        if (pad.keys[5]) {
            gCameraFov = MaxF(MinF(hi, gCameraFov + pad.y0 * fovRate), lo);
        } else {
            switch ((s32)gBlimpCamMode) {
            case 0:
            case 4:
                {
                    CamRot m;
                    CamVec e;
                    CamVec v;
                    CamSet(&e, turn * -ApplyFlyPadDeadzone(pad.y0), turn * ApplyFlyPadDeadzone(pad.x0), roll * turn);
                    Mat3FromEuler((Mat3*)&m, *(const Vec3*)&e);
                    Mat3Mul((Mat3*)&(&gFreeCamPose)->rot, (const Mat3*)&m, (const Mat3*)&(&gFreeCamPose)->rot);
                    CamSet(&v, pad.y1 * speed, 0.1f * (lift * speed), -pad.x1 * speed);
                    CamMove((&gFreeCamPose), &v);
                }
                break;
            case 1: {
                CamVec v;
                CamVec v2;
                CamSet(&v, 0.0f, speed * -ApplyFlyPadDeadzone(pad.y0), 0.0f);
                CamMove(&gFreeCamPose, &v);
                CamSet(&v2, pad.y1 * speed, 0.1f * (lift * speed), -pad.x1 * speed);
                CamMove(&gFreeCamPose, &v2);
                break;
            }
            case 3: {
                CamFrame* f = &gBlimpCamFrame;
                f32 s = speed * ApplyFlyPadDeadzone(pad.y1);
                gFreeCamPose.pos.x += f->rot.axes[0].x * s;
                gFreeCamPose.pos.y += f->rot.axes[0].y * s;
                gFreeCamPose.pos.z += f->rot.axes[0].z * s;
                gFreeCamPose.pos.x += f->rot.axes[1].x * (0.1f * (lift * speed));
                gFreeCamPose.pos.y += f->rot.axes[1].y * (0.1f * (lift * speed));
                gFreeCamPose.pos.z += f->rot.axes[1].z * (0.1f * (lift * speed));
                s = speed * -ApplyFlyPadDeadzone(pad.x1);
                gFreeCamPose.pos.x += f->rot.axes[2].x * s;
                gFreeCamPose.pos.y += f->rot.axes[2].y * s;
                gFreeCamPose.pos.z += f->rot.axes[2].z * s;
                break;
            }
            case 2:
                {
                    CamRot m;
                    CamVec e;
                    CamVec v;
                    CamSet(&e, turn * -ApplyFlyPadDeadzone(pad.y0), turn * ApplyFlyPadDeadzone(pad.x0), roll * turn);
                    Mat3FromEuler((Mat3*)&m, *(const Vec3*)&e);
                    Mat3Mul((Mat3*)&((CamFrame*)&gBlimpCamState)->rot, (const Mat3*)&m, (const Mat3*)&((CamFrame*)&gBlimpCamState)->rot);
                    CamSet(&v, pad.y1 * speed, 0.1f * (lift * speed), -pad.x1 * speed);
                    CamMove(((CamFrame*)&gBlimpCamState), &v);
                }
                break;
            default:
                GamePanic("blimpcam: invalid mode %d", gBlimpCamMode);
                break;
            }
        }
    }
    if ((s32)gBlimpCamMode == 1 && player) {
        CamCar* car = GetRaceCarRec(GetCameraTarget(0));
        if (!car) {
            return;
        }
        gFreeCamPose.rot.axes[2].x = car->frame.pos.x - gFreeCamPose.pos.x;
        gFreeCamPose.rot.axes[2].y = car->frame.pos.y - gFreeCamPose.pos.y;
        gFreeCamPose.rot.axes[2].z = car->frame.pos.z - gFreeCamPose.pos.z;
        CamSet(&up, 0.0f, 1.0f, 0.0f);
        if (Sq(gFreeCamPose.rot.axes[2].x) + Sq(gFreeCamPose.rot.axes[2].z) > 0.01f) {
            PSVECCrossProduct((const Vec*)&up, (const Vec*)&gFreeCamPose.rot.axes[2], (Vec*)&gFreeCamPose.rot.axes[0]);
            PSVECCrossProduct((const Vec*)&gFreeCamPose.rot.axes[2], (const Vec*)&gFreeCamPose.rot.axes[0], (Vec*)&gFreeCamPose.rot.axes[1]);
            CamOrthonormal(GF()->rot);
        }
    } else if ((s32)gBlimpCamMode == 2 && player) {
        const CamFrame* f;
        s32 id = GetCameraTarget(0);
        CamCar* car = GetRaceCarRec(id);
        if (car && ((s32)gBlimpCamFlags & 4)) {
            tgt = car->frame;
        } else if (car) {
            f = &car->frame;
            MtxToQuat(f, &q);
            if (id == gBlimpCamState.car) {
                CamVec p;

                QuatSlerp(&qs, &gBlimpCamState.rot, &q, 0.05f);
                if (!((s32)gBlimpCamFlags & 2)) {
                    QuatToMtx(&qs, &tgt.rot);
                } else {
                    CamIdentity(&tgt.rot);
                }
                CamSet(&p, Lerp(gBlimpCamState.pos.x, car->frame.pos.x, 0.5f), Lerp(gBlimpCamState.pos.y, car->frame.pos.y, 0.5f), Lerp(gBlimpCamState.pos.z, car->frame.pos.z, 0.5f));
                tgt.pos.x = p.x;
                tgt.pos.y = p.y;
                tgt.pos.z = p.z;
                QuatCopy(&gBlimpCamState.rot, &qs);
                CamCopy(&gBlimpCamState.pos, &p);
            } else {
                tgt = car->frame;
                gBlimpCamState.rot = q;
                gBlimpCamState.pos.x = car->frame.pos.x;
                gBlimpCamState.pos.y = car->frame.pos.y;
                gBlimpCamState.pos.z = car->frame.pos.z;
            }
        } else {
            CamIdentity(&tgt.rot);
            tgt.pos.x = 0.0f;
            tgt.pos.y = 0.0f;
            tgt.pos.z = 0.0f;
            gBlimpCamState.rot.x = 0.0f;
            gBlimpCamState.rot.y = 0.0f;
            gBlimpCamState.rot.z = 0.0f;
            gBlimpCamState.rot.w = 1.0f;
            gBlimpCamState.pos.x = 0.0f;
            gBlimpCamState.pos.y = 0.0f;
            gBlimpCamState.pos.z = 0.0f;
        }
        TransformPointByMtx(&gFreeCamPose.pos, &gBlimpCamState.offset, &tgt);
        Mat3Mul((Mat3*)&gFreeCamPose.rot, (const Mat3*)(CamRot*)&gBlimpCamState, (const Mat3*)&tgt.rot);
        if ((s32)gBlimpCamFlags & 1) {
            f32 floor = 1.0f + GetGroundHeightWithHint(&gBlimpCamState.hint, gFreeCamPose.pos.x, gFreeCamPose.pos.z);
            gFreeCamPose.pos.y = MaxF(gFreeCamPose.pos.y, floor);
        }
        gBlimpCamState.car = id;
    } else if ((s32)gBlimpCamMode == 3 && player && gBlimpCamCar >= 0) {
        gBlimpCamState.car = GetCameraTarget(0);
    }
}

static __inline void CopyFrame(CamFrame* d, const CamFrame* s) {
    d->rot = s->rot;
    d->pos = s->pos;
}

void UpdateBlimpCamera(CamView* c) {
    if (c->track && !fn_8026BFF0((s32)gBlimpCamMode)) {
        CopyFrame(&gFreeCamPose, &c->frame);
        gCameraFov = c->trackFov;
    }
    switch ((s32)gBlimpCamMode) {
    case 3:
        if (gBlimpCamCar >= 0) {
            s32 idx;
            CamCar* a;
            CamCar* b;
            CamFrame f;
            idx = GetCameraTarget(0);
            a = GetRaceCarRec(gBlimpCamCar);
            b = GetRaceCarRec(idx);
            CopyFrame(&f, &a->frame);
            f.pos.x += gFreeCamPose.pos.x;
            f.pos.y += gFreeCamPose.pos.y;
            f.pos.z += gFreeCamPose.pos.z;
            CalculateCameraMatrix((RMtx*)&c->frame, *(const ValVec3*)&f.pos, *(const ValVec3*)&b->frame.pos, RVec3(0.0f, 1.0f, 0.0f));
        } else {
            c->frame.rot.axes[0].x = 1.0f;
            c->frame.rot.axes[0].y = 0.0f;
            c->frame.rot.axes[0].z = 0.0f;
            c->frame.rot.axes[1].x = 0.0f;
            c->frame.rot.axes[1].y = 1.0f;
            c->frame.rot.axes[1].z = 0.0f;
            c->frame.rot.axes[2].x = 0.0f;
            c->frame.rot.axes[2].y = 0.0f;
            c->frame.rot.axes[2].z = 1.0f;
            c->frame.pos.x = 0.0f;
            c->frame.pos.y = 0.0f;
            c->frame.pos.z = 0.0f;
        }
        break;
    case 4: {
        CamFrame* car = &GetRaceCarRec(GetCameraTarget(0))->frame;
        TransformPointByMtx(&c->frame.pos, &gFreeCamPose.pos, car);
        Mat3Mul((Mat3*)&c->frame.rot, (const Mat3*)&gFreeCamPose.rot, (const Mat3*)&car->rot);
        break;
    }
    default:
        CopyFrame(&c->frame, &gFreeCamPose);
        break;
    }
    c->fov = gCameraFov;
    c->shake[0] = 0.0f;
    c->shake[1] = 0.0f;
    c->shake[2] = 0.0f;
    CopyFrame(&gBlimpCamFrame, &c->frame);
}

void* GetBlimpCamMode(void) {
    return gBlimpCamMode;
}

// Helper unproven: o = v * s. Retail multiplies the stored offset by -1.0 at run time (literals would fold).
static inline void CamScaleTo(CamVec* o, const CamVec* v, f32 s) { o->x = v->x * s; o->y = v->y * s; o->z = v->z * s; }
void SetDebugCameraMode(s32 mode) {
    if (mode == 3 || (s32)gBlimpCamMode == mode) {
        s32 first = GetCameraTarget(0);
        if (!GetRaceCarRec(++gBlimpCamCar)) {
            gBlimpCamCar = 0;
        }
        if (gBlimpCamCar == first) {
            if (!GetRaceCarRec(++gBlimpCamCar)) {
                gBlimpCamCar = 0;
            }
        }
        DebugPrint("blimpcam: car %d look at car %d", gBlimpCamCar, first);
    }
    if ((s32)gBlimpCamMode == mode) {
        return;
    }
    if (mode == 2) {
        CamCar* car;
        gBlimpCamState.offset.x = 0.0f;
        gBlimpCamState.offset.y = 5.0f;
        gBlimpCamState.offset.z = -10.0f;
        gBlimpCamState.side.x = 1.0f;
        gBlimpCamState.side.y = 0.0f;
        gBlimpCamState.side.z = 0.0f;
        CamScaleTo(&gBlimpCamState.dir, &gBlimpCamState.offset, -1.0f);
        PSVECNormalize((const Vec*)&gBlimpCamState.dir, (Vec*)&gBlimpCamState.dir);
        PSVECCrossProduct((const Vec*)&gBlimpCamState.dir, (const Vec*)&gBlimpCamState.side, (Vec*)&gBlimpCamState.up);
        gBlimpCamState.car = GetCameraTarget(0);
        car = GetRaceCarRec(gBlimpCamState.car);
        if (car) {
            const CamFrame* f = &car->frame;
            MtxToQuat(f, &gBlimpCamState.rot);
            gBlimpCamState.pos.x = car->frame.pos.x;
            gBlimpCamState.pos.y = car->frame.pos.y;
            gBlimpCamState.pos.z = car->frame.pos.z;
        } else {
            gBlimpCamState.rot.x = 0.0f;
            gBlimpCamState.rot.y = 0.0f;
            gBlimpCamState.rot.z = 0.0f;
            gBlimpCamState.rot.w = 1.0f;
            gBlimpCamState.pos.x = 0.0f;
            gBlimpCamState.pos.y = 0.0f;
            gBlimpCamState.pos.z = 0.0f;
        }
    } else if (fn_8026BFF0(mode) && !fn_8026BFF0((s32)gBlimpCamMode)) {
        CamVec* b = (CamVec*)&gFreeCamPose;
        b[0].x = 1.0f;
        b[0].y = 0.0f;
        b[0].z = 0.0f;
        b[1].x = 0.0f;
        b[1].y = 1.0f;
        b[1].z = 0.0f;
        b[2].x = 0.0f;
        b[2].y = 0.0f;
        b[2].z = 1.0f;
        b[3].x = 0.0f;
        b[3].y = 0.0f;
        b[3].z = 0.0f;
    } else if (!fn_8026BFF0(mode) && fn_8026BFF0((s32)gBlimpCamMode)) {
        CamCar* car = GetRaceCarRec(GetCameraTarget(0));
        if (car) {
            CopyFrame(&gFreeCamPose, &car->frame);
        }
    }
    gBlimpCamMode = (void*)mode;
    ResetGroundHint(&gBlimpCamState.hint);
}

void SetBlimpCamFlags(void* hi) {
    gBlimpCamFlags = hi;
}

extern void *gBlimpCamFlags;
void* GetBlimpCamFlags(void) {
    return gBlimpCamFlags;
}

void* SetFlyCamGate(void* value) {
    void* old = gFlyCamGate;
    gFlyCamGate = value;
    return old;
}

extern void *gFlyCamGate;

}  // extern "C"

// .sbss owned by this unit (0x8055F4E0-0x8055F518), in address order.
void *gBlimpCamMode;
void *gBlimpCamFlags;
void *gFlyCamGate;
s32 gDebugCamControlMode;
s32 gBlimpCamCar;
f32 gFreeCamYaw;
f32 gFreeCamPitch;
u32 gFreeCamLastTime;
u8 gDebugCamModeButtonHeld;
s8 gKeyCamVelocityCleared;
s8 gKeyCamSpinCleared;
s8 lbl_8055F503;
s32 gKeyCamLastTime;
u32 gOrbitCamLastTime;
f32 gOrbitCamYaw;
f32 gOrbitCamPitch;
u32 gPadCamLastTime;
