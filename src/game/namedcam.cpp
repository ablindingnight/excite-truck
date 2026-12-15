// Named cameras (0x80276068-0x80278214): the named camera sets ("namedcam", "rddefault", "raceday",
// "house") and the timed camera transitions ("physcam: Clock looped during camera transition!!").
// Written partly against raw field offsets (the camera record layout is in game/camrec.h). Names are
// guesses apart from the strings.
// Talks to: cammgr, camframe, phystask, loading, ground.
#include <stdio.h>
#include "game/common.h"
#include "game/phystask.h"
#include "game/ground.h"
#include "game/log.h"
#include "game/moduletag.h"
#include "game/carbody.h"
#include "game/camblend.h"
#include <revolution/MTX/vec.h>
#include "game/camframe34.h"
#include <string.h>
#include "game/camrec.h"
#include "game/math_types.h"
#include "game/mathutil.h"
#include "game/vecmul.h"
#include "game/rotvec.h"
#include "game/clamp01.h"
#include "game/ease.h"
#include <math.h>
#include "game/nearzero.h"


// A named camera setup ("namedcam" entries in the camera file).
struct NamedCam {
    NamedCam(void) {}
    u8 valid;       // offset 0x0
    u8 pad1[0x3];
    CamPose pose;   // offset 0x4
    f32 fov;        // offset 0x34
    char name[16];  // offset 0x38
};

// Camera definition reader (only the slot used here is named).
class CamReader {
public:
    virtual const char* Tag(void);  // 0x08
    virtual void v0C(void);
    virtual void v10(void);
    virtual void v14(void);
    virtual const char* GetString(const char* key, const char* def);  // 0x18
    virtual void v1C(void);
    virtual void v20(void);
    virtual f32 GetFloat(const char* key);  // 0x24
};

extern "C" {
void GetCameraPoseAndFov(int view_index, CamPose* pose, f32* fov);
}

// A timed camera transition slot (0x50).
// A timed camera transition: the start and end rotations as quaternions (x, y, z, w), positions and
// fields of view, the duration and the start time.
struct CamShot {
    CamShot(void) {}
    u8 active;       // offset 0x0
    u8 pad1[3];
    f32 q0[4];       // offset 0x4
    f32 q1[4];       // offset 0x14
    CamVec3 p0;      // offset 0x24
    CamVec3 p1;      // offset 0x30
    f32 fov0;        // offset 0x3C
    f32 fov1;        // offset 0x40
    f32 dur;         // offset 0x44
    f32 start;       // offset 0x48
    s32 kind;        // offset 0x4C
};


static CamShot gNamedCamTransitions[4];
static NamedCam gLiveNamedCam;
static NamedCam gNamedCams[48];
static CamRec gReturnCamRecords[4];
static CamFrame34 lbl_804A1500[4];

extern f32 gPhysicsTime;
extern f32 __float_epsilon[];  // FLT_EPSILON
NamedCam* gDefaultCam;
NamedCam* gHouseNamedCam;
s32 gNamedCamCount;

extern "C" {

int IsCameraModeAllowed(int mode) {
    return mode == 4 || mode == 5 || mode == 6 || mode == 9 || mode == 23;
}

extern "C" void GetCamPose(int slot, int type, CamPose* pose, f32* fov);
extern "C" void QuatSlerp(f32* out, const f32* a, const f32* b, f32 t);  // slerp
extern "C" f32 GetCamTransitionProgress(int i);


// The rotation of a pose as a quaternion (x, y, z, w).
static inline void PoseToQuat(const CamPose* p, f32* q) {
    const f32(*m)[3] = (const f32(*)[3])&p->basis.x.x;
    f32 tr = m[0][0] + m[1][1] + m[2][2];
    if (tr > 0.0f) {
        f32 s = sqrt(1.0f + tr);
        q[3] = 0.5f * s;
        s = 0.5f / s;
        q[0] = s * (m[1][2] - m[2][1]);
        q[1] = s * (m[2][0] - m[0][2]);
        q[2] = s * (m[0][1] - m[1][0]);
    } else {
        // The components are written by axis index here, through their own pointer.
        f32* o = q;
        int i = 0;
        // Read the diagonal again after choosing the nonpositive-trace path.
        if (const_cast<f32&>(m[1][1]) > const_cast<f32&>(m[0][0])) {
            i = 1;
        }
        if (m[2][2] > m[i][i]) {
            i = 2;
        }
        int j = (i + 1) % 3;
        int k = (j + 1) % 3;
        f32 s = sqrt(1.0f + (m[i][i] - (m[j][j] + m[k][k])));
        o[i] = 0.5f * s;
        s = 0.5f / s;
        o[3] = s * (m[j][k] - m[k][j]);
        o[j] = s * (m[i][j] + m[j][i]);
        o[k] = s * (m[i][k] + m[k][i]);
    }
}

// Starts transition `slot` from pose a to pose b over `dur` (nothing to do when they already match).
void StartNamedCamTransition(const CamPose* from, const CamPose* to, int slot, int kind, f32 fovA, f32 fovB, f32 dur) {
    if (FAbs(fovA - fovB) <= __float_epsilon[0]) {
        int same = NearZero(PSVECSquareDistance(&from->origin, &to->origin));
        if (same) {
            same = NearZero(PSVECSquareDistance(&from->basis.x, &to->basis.x));
        }
        if (same) {
            same = NearZero(PSVECSquareDistance(&from->basis.y, &to->basis.y));
        }
        if (same) {
            same = NearZero(PSVECSquareDistance(&from->basis.z, &to->basis.z));
        }
        if (same) {
            return;
        }
    }
    gNamedCamTransitions[slot].dur = dur;
    gNamedCamTransitions[slot].start = gPhysicsTime;
    PoseToQuat(from, gNamedCamTransitions[slot].q0);
    gNamedCamTransitions[slot].p0.x = from->origin.x;
    gNamedCamTransitions[slot].p0.y = from->origin.y;
    gNamedCamTransitions[slot].p0.z = from->origin.z;
    gNamedCamTransitions[slot].fov0 = fovA;
    PoseToQuat(to, gNamedCamTransitions[slot].q1);
    gNamedCamTransitions[slot].p1.x = to->origin.x;
    gNamedCamTransitions[slot].p1.y = to->origin.y;
    gNamedCamTransitions[slot].p1.z = to->origin.z;
    gNamedCamTransitions[slot].fov1 = fovB;
    gNamedCamTransitions[slot].kind = kind;
    gNamedCamTransitions[slot].active = 1;
}

// The rotation of a unit quaternion (x, y, z, w).
static inline void QuatToPose(CamPose* p, const f32* q) {
    f32(*m)[3] = (f32(*)[3])&p->basis.x.x;
    f32 x2 = q[0] + q[0];
    f32 y2 = q[1] + q[1];
    f32 z2 = q[2] + q[2];
    f32 xx = q[0] * x2;
    f32 yy = q[1] * y2;
    f32 zz = q[2] * z2;
    f32 wx = q[3] * x2;
    f32 yz = q[1] * z2;
    f32 wy = q[3] * y2;
    f32 xz = q[0] * z2;
    f32 wz = q[3] * z2;
    f32 xy = q[0] * y2;
    m[0][0] = 1.0f - (yy + zz);
    m[1][0] = xy - wz;
    m[2][0] = xz + wy;
    m[0][1] = xy + wz;
    m[1][1] = 1.0f - (xx + zz);
    m[2][1] = yz - wx;
    m[0][2] = xz - wy;
    m[1][2] = yz + wx;
    m[2][2] = 1.0f - (xx + yy);
}


// The current pose and field of view of transition `slot`; follows a moving target unless the transition
// is to a fixed camera (kind 0x22), and ends the transition once it is complete.
// Name of the default named-camera set (also the format for generated default camera names).
const char* gDefaultNamedCamName = "rddefault";

void InterpolateCameraPose(CamPose* out, f32* fov, int slot) {
    f32 t = GetCamTransitionProgress(slot);
    int kind = gNamedCamTransitions[slot].kind;
    if (kind != 0x22) {
        CamPose p;
        f32 f;
        GetCamPose(slot, kind, &p, &f);
        PoseToQuat(&p, gNamedCamTransitions[slot].q1);
        gNamedCamTransitions[slot].p1.x = p.origin.x;
        gNamedCamTransitions[slot].p1.y = p.origin.y;
        gNamedCamTransitions[slot].p1.z = p.origin.z;
        gNamedCamTransitions[slot].fov1 = f;
    }
    if (t >= 1.0f || t < 0.0f) {
        if (t < 0.0f) {
            DebugPrint("physcam: Clock looped during camera transition!!!");
        }
        QuatToPose(out, gNamedCamTransitions[slot].q1);
        out->origin.x = gNamedCamTransitions[slot].p1.x;
        out->origin.y = gNamedCamTransitions[slot].p1.y;
        out->origin.z = gNamedCamTransitions[slot].p1.z;
        *fov = gNamedCamTransitions[slot].fov1;
        gNamedCamTransitions[slot].active = 0;
        return;
    }
    f32 e = Ease(t);
    f32 q[4];
    QuatSlerp(q, gNamedCamTransitions[slot].q0, gNamedCamTransitions[slot].q1, e);
    const CamShot* s = &gNamedCamTransitions[slot];
    QuatToPose(out, q);
    // PROVISIONAL: the original vector type/copy boundary is unproven. This
    // uses the shared three-value Set and scalar Lerp helpers for the real pose.
    ValVec3 v;
    v.Set(Lerp(s->p0.x, s->p1.x, e),
          Lerp(s->p0.y, s->p1.y, e),
          Lerp(s->p0.z, s->p1.z, e));
    out->origin.x = v.x;
    out->origin.y = v.y;
    out->origin.z = v.z;
    *fov = s->fov0 + e * (s->fov1 - s->fov0);
}

NamedCam* FindNamedCamera(const char* name) {
    NamedCam* c = gNamedCams;
    for (int i = 0; i < gNamedCamCount; i++) {
        if (!strcasecmp(c->name, name)) {
            return &gNamedCams[i];
        }
        c++;
    }
    return 0;
}

void LoadCameraPose(NamedCam* camera, CamReader* reader, int n);
extern const char* gDefaultNamedCamName;

// Reads one named camera and remembers the special "house" and default ones.
void ReadNamedCamera(CamReader* reader, const char* def) {
    const char* name = reader->GetString("name", def);
    NamedCam* camera = &gNamedCams[gNamedCamCount++];
    LoadCameraPose(camera, reader, gNamedCamCount);
    strncpy(camera->name, name, 0x10);
    if (!strcasecmp(name, "house")) {
        gHouseNamedCam = camera;
    } else if (!strcasecmp(name, gDefaultNamedCamName)) {
        gDefaultCam = camera;
    }
}

void ClearNamedCamTransitions(void) {
    CamShot* shot = gNamedCamTransitions;
    for (int i = 0; i < 4; i++, shot++) {
        memset(shot, 0, sizeof(*shot));
    }
}

void GetCurrentNamedCamPose(CamPose* out, f32* fov) {
    if (gNamedCamTransitions[0].active) {
        InterpolateCameraPose(&gLiveNamedCam.pose, &gLiveNamedCam.fov, 0);
    }
    *out = gLiveNamedCam.pose;
    *fov = gLiveNamedCam.fov;
}

void SetNamedCamera(const char* name, int blend) {
    NamedCam* c = FindNamedCamera(name);
    if (!c) {
        c = gDefaultCam;
    }
    if (blend) {
        StartNamedCamTransition(&gLiveNamedCam.pose, &c->pose, 0, 0x22, gLiveNamedCam.fov, c->fov, 1.0f);
    } else {
        memcpy(&gLiveNamedCam, c, 0x48);
        gNamedCamTransitions[0].active = 0;
    }
}

void ActivateNamedCamera(const char* name, int mode) {
    NamedCam* c = FindNamedCamera(name);
    if (mode == 1) {
        CamPose pose;
        f32 fov;
        GetCameraPoseAndFov(0, &pose, &fov);
        StartNamedCamTransition(&pose, &c->pose, 0, 0x22, fov, c->fov, 2.0f);
    } else {
        memcpy(&gLiveNamedCam, c, 0x48);
        gNamedCamTransitions[0].active = 0;
    }
}

}  // extern "C"

struct RMtx;  // game/rmtx.h: loading's tips camera frame
void GetTipsCamera(RMtx* out, f32* fov);

extern "C" {
RaceCarRec* GetRaceCarRec(int car);
void UpdateCamMode(CamRec* c, u8* own, int idx);
int IsArenaOver(void);
CamRec* GetCameraRec(int slot);
f32 GetCameraPitchOffset(int mode, f32 t);
void TransposeMat3(Mat3* m);  // transpose
void TransformPointByMtx(CamVec3* out, const CamVec3* v, const CamPose* m);
void InverseTransformPoint(CamVec3* out, const CamVec3* p, const CamPose* m);

f32 gNamedCamPitch[4];  // smoothed pitch per slot


// Where x lies between a and b (0 at a, 1 at b).


// A camera placed relative to the car: position, rotation (axis times angle, in degrees) and field of
// view (degrees).
struct CamOffset {
    Vec pos;
    Vec rot;
    f32 fov;
};

extern const CamOffset lbl_802FA818;


// Takes over player `slot`'s camera and starts a transition from it to the fixed camera beside the car
// (lbl_802FA818), keeping the car-relative frame in lbl_804A1500.
// PROVISIONAL: the scalar-input/workspace boundary and the caller's position
// view reproduce retail's allocation; the original helper and ownership are unknown.
static inline void BuildCameraOffset(CamPose& rel, CamVec3& axis, CamRec* src,
                                    f32 px, f32 py, f32 pz,
                                    f32 degreesX, f32 degreesY, f32 degreesZ) {
    f32 rx = 0.017453292f * degreesX;
    f32 ry = 0.017453292f * degreesY;
    f32 rz = 0.017453292f * degreesZ;
    rel.origin.x = px;
    rel.origin.y = py;
    rel.origin.z = pz;
    f32 scale = src->car->scale;
    rel.origin.x *= scale;
    rel.origin.y *= scale;
    rel.origin.z *= scale;
    axis.x = rx;
    axis.y = ry;
    axis.z = rz;
}

void StartReturnToCarCam(int slot) {
    CamPose look;
    CamPose car;
    CamPose rel;
    Mat3 inv;
    CamVec3 axis;
    CamRec* src = GetCameraRec(slot);
    gReturnCamRecords[slot] = *src;
    CamRec* rec = &gReturnCamRecords[slot];
    gNamedCamPitch[slot] = 0.0f;
    look = rec->pose;
    if (!IsCameraModeAllowed(rec->nextMode) || !src->car->nAdded) {
        // PROVISIONAL: the array and field-reference ownership is inferred
        // from retail's held base and multiply operands; original spelling unknown.
        CamRec (&records)[4] = gReturnCamRecords;
        records[slot].nextMode = 4;
        f32 d = GetCameraPitchOffset(4, 0.0f);
        const ValVec3& forward = records[slot].carFrame.basis.z;
        look.origin.x = records[slot].carFrame.origin.x + forward.x * d;
        look.origin.y = records[slot].carFrame.origin.y + forward.y * d;
        look.origin.z = records[slot].carFrame.origin.z + forward.z * d;
        look.basis.z.x = forward.x;
        look.basis.z.y = forward.y;
        look.basis.z.z = forward.z;
        look.basis.y.x = 0.0f;
        look.basis.y.y = 1.0f;
        look.basis.y.z = 0.0f;
        PSVECCrossProduct(&look.basis.y, &look.basis.z, &look.basis.x);
        PSVECNormalize(&look.basis.x, &look.basis.x);
        PSVECCrossProduct(&look.basis.z, &look.basis.x, &look.basis.y);
        PSVECNormalize(&look.basis.y, &look.basis.y);
    }
    car = gReturnCamRecords[slot].carFrame;
    car.basis.y.x = 0.0f;
    car.basis.y.y = 1.0f;
    car.basis.y.z = 0.0f;
    if (1.0f - car.basis.z.y < 0.15f) {
        car.basis.z.x = 0.0f;
        car.basis.z.y = 0.0f;
        car.basis.z.z = 1.0f;
    }
    PSVECCrossProduct(&car.basis.y, &car.basis.z, &car.basis.x);
    PSVECNormalize(&car.basis.x, &car.basis.x);
    PSVECCrossProduct(&car.basis.x, &car.basis.y, &car.basis.z);
    PSVECNormalize(&car.basis.z, &car.basis.z);
    ResetGroundHint(&rec->camGroundHint);
    // The offset is copied whole at its declaration (retail moves all seven words, the fov float included; an
    // assignment to an earlier declaration moves the fov with lfs/stfs). The axis is stored after the position.
    // The offset worker takes the angles by value; retail reads each input before the conversion factor.
    CamOffset o = lbl_802FA818;
    const Vec& position = o.pos;
    BuildCameraOffset(rel, axis, src, position.x, position.y, position.z,
                      o.rot.x, o.rot.y, o.rot.z);
    SetRotVec(&rel.Mat(), axis);
    RMtx* frame = &lbl_804A1500[slot];
    CamVec3* framePos = &frame->pos;
    TransformPointByMtx(framePos, &rel.origin, &car);
    Mat3Mul(&frame->rot, &rel.Mat(), &car.Mat());
    inv = look.Mat();
    TransposeMat3(&inv);
    Mat3Mul(&frame->rot, &frame->rot, &inv);
    InverseTransformPoint(framePos, framePos, &look);
    StartNamedCamTransition(&src->pose, &rel, slot, 0x22, src->fov, DegToRad(o.fov), 2.0f);
}


f32 GetCamTransitionProgress(int i) {
    if (gNamedCamTransitions[i].active) {
        return (gPhysicsTime - gNamedCamTransitions[i].start) / gNamedCamTransitions[i].dur;
    }
    return -1.0f;
}

void ClearNamedCams(void) {
    gNamedCamCount = 0;
    gDefaultCam = 0;
    gHouseNamedCam = 0;
}

// Handles one camera-file block; returns whether the tag was recognised.
int ReadNamedCameraBlock(CamReader* reader) {
    if (!strcasecmp(reader->Tag(), "raceday")) {
        ReadNamedCamera(reader, gDefaultNamedCamName);
    } else if (!strcasecmp(reader->Tag(), "house")) {
        ReadNamedCamera(reader, "house");
    } else if (!strcasecmp(reader->Tag(), "namedcam")) {
        ReadNamedCamera(reader, "def_name");
    } else {
        return 0;
    }
    return 1;
}


// Identity pose at the origin with the default fov.
static inline void ResetCam(NamedCam* camera) {
    camera->pose.Identity();
    camera->fov = 1.5707964f;
    camera->name[0] = 0;
}

// Makes sure the default and "house" cameras exist.
void InitDefaultNamedCams(void) {
    NamedCam* c;
    ResetCam(&gLiveNamedCam);
    gLiveNamedCam.valid = 1;
    if (!gDefaultCam) {
        int n = gNamedCamCount;
        c = &gNamedCams[n];
        ResetCam(c);
        gNamedCamCount = n + 1;
        gDefaultCam = c;
        c->valid = 1;
        sprintf(c->name, gDefaultNamedCamName, c, n);
    }
    c = gHouseNamedCam;
    if (!c) {
        int n = gNamedCamCount;
        c = &gNamedCams[n];
        gHouseNamedCam = c;
        gNamedCamCount = n + 1;
        c->valid = 1;
    }
    c->fov = DegToRad(85.0f);
    strcpy(gHouseNamedCam->name, "house");
}

int GetNamedCameraPose(const char* name, CamPose* out, f32* fov) {
    NamedCam* c = FindNamedCamera(name);
    if (c) {
        *out = c->pose;
        *fov = c->fov;
        return 1;
    }
    return 0;
}

// Camera for slot `slot` in the chase modes: behind and above the car, swinging round with the
// transition and pitched by the car's climb, blended from the slot's camera; the tips camera once the
// race is over.
// Moves a camera by a step along its own axes. Helper name unproven.
static inline void MoveCamLocal(CamPose* cam, const CamVec3* step) {
    CamVec3 offset;
    MulVecM(&offset, step, &cam->basis);
    cam->origin.x += offset.x;
    cam->origin.y += offset.y;
    cam->origin.z += offset.z;
}

// Points a camera at a target, level with the ground. Helper name unproven.
static inline void AimCam(CamPose* cam, const CamVec3& eye, const CamVec3& target) {
    CalculateCameraMatrix(cam, eye, target, RVec3(0.0f, 1.0f, 0.0f));
}

// The chase camera: behind and above the car, swung round by the transition `e` and pitched by the car's climb.
// Helper name unproven.
static inline void CalculateChaseCam(CamRec* camera, int slot, CamPose* frame, f32 e) {
    Mat3 tiltRot;
    Mat3 swingRot;
    CamVec3 back;
    Vec3 tilt;
    Vec3 swing;
    frame->origin.x = camera->carFrame.origin.x;
    frame->origin.y = camera->carFrame.origin.y;
    frame->origin.z = camera->carFrame.origin.z;
    f32 yaw = Atan2F(camera->carFrame.basis.z.x, camera->carFrame.basis.z.z);
    Mat3* rot = &frame->Mat();
    f32 cy = CosF(yaw);
    f32 sy = SinF(yaw);
    frame->basis.x.x = cy;
    frame->basis.x.y = 0.0f;
    frame->basis.x.z = -sy;
    frame->basis.y.x = 0.0f;
    frame->basis.y.y = 1.0f;
    frame->basis.y.z = 0.0f;
    frame->basis.z.x = sy;
    frame->basis.z.y = 0.0f;
    frame->basis.z.z = cy;
    swing.x = 0.0f;
    swing.y = e * DegToRad(150.0f);
    swing.z = 0.0f;
    Mat3FromEuler(&swingRot, swing);
    Mat3Mul(rot, &swingRot, rot);
    tilt.x = DegToRad(15.0f);
    tilt.y = 0.0f;
    tilt.z = 0.0f;
    Mat3FromEuler(&tiltRot, tilt);
    Mat3Mul(rot, &tiltRot, rot);
    back.x = 0.0f;
    back.y = 0.0f;
    back.z = -8.0f;
    MoveCamLocal(frame, &back);
    CamVec3* vel = &camera->car->vel;
    f32 pitch = vel->y / MaxF(1.0f, PSVECMag(vel));
    if (camera->car->airborne == 0 && vel->y < 0.0f) {
        f32 k = MaxF(MinF(1.0f, InvLerp(pitch, 0.0f, -(camera->carFrame.origin.y - GetGroundHeightNoHint(camera->carFrame.origin.x, camera->carFrame.origin.z)) / vel->y)), 0.0f);
        pitch = Lerp(1.25f, 0.25f, k);
    }
    f32 s = gNamedCamPitch[slot];
    s = Lerp(s, pitch, 0.1f);
    gNamedCamPitch[slot] = s;
    frame->origin.y += 0.65f * (8.0f * s);
}

void CalculateNamedCameraBlend(CamRec* camera, int slot) {
    CamPose blend;
    CamPose frame;
    gReturnCamRecords[slot].target = gReturnCamRecords[slot].nextTarget;
    gReturnCamRecords[slot].mode = gReturnCamRecords[slot].nextMode;
    gReturnCamRecords[slot].car = GetRaceCarRec(gReturnCamRecords[slot].target);
    u8 own = 0;
    UpdateCamMode(&gReturnCamRecords[slot], &own, slot);
    if (IsArenaOver()) {
        GetTipsCamera((RMtx*)&camera->pose, &camera->fov);
        return;
    }
    f32 e = Ease(Clamp01(GetCamTransitionProgress(slot)));
    CalculateChaseCam(camera, slot, &frame, e);
    frame.origin.y = MaxF(frame.origin.y, GetGroundHeightNoHint(frame.origin.x, frame.origin.z) + 4.0f);
    AimCam(&frame, frame.origin, camera->carFrame.origin);
    f32 tf = DegToRad(60.0f);
    InterpolateCameraMatrix(&blend, &gReturnCamRecords[slot].pose, &frame, e);
    f32 fov = Lerp(gReturnCamRecords[slot].fov, tf, e);
    if (GetPhysViewCount() == 2) {
        fov = 2.0f * (f32)atan(Lerp(1.0f, 0.65f, e) * (f32)tan(fov / 2.0f));
    }
    camera->pose = blend;
    camera->fov = fov;
}


/* Helper name unproven: the camera-table writer is unused, so MWCC drops it but keeps its strings. */
static void NamedCamWrite(const NamedCam* camera) {
    DebugPrint("table namedcam\r\n");
    DebugPrint("\tname\t%s\r\n", camera->name);
    DebugPrint("\tlocation_x\t%1.3f\r\n", camera->pose.origin.x);
    DebugPrint("\tlocation_y\t%1.3f\r\n", camera->pose.origin.y);
    DebugPrint("\tlocation_z\t%1.3f\r\n", camera->pose.origin.z);
    DebugPrint("\tbasis_x_x\t%1.3f\r\n", camera->pose.basis.x.x);
    DebugPrint("\tbasis_x_y\t%1.3f\r\n", camera->pose.basis.x.y);
    DebugPrint("\tbasis_x_z\t%1.3f\r\n", camera->pose.basis.x.z);
    DebugPrint("\tbasis_y_x\t%1.3f\r\n", camera->pose.basis.y.x);
    DebugPrint("\tbasis_y_y\t%1.3f\r\n", camera->pose.basis.y.y);
    DebugPrint("\tbasis_y_z\t%1.3f\r\n", camera->pose.basis.y.z);
    DebugPrint("\tbasis_z_x\t%1.3f\r\n", camera->pose.basis.z.x);
    DebugPrint("\tbasis_z_y\t%1.3f\r\n", camera->pose.basis.z.y);
    DebugPrint("\tbasis_z_z\t%1.3f\r\n", camera->pose.basis.z.z);
    DebugPrint("\tfov\t%1.3f\r\n", camera->fov);
}

void LoadCameraPose(NamedCam* camera, CamReader* reader, int n) {
    camera->pose.origin.x = reader->GetFloat("location_x");
    camera->pose.origin.y = reader->GetFloat("location_y");
    camera->pose.origin.z = reader->GetFloat("location_z");
    camera->pose.basis.x.x = reader->GetFloat("basis_x_x");
    camera->pose.basis.x.y = reader->GetFloat("basis_x_y");
    camera->pose.basis.x.z = reader->GetFloat("basis_x_z");
    camera->pose.basis.y.x = reader->GetFloat("basis_y_x");
    camera->pose.basis.y.y = reader->GetFloat("basis_y_y");
    camera->pose.basis.y.z = reader->GetFloat("basis_y_z");
    camera->pose.basis.z.x = reader->GetFloat("basis_z_x");
    camera->pose.basis.z.y = reader->GetFloat("basis_z_y");
    camera->pose.basis.z.z = reader->GetFloat("basis_z_z");
    camera->fov = reader->GetFloat("fov");
    strncpy(camera->name, reader->GetString("name", ""), 0x10);
    camera->valid = 1;
}

}  // extern "C"

// Named camera offset (.rodata), defined after its user.
extern const CamOffset lbl_802FA818 = {{-3.2f, 3.5f, 9.1f}, {13.4f, 158.2f, -22.8f}, 42.3f};
