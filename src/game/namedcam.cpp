// Named cameras (0x80276068-0x80278214): the named camera sets ("namedcam", "rddefault", "raceday",
// "house") and the timed camera transitions ("physcam: Clock looped during camera transition!!").
// Written partly against raw field offsets (the camera record layout is in game/camrec.h). Names are
// guesses apart from the strings.
#include "game/common.h"
#include "game/carbody.h"
#include "game/axisrow.h"
#include "game/camblend.h"
#include <revolution/MTX/vec.h>
#include "game/camframe34.h"
#include <string.h>
#include "game/camrec.h"
#include "game/math_types.h"
#include "game/mathutil.h"
#include "game/clamp01.h"
#include "game/ease.h"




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
int strcasecmp(const char* a, const char* b);
char* strncpy(char* d, const char* s, u32 n);
void* memcpy(void* d, const void* s, u32 n);
void GetCameraPoseAndFov(int i, f32* pose, f32* fov);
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


ModuleTag lbl_8055F590;
static CamShot gNamedCamTransitions[4];
static NamedCam lbl_8049FE98;
static NamedCam gNamedCams[48];
static CamRec gReturnCamRecords[4];
static CamFrame34 lbl_804A1500[4];

extern f32 gPhysicsTime;
extern f32 __float_epsilon[];  // FLT_EPSILON
NamedCam* lbl_8055F598;
NamedCam* lbl_8055F59C;
s32 gNamedCamCount;

extern "C" {

// Mode set as a bit mask over modes 4..23 (the original tests a mask, not a switch).
#define CAM_MODE_BIT(m) (1 << ((m) - 4))

int IsCameraModeAllowed(int mode) {
    int r = 0;
    u32 i = mode - 4;
    if (i <= 19 && ((1 << i) & (CAM_MODE_BIT(4) | CAM_MODE_BIT(5) | CAM_MODE_BIT(6) | CAM_MODE_BIT(9) | CAM_MODE_BIT(23)))) {
        r = 1;
    }
    return r;
}

extern "C" void fn_8026A49C(int slot, int type, CamPose* pose, f32* fov);
extern "C" void QuatSlerp(f32* out, const f32* a, const f32* b, f32 t);  // slerp
extern "C" void DebugPrint(const char* fmt, ...);  // debug print
extern "C" f32 GetCamTransitionProgress(int i);
extern "C" double sqrt(double x);

static inline f32 AbsF(f32 x) { double a = __fabs(x); return a; }

static inline int Near(f32 x) { return AbsF(x) <= __float_epsilon[0]; }

static inline int SamePose(const CamPose* a, const CamPose* b) {
    int same = Near(PSVECSquareDistance((const Vec*)&a->origin, (const Vec*)&b->origin));
    if (same) {
        same = Near(PSVECSquareDistance(&a->basis[0], &b->basis[0]));
    }
    if (same) {
        same = Near(PSVECSquareDistance(&a->basis[1], &b->basis[1]));
    }
    if (same) {
        same = Near(PSVECSquareDistance(&a->basis[2], &b->basis[2]));
    }
    return same;
}

// The rotation of a pose as a quaternion (x, y, z, w).
static inline void PoseToQuat(const CamPose* p, f32* q) {
    const f32(*m)[3] = (const f32(*)[3])&p->basis[0].x;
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
void StartNamedCamTransition(const CamPose* a, const CamPose* b, int slot, int kind, f32 fovA, f32 fovB, f32 dur) {
    if (AbsF(fovA - fovB) <= __float_epsilon[0] && SamePose(a, b)) {
        return;
    }
    gNamedCamTransitions[slot].dur = dur;
    gNamedCamTransitions[slot].start = gPhysicsTime;
    PoseToQuat(a, gNamedCamTransitions[slot].q0);
    gNamedCamTransitions[slot].p0.x = a->origin.x;
    gNamedCamTransitions[slot].p0.y = a->origin.y;
    gNamedCamTransitions[slot].p0.z = a->origin.z;
    gNamedCamTransitions[slot].fov0 = fovA;
    PoseToQuat(b, gNamedCamTransitions[slot].q1);
    gNamedCamTransitions[slot].p1.x = b->origin.x;
    gNamedCamTransitions[slot].p1.y = b->origin.y;
    gNamedCamTransitions[slot].p1.z = b->origin.z;
    gNamedCamTransitions[slot].fov1 = fovB;
    gNamedCamTransitions[slot].kind = kind;
    gNamedCamTransitions[slot].active = 1;
}

// The rotation of a unit quaternion (x, y, z, w).
static inline void QuatToPose(CamPose* p, const f32* q) {
    f32(*m)[3] = (f32(*)[3])&p->basis[0].x;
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
const char* lbl_8055C638 = "rddefault";

void InterpolateCameraPose(CamPose* out, f32* fov, int slot) {
    f32 t = GetCamTransitionProgress(slot);
    int kind = gNamedCamTransitions[slot].kind;
    if (kind != 0x22) {
        CamPose p;
        f32 f;
        fn_8026A49C(slot, kind, &p, &f);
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

void LoadCameraPose(NamedCam* c, CamReader* r, int n);
extern const char* lbl_8055C638;

// Reads one named camera and remembers the special "house" and default ones.
void ReadNamedCamera(CamReader* r, const char* def) {
    const char* name = r->GetString("name", def);
    NamedCam* c = &gNamedCams[gNamedCamCount++];
    LoadCameraPose(c, r, gNamedCamCount);
    strncpy(c->name, name, 0x10);
    if (!strcasecmp(name, "house")) {
        lbl_8055F59C = c;
    } else if (!strcasecmp(name, lbl_8055C638)) {
        lbl_8055F598 = c;
    }
}

void fn_80276B8C(void) {
    u8* e = ((u8*)gNamedCamTransitions);
    for (int i = 0; i < 4; i++) {
        memset(e, 0, 0x50);
        e += 0x50;
    }
}

void GetCurrentNamedCamPose(CamPose* out, f32* fov) {
    if (gNamedCamTransitions[0].active) {
        InterpolateCameraPose(&lbl_8049FE98.pose, &lbl_8049FE98.fov, 0);
    }
    *out = lbl_8049FE98.pose;
    *fov = lbl_8049FE98.fov;
}

void SetNamedCamera(const char* name, int blend) {
    NamedCam* c = FindNamedCamera(name);
    if (!c) {
        c = lbl_8055F598;
    }
    if (blend) {
        StartNamedCamTransition(&lbl_8049FE98.pose, &c->pose, 0, 0x22, lbl_8049FE98.fov, c->fov, 1.0f);
    } else {
        memcpy(&lbl_8049FE98, c, 0x48);
        gNamedCamTransitions[0].active = 0;
    }
}

void ActivateNamedCamera(const char* name, int mode) {
    NamedCam* c = FindNamedCamera(name);
    if (mode == 1) {
        f32 pose[12];
        f32 fov;
        GetCameraPoseAndFov(0, pose, &fov);
        StartNamedCamTransition((CamPose*)pose, &c->pose, 0, 0x22, fov, c->fov, 2.0f);
    } else {
        memcpy(&lbl_8049FE98, c, 0x48);
        gNamedCamTransitions[0].active = 0;
    }
}

}  // extern "C"

struct RMtx;  // game/rmtx.h: loading's tips camera frame
void GetTipsCamera(RMtx* out, f32* fov);

extern "C" {
CarBody* GetRaceCarRec(int car);
void fn_8026A51C(CamRec* c, u8* own, int idx);
int fn_801B89F8(void);
f32 GetGroundHeightNoHint(f32 x, f32 z);  // ground height
int GetPhysViewCount(void);
u8* GetCameraRec(int slot);
f32 fn_802704E0(int mode, f32 t);
void ResetGroundHint(s16* h);
void TransposeMat3(Mat3* m);  // transpose
void TransformPointByMtx(CamVec3* out, const CamVec3* v, const CamPose* m);
void InverseTransformPoint(CamVec3* out, const CamVec3* p, const CamPose* m);
double atan2(double y, double x);
double atan(double x);
double tan(double x);
double cos(double x);
double sin(double x);

f32 lbl_804A15C0[4];  // smoothed pitch per slot

static inline f32 MaxFRev(f32 a, f32 b) { return b > a ? b : a; }
static inline f32 Atan2F(f32 y, f32 x) { return atan2(y, x); }
static inline f32 CosF(f32 x) { return cos(x); }
static inline f32 SinF(f32 x) { return sin(x); }


static inline void MulVec(CamVec3* out, const CamVec3* in, const CamPose* m) {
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

// Where x lies between a and b (0 at a, 1 at b).


// A camera placed relative to the car: position, rotation (axis times angle, in degrees) and field of
// view (degrees).
struct CamOffset {
    Vec pos;
    Vec rot;
    f32 fov;
};

extern const CamOffset lbl_802FA818;

// Rotation by |axis| radians about axis.
static inline void AxisAngle(Mat3* m, const CamVec3* axis) {
    f32 angle = PSVECMag((const Vec*)axis);
    if (angle > 0.0001f) {
        f32 inv = 1.0f / angle;
        f32 x = inv * axis->x;
        f32 y = inv * axis->y;
        f32 z = inv * axis->z;
        f32 s = SinF(angle);
        f32 c = CosF(angle);
        f32 t = 1.0f - c;
        AxisRow(m->m[0][0], m->m[0][1], m->m[0][2], c + t * Sq(x), y * (t * x) + s * z, z * (t * x) - s * y);
        AxisRow(m->m[1][0], m->m[1][1], m->m[1][2], y * (t * x) - s * z, c + t * Sq(y), z * (t * y) + s * x);
        AxisRow(m->m[2][0], m->m[2][1], m->m[2][2], z * (t * x) + s * y, z * (t * y) - s * x, c + t * Sq(z));
    } else {
        m->m[0][0] = 1.0f;
        m->m[0][1] = 0.0f;
        m->m[0][2] = 0.0f;
        m->m[1][0] = 0.0f;
        m->m[1][1] = 1.0f;
        m->m[1][2] = 0.0f;
        m->m[2][0] = 0.0f;
        m->m[2][1] = 0.0f;
        m->m[2][2] = 1.0f;
    }
}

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
    f32 scale = src->car->f5E4;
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
    CamRec* src = (CamRec*)GetCameraRec(slot);
    gReturnCamRecords[slot] = *src;
    CamRec* rec = &gReturnCamRecords[slot];
    lbl_804A15C0[slot] = 0.0f;
    look = rec->pose;
    if (!IsCameraModeAllowed(rec->nextMode) || !src->car->nAdded) {
        // PROVISIONAL: the array and field-reference ownership is inferred
        // from retail's held base and multiply operands; original spelling unknown.
        CamRec (&records)[4] = gReturnCamRecords;
        records[slot].nextMode = 4;
        f32 d = fn_802704E0(4, 0.0f);
        const f32& forwardX = records[slot].carFrame.basis[2].x;
        const f32& forwardY = records[slot].carFrame.basis[2].y;
        const f32& forwardZ = records[slot].carFrame.basis[2].z;
        look.origin.x = records[slot].carFrame.origin.x + forwardX * d;
        look.origin.y = records[slot].carFrame.origin.y + forwardY * d;
        look.origin.z = records[slot].carFrame.origin.z + forwardZ * d;
        look.basis[2].x = forwardX;
        look.basis[2].y = forwardY;
        look.basis[2].z = forwardZ;
        look.basis[1].x = 0.0f;
        look.basis[1].y = 1.0f;
        look.basis[1].z = 0.0f;
        PSVECCrossProduct(&look.basis[1], &look.basis[2], &look.basis[0]);
        PSVECNormalize(&look.basis[0], &look.basis[0]);
        PSVECCrossProduct(&look.basis[2], &look.basis[0], &look.basis[1]);
        PSVECNormalize(&look.basis[1], &look.basis[1]);
    }
    car = gReturnCamRecords[slot].carFrame;
    car.basis[1].x = 0.0f;
    car.basis[1].y = 1.0f;
    car.basis[1].z = 0.0f;
    if (1.0f - car.basis[2].y < 0.15f) {
        car.basis[2].x = 0.0f;
        car.basis[2].y = 0.0f;
        car.basis[2].z = 1.0f;
    }
    PSVECCrossProduct(&car.basis[1], &car.basis[2], &car.basis[0]);
    PSVECNormalize(&car.basis[0], &car.basis[0]);
    PSVECCrossProduct(&car.basis[0], &car.basis[1], &car.basis[2]);
    PSVECNormalize(&car.basis[2], &car.basis[2]);
    ResetGroundHint(&rec->h1EC);
    // The offset is copied whole at its declaration (retail moves all seven words, the fov float included; an
    // assignment to an earlier declaration moves the fov with lfs/stfs). The axis is stored after the position.
    // The offset worker takes the angles by value; retail reads each input before the conversion factor.
    CamOffset o = lbl_802FA818;
    const Vec& position = o.pos;
    BuildCameraOffset(rel, axis, src, position.x, position.y, position.z,
                      o.rot.x, o.rot.y, o.rot.z);
    AxisAngle(&rel.Mat(), &axis);
    RMtx* frame = &lbl_804A1500[slot];
    CamVec3* framePos = (CamVec3*)&frame->pos;
    TransformPointByMtx(framePos, &rel.origin, &car);
    Mat3Mul((Mat3*)&frame->rot, &rel.Mat(), &car.Mat());
    inv = look.Mat();
    TransposeMat3(&inv);
    Mat3Mul((Mat3*)frame, (Mat3*)frame, (Mat3*)&inv);
    InverseTransformPoint(framePos, framePos, &look);
    StartNamedCamTransition(&src->pose, &rel, slot, 0x22, src->fov, DegToRad(o.fov), 2.0f);
}


f32 GetCamTransitionProgress(int i) {
    if (gNamedCamTransitions[i].active) {
        return (gPhysicsTime - gNamedCamTransitions[i].start) / gNamedCamTransitions[i].dur;
    }
    return -1.0f;
}

void fn_80277740(void) {
    gNamedCamCount = 0;
    lbl_8055F598 = 0;
    lbl_8055F59C = 0;
}

// Handles one camera-file block; returns whether the tag was recognised.
int ReadNamedCameraBlock(CamReader* r) {
    if (!strcasecmp(r->Tag(), "raceday")) {
        ReadNamedCamera(r, lbl_8055C638);
    } else if (!strcasecmp(r->Tag(), "house")) {
        ReadNamedCamera(r, "house");
    } else if (!strcasecmp(r->Tag(), "namedcam")) {
        ReadNamedCamera(r, "def_name");
    } else {
        return 0;
    }
    return 1;
}

extern "C" int sprintf(char* buf, const char* fmt, ...);
extern "C" char* strcpy(char* d, const char* s);

// Identity pose at the origin with the default fov.
static inline void ResetCam(NamedCam* c) {
    c->pose.basis[0].x = 1.0f;
    c->pose.basis[0].y = 0.0f;
    c->pose.basis[0].z = 0.0f;
    c->pose.basis[1].x = 0.0f;
    c->pose.basis[1].y = 1.0f;
    c->pose.basis[1].z = 0.0f;
    c->pose.basis[2].x = 0.0f;
    c->pose.basis[2].y = 0.0f;
    c->pose.basis[2].z = 1.0f;
    c->pose.origin.x = 0.0f;
    c->pose.origin.y = 0.0f;
    c->pose.origin.z = 0.0f;
    c->fov = 1.5707964f;
    c->name[0] = 0;
}

// Makes sure the default and "house" cameras exist.
void InitDefaultNamedCams(void) {
    NamedCam* c;
    ResetCam(&lbl_8049FE98);
    lbl_8049FE98.valid = 1;
    if (!lbl_8055F598) {
        int n = gNamedCamCount;
        c = &gNamedCams[n];
        ResetCam(c);
        gNamedCamCount = n + 1;
        lbl_8055F598 = c;
        c->valid = 1;
        sprintf(c->name, lbl_8055C638, c, n);
    }
    c = lbl_8055F59C;
    if (!c) {
        int n = gNamedCamCount;
        c = &gNamedCams[n];
        lbl_8055F59C = c;
        gNamedCamCount = n + 1;
        c->valid = 1;
    }
    c->fov = DegToRad(85.0f);
    strcpy(lbl_8055F59C->name, "house");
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
// PROVISIONAL: helper name/signature and the caller's workspace ownership are
// inferred from the matching compiler output; the original source boundary is
// unproven. Every argument is an existing live value or camera scratch object.
// The scoped inline budget preserves expansion of this helper's nested inlines.
#pragma push
#pragma inline_max_size(1024)
static inline void BlendNamedCam(
    CamRec* c,
    int slot,
    f32& tf,
    CamPose& blend,
    CamPose& frame,
    Mat3& swingRot,
    Vec3& swing,
    Vec3& tilt,
    CamVec3& back) {
    CamVec3 offset;
    Mat3 tiltRot;
    u8 own;
    gReturnCamRecords[slot].target = gReturnCamRecords[slot].nextTarget;
    gReturnCamRecords[slot].mode = gReturnCamRecords[slot].nextMode;
    gReturnCamRecords[slot].car = GetRaceCarRec(gReturnCamRecords[slot].target);
    own = 0;
    fn_8026A51C(&gReturnCamRecords[slot], &own, slot);
    if (fn_801B89F8()) {
        GetTipsCamera((RMtx*)&c->pose, &c->fov);
        return;
    }
    f32 e = Ease(Clamp01(GetCamTransitionProgress(slot)));
    frame.origin.x = c->carFrame.origin.x;
    frame.origin.y = c->carFrame.origin.y;
    frame.origin.z = c->carFrame.origin.z;
    const struct { f32 value; } yawState = { Atan2F(c->carFrame.basis[2].x, c->carFrame.basis[2].z) };
    Mat3* rot = &frame.Mat();
    f32 cy = CosF(yawState.value);
    f32 sy = SinF(yawState.value);
    frame.basis[0].x = cy;
    frame.basis[0].y = 0.0f;
    frame.basis[0].z = -sy;
    frame.basis[1].x = 0.0f;
    frame.basis[1].y = 1.0f;
    frame.basis[1].z = 0.0f;
    frame.basis[2].x = sy;
    frame.basis[2].y = 0.0f;
    frame.basis[2].z = cy;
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
    MulVec(&offset, &back, &frame);
    frame.origin.x += offset.x;
    frame.origin.y += offset.y;
    frame.origin.z += offset.z;
    CamVec3* vel = (CamVec3*)&c->car->vel;
    f32 pitch = vel->y / MaxFRev(PSVECMag(vel), 1.0f);
    if (c->car->airborne == 0 && vel->y < 0.0f) {
        f32 k = MaxFRev(0.0f, MinF(1.0f, InvLerp(pitch, 0.0f, -(c->carFrame.origin.y - GetGroundHeightNoHint(c->carFrame.origin.x, c->carFrame.origin.z)) / vel->y)));
        pitch = Lerp(1.25f, 0.25f, k);
    }
    f32 s = lbl_804A15C0[slot];
    s = Lerp(s, pitch, 0.1f);
    lbl_804A15C0[slot] = s;
    frame.origin.y += 0.65f * (8.0f * s);
    frame.origin.y = MaxF(frame.origin.y, GetGroundHeightNoHint(frame.origin.x, frame.origin.z) + 4.0f);
    CalculateCameraMatrix((RMtx*)&frame, frame.origin, c->carFrame.origin, RVec3(0.0f, 1.0f, 0.0f));
    tf = DegToRad(60.0f);
    InterpolateCameraMatrix((RMtx*)&blend, (const RMtx*)&gReturnCamRecords[slot].pose, (const RMtx*)&frame, e);
    f32 fov = Lerp(gReturnCamRecords[slot].fov, tf, e);
    if (GetPhysViewCount() == 2) {
        fov = 2.0f * (f32)atan(Lerp(1.0f, 0.65f, e) * (f32)tan(fov / 2.0f));
    }
    c->pose = blend;
    c->fov = fov;

}

void CalculateNamedCameraBlend(CamRec* c, int slot) {
    f32 tf;
    CamPose blend;
    CamPose frame;
    Mat3 swingRot;
    Vec3 swing;
    Vec3 tilt;
    CamVec3 back;
    BlendNamedCam(c, slot, tf, blend, frame, swingRot, swing, tilt, back);
}
#pragma pop


/* Helper name unproven: the camera-table writer is unused, so MWCC drops it but keeps its strings. */
static void NamedCamWrite(const NamedCam* c) {
    DebugPrint("table namedcam\r\n");
    DebugPrint("\tname\t%s\r\n", c->name);
    DebugPrint("\tlocation_x\t%1.3f\r\n", c->pose.origin.x);
    DebugPrint("\tlocation_y\t%1.3f\r\n", c->pose.origin.y);
    DebugPrint("\tlocation_z\t%1.3f\r\n", c->pose.origin.z);
    DebugPrint("\tbasis_x_x\t%1.3f\r\n", c->pose.basis[0].x);
    DebugPrint("\tbasis_x_y\t%1.3f\r\n", c->pose.basis[0].y);
    DebugPrint("\tbasis_x_z\t%1.3f\r\n", c->pose.basis[0].z);
    DebugPrint("\tbasis_y_x\t%1.3f\r\n", c->pose.basis[1].x);
    DebugPrint("\tbasis_y_y\t%1.3f\r\n", c->pose.basis[1].y);
    DebugPrint("\tbasis_y_z\t%1.3f\r\n", c->pose.basis[1].z);
    DebugPrint("\tbasis_z_x\t%1.3f\r\n", c->pose.basis[2].x);
    DebugPrint("\tbasis_z_y\t%1.3f\r\n", c->pose.basis[2].y);
    DebugPrint("\tbasis_z_z\t%1.3f\r\n", c->pose.basis[2].z);
    DebugPrint("\tfov\t%1.3f\r\n", c->fov);
}

void LoadCameraPose(NamedCam* c, CamReader* r, int n) {
    c->pose.origin.x = r->GetFloat("location_x");
    c->pose.origin.y = r->GetFloat("location_y");
    c->pose.origin.z = r->GetFloat("location_z");
    c->pose.basis[0].x = r->GetFloat("basis_x_x");
    c->pose.basis[0].y = r->GetFloat("basis_x_y");
    c->pose.basis[0].z = r->GetFloat("basis_x_z");
    c->pose.basis[1].x = r->GetFloat("basis_y_x");
    c->pose.basis[1].y = r->GetFloat("basis_y_y");
    c->pose.basis[1].z = r->GetFloat("basis_y_z");
    c->pose.basis[2].x = r->GetFloat("basis_z_x");
    c->pose.basis[2].y = r->GetFloat("basis_z_y");
    c->pose.basis[2].z = r->GetFloat("basis_z_z");
    c->fov = r->GetFloat("fov");
    strncpy(c->name, r->GetString("name", ""), 0x10);
    c->valid = 1;
}

}  // extern "C"

// Named camera offset (.rodata), defined after its user.
extern const CamOffset lbl_802FA818 = {{-3.2f, 3.5f, 9.1f}, {13.4f, 158.2f, -22.8f}, 42.3f};
