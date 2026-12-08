// Camera manager (0x80265DD8-0x8026A600): the per-player camera records, camera type dispatch
// ("Unrecognized camera type (%d) (id=%d)", "Physcam: get_camera_frame: ..."), crash and cheer sound
// cues ("crash_vol", "cheer3.sfx") and the per-slot shake levels. Written against raw field offsets;
// the large routines and the initialiser are still stubs. Names are guesses apart from the strings.
#include "game/common.h"
#include "game/carbody.h"
#include "game/rvec.h"
#include <revolution/MTX/vec.h>
#include <string.h>
#include "game/camblend.h"
#include "game/camrec.h"
#include "game/camview.h"
#include "game/idealline.h"
#include "game/deity.h"
#include "game/centerline.h"
#include "game/math_types.h"




#include "game/sound.h"

#include "game/words12.h"
#include "game/mathutil.h"

class CenterLine;



// A position on the ideal line: the segment and how far along it.
#include "game/ilpos.h"

extern "C" {
f32 fn_80134E34(f32 dist);  // aidriver: the ideal-line look-ahead distance (a negative dist takes the default)
ILPos ConvertMetersToIdealLinePos(LineFollower* f, f32 m);  // idealline: returns the ILPos by value
void BuildFixedCameraFrame(CamPose* rec, const IdealPoint* seg, f32 t, f32 k);
}

extern CamPose gTracksideCamFrame;  // trackside camera frames
extern CamPose gFixedCameraFrame;


extern "C" {
void EventUnInstallHandler(void* cb);
void TransformPointByMtx(u8* a, f32* b, u8* c);
f32 GetRandomFloatInRange(int stream, f32 lo, f32 hi);
s32 RandomIntInRange(int stream, s32 lo, s32 hi);
int GetPhysViewCount(void);
void FreeCameraScript(void);
void fn_802733F0(void);
void ClearAudioHandle(void* p);
void ResetGroundHint(void* p);
void fn_802735F4(int i, u8 b);
int GetCameraModeFlags(int mode);
int fn_80267EE0(int mode);
int GetHumanPlayerCount(void);  // racer count
struct CamShake;
struct FunkyFov;
void ResetCamShake(CamShake* s);
void ResetFunkyFov(FunkyFov* f);
CamRec* GetCameraRecord(int i);
int fn_8026A554(s32* p);
}

// One random shake sample.
struct ShakeEntry {
    f32 x;  // offset 0x0
    f32 y;  // offset 0x4
    s32 n;  // offset 0x8
};

extern f32 lbl_8055C4C0;
extern f32 gCameraFov;

// A scratch 3x4 matrix.
#include "game/mtx34.h"

extern Mtx34 gFreeCamPose;
extern f32 gPhysicsTime;
extern f32 lbl_8055C4E0;
extern f32 lbl_8055C4E4;
extern s32 lbl_8055C4E8;
extern s32 lbl_8055C4EC;
extern s32 gScreenWidth;
extern s32 gScreenHeight;
extern ShakeEntry gCamShakeTable[];
extern GameSound* gCameraCheerSound;
extern u32 gCrashVolumeHandle;
extern s32 lbl_8055F4A0;
extern s32 lbl_8055F4A4;
extern u8 lbl_8055F4A8[8];
extern CamRec gCameraRecords[4];
extern s32 gPendingCameraOffsets[];
extern f32 lbl_80499980[];
extern u8 lbl_8055F488;
extern f32 lbl_8055F484;

// Camera shake: walks the random shake table (gCamShakeTable), easing between consecutive entries.
struct CamShake {
    s32 idx;   // offset 0x0, current table entry
    s32 acc;   // offset 0x4, time into it
    s32 last;  // offset 0x8, last clock
    f32 t;     // offset 0xC, eased fraction
    f32 x;     // offset 0x10
    f32 y;     // offset 0x14
};

// "funky_fov": on a camera cut, aim the view angle at a scaled (capped) fov, then ease toward it.
struct FunkyFov {
    s32 last;    // offset 0x0
    s32 acc;     // offset 0x4
    f32 target;  // offset 0x8
    f32 t;       // offset 0xC
};

extern "C" {

u8* InitCamShake(u8* p) {
    ResetCamShake((CamShake*)p);
    return p;
}

void ResetCamShake(CamShake* s) {
    s->idx = 0;
    s->t = s->x = s->y = 0.0f;
    s->acc = 0;
    s->last = 0;
}

void InitializeShakeEntries(void) {
    ShakeEntry* e = gCamShakeTable;
    for (int i = 0; i < 100; i++) {
        e->x = 0.017453292f * GetRandomFloatInRange(6, -lbl_8055C4E0, lbl_8055C4E0);
        e->y = 0.017453292f * GetRandomFloatInRange(6, -lbl_8055C4E4, lbl_8055C4E4);
        e->n = RandomIntInRange(6, lbl_8055C4E8, lbl_8055C4EC);
        e++;
    }
}



static inline f32 ShakeEase(f32 x) {
    if (x < -1.0f) {
        return -1.0f;
    }
    if (x > 1.0f) {
        return 1.0f;
    }
    if (x > 0.0f) {
        const f32 cubic = -2.0f * x;
        const f32 quadratic = 3.0f * x;
        return cubic * x * x + quadratic * x;
    }
    const f32 cubic = -2.0f * x;
    const f32 quadratic = 3.0f * x;
    return cubic * x * x - quadratic * x;
}

void UpdateCamShake(CamShake* s, s32 now, int paused) {
    if (paused) {
        s->last = now;
        return;
    }
    s->acc += now - s->last;
    s->last = now;
    while (s->acc > gCamShakeTable[s->idx].n) {
        s->acc -= gCamShakeTable[s->idx].n;
        s->idx = (s->idx + 1) % 100;
    }
    s->t = ShakeEase((f32)s->acc / (f32)gCamShakeTable[s->idx].n);
    ShakeEntry* a = &gCamShakeTable[s->idx];
    ShakeEntry* b = &gCamShakeTable[(s->idx + 1) % 100];
    s->x = a->x + s->t * (b->x - a->x);
    s->y = a->y + s->t * (b->y - a->y);
}


// out = from + dir * scale (0x10), lifted by |dir| * rise (0x14).
void ApplyCamShake(CamShake* s, f32* out, const f32* from, const f32* dir) {
    f32 v[3];
    f32 k = s->x;
    v[0] = dir[0] * k;
    v[1] = dir[1] * k;
    v[2] = dir[2] * k;
    v[1] += s->y * PSVECMag((const Vec*)dir);
    f32 x = from[0] + v[0];
    f32 y = from[1] + v[1];
    f32 z = from[2] + v[2];
    out[0] = x;
    out[1] = y;
    out[2] = z;
}

u8* InitFunkyFov(u8* p) {
    ResetFunkyFov((FunkyFov*)p);
    return p;
}

void ResetFunkyFov(FunkyFov* f) {
    f->acc = 0;
    f->last = 0;
    f->target = lbl_8055C4C0;
    f->t = 1.0f;
}

extern f32 gFunkyFovScale;  // funky fov scale
extern s32 gFunkyFovEaseStart;  // funky fov ease start time
extern s32 gFunkyFovEaseEnd;  // funky fov ease end time

static inline f32 ClampF(f32 x) {
    x = 1.0f < x ? 1.0f : x;
    return x > 0.0f ? x : 0.0f;
}


void UpdateFunkyFov(FunkyFov* f, s32 now, int paused, int fresh, f32 fov) {
    if (fresh) {
        f->last = now;
        f->acc = 0;
        f->target = MinF(gFunkyFovScale * fov, lbl_8055C4C0);
    }
    if (paused) {
        f->last = now;
        return;
    }
    f->acc += now - f->last;
    f->last = now;
    f32 e;
    f32 a = f->acc;
    e = gFunkyFovEaseEnd;
    f32 st = gFunkyFovEaseStart;
    f32 hi = 1.0f;
    f32 x = (a - st) / (e - st);
    x = hi < x ? hi : x;
    x = x > 0.0f ? x : 0.0f;
    f->t = ShakeEase(Lerp(0.0f, 1.0f, x));
}

extern f32 lbl_8055C4C4;

// out = from + dir * (distance to `to`, eased by the blend at 0xC).
void CalculateEasedPosition(FunkyFov* f, f32* out, const f32* from, const f32* dir, const f32* to) {
    f32 d = PSVECDistance((const Vec*)from, (const Vec*)to) - lbl_8055C4C4;
    f32 k = f->t;
    f32 t = Lerp(0.0f, d, k);
    f32 x = from[0] + dir[0] * t;
    f32 y = from[1] + dir[1] * t;
    f32 z = from[2] + dir[2] * t;
    out[0] = x;
    out[1] = y;
    out[2] = z;
}

}  // extern "C"

struct ShakeMat {
    f32 m[3][3];
};

inline f32 Dot(f32 a, f32 b, f32 c, f32 d, f32 e, f32 f);

// d = a * b
static inline void ShakeMul(ShakeMat* pd, const ShakeMat* pa, const ShakeMat* pb) {
    ShakeMat& d = *pd;
    const ShakeMat& a = *pa;
    const ShakeMat& b = *pb;
    if (pd == pa || pd == pb) {
        f32 t00 = Dot(b.m[0][0], a.m[0][0], b.m[1][0], a.m[0][1], b.m[2][0], a.m[0][2]);
        f32 t10 = Dot(b.m[0][0], a.m[1][0], b.m[1][0], a.m[1][1], b.m[2][0], a.m[1][2]);
        f32 t20 = Dot(b.m[0][0], a.m[2][0], b.m[1][0], a.m[2][1], b.m[2][0], a.m[2][2]);
        f32 t01 = Dot(b.m[0][1], a.m[0][0], b.m[1][1], a.m[0][1], b.m[2][1], a.m[0][2]);
        f32 t11 = Dot(b.m[0][1], a.m[1][0], b.m[1][1], a.m[1][1], b.m[2][1], a.m[1][2]);
        f32 t21 = Dot(b.m[0][1], a.m[2][0], b.m[1][1], a.m[2][1], b.m[2][1], a.m[2][2]);
        f32 t02 = Dot(b.m[0][2], a.m[0][0], b.m[1][2], a.m[0][1], b.m[2][2], a.m[0][2]);
        f32 t12 = Dot(b.m[0][2], a.m[1][0], b.m[1][2], a.m[1][1], b.m[2][2], a.m[1][2]);
        f32 t22 = Dot(b.m[0][2], a.m[2][0], b.m[1][2], a.m[2][1], b.m[2][2], a.m[2][2]);
        d.m[0][0] = t00;
        d.m[1][0] = t10;
        d.m[2][0] = t20;
        d.m[0][1] = t01;
        d.m[1][1] = t11;
        d.m[2][1] = t21;
        d.m[0][2] = t02;
        d.m[1][2] = t12;
        d.m[2][2] = t22;
    } else {
        d.m[0][0] = Dot(b.m[0][0], a.m[0][0], b.m[1][0], a.m[0][1], b.m[2][0], a.m[0][2]);
        d.m[1][0] = Dot(b.m[0][0], a.m[1][0], b.m[1][0], a.m[1][1], b.m[2][0], a.m[1][2]);
        d.m[2][0] = Dot(b.m[0][0], a.m[2][0], b.m[1][0], a.m[2][1], b.m[2][0], a.m[2][2]);
        d.m[0][1] = Dot(b.m[0][1], a.m[0][0], b.m[1][1], a.m[0][1], b.m[2][1], a.m[0][2]);
        d.m[1][1] = Dot(b.m[0][1], a.m[1][0], b.m[1][1], a.m[1][1], b.m[2][1], a.m[1][2]);
        d.m[2][1] = Dot(b.m[0][1], a.m[2][0], b.m[1][1], a.m[2][1], b.m[2][1], a.m[2][2]);
        d.m[0][2] = Dot(b.m[0][2], a.m[0][0], b.m[1][2], a.m[0][1], b.m[2][2], a.m[0][2]);
        d.m[1][2] = Dot(b.m[0][2], a.m[1][0], b.m[1][2], a.m[1][1], b.m[2][2], a.m[1][2]);
        d.m[2][2] = Dot(b.m[0][2], a.m[2][0], b.m[1][2], a.m[2][1], b.m[2][2], a.m[2][2]);
    }
}

// ShakeVec: rvec.h's RVec3.
extern "C" {
int fn_8026B0C0(int view);
double sin(double x);
double cos(double x);

// Rotation from the rotation vector w (axis * angle), Rodrigues' formula; identity for a tiny angle.
static inline void ShakeRot(ShakeMat* r, const RVec3& w) {
    f32 a = PSVECMag(&w);
    if (a > 0.0001f) {
        f32 c;
        f32 zz;
        f32 yy;
        f32 xx;
        f32 zDiag;
        f32 yDiag;
        f32 inv;
        f32 s;
        f32 k;
        f32 y;
        f32 x;
        f32 z;
        inv = 1.0f / a;
        x = inv * w.x;
        y = inv * w.y;
        z = inv * w.z;
        s = (f32)sin(a);
        c = (f32)cos(a);
        xx = x * x;
        yy = y * y;
        zz = z * z;
        k = 1.0f - c;
        r->m[0][0] = c + k * xx;
        r->m[0][1] = y * (k * x) + s * z;
        r->m[0][2] = z * (k * x) - s * y;
        yDiag = c + k * yy;
        r->m[1][0] = y * (k * x) - s * z;
        r->m[1][1] = yDiag;
        r->m[1][2] = z * (k * y) + s * x;
        zDiag = c + k * zz;
        r->m[2][0] = z * (k * x) + s * y;
        r->m[2][1] = z * (k * y) - s * x;
        r->m[2][2] = zDiag;
    } else {
        r->m[0][0] = 1.0f;
        r->m[0][1] = 0.0f;
        r->m[0][2] = 0.0f;
        r->m[1][0] = 0.0f;
        r->m[1][1] = 1.0f;
        r->m[1][2] = 0.0f;
        r->m[2][0] = 0.0f;
        r->m[2][1] = 0.0f;
        r->m[2][2] = 1.0f;
    }
}

struct CamTrackPos {
    IdealPoint* seg;  // offset 0x0
    f32 t;         // offset 0x4
    u8 pad8[0x4];  // offset 0x8
};

class CamRacerObj {
public:
    virtual void vf08(void);
    virtual void vf0C(void);
    virtual void vf10(void);
    virtual void vf14(void);
    virtual void vf18(void);
    virtual void vf1C(void);
    virtual u8* GetCar(void);  // 0x20
};

struct CamXZ {
    CamXZ(f32 ax, f32 az) : x(ax), z(az) {}
    f32 x, z;
};

#ifdef __MWERKS__
void fn_80136594(CamTrackPos* out, LineFollower* trk, const CamXZ* xz);  // PORT: idealline returns the ILPos by value (a by-value form here is not code-identical)
#else
// PORT: idealline's fn_80136594 returns its 12-byte ILPos by value; the PPC passes the result slot as the first
// argument (the form above), the host ABI does not (i386: hidden result pointer the callee pops). Call the by-value
// function under its C name and copy the result into the caller's slot.
struct PortILPos12 {
    u32 w[3];
};
PortILPos12 port_ro_fn_80136594(LineFollower* trk, const CamXZ* xz) __asm__("_fn_80136594");
static inline void fn_80136594(CamTrackPos* out, LineFollower* trk, const CamXZ* xz) {
    PortILPos12 r = port_ro_fn_80136594(trk, xz);
    __builtin_memcpy(out, &r, sizeof(*out) < sizeof(r) ? sizeof(*out) : sizeof(r));
}
#endif
int fn_8026A2C8(void);
CamRacerObj* GetDeityCarByIndex(int i);
extern f32 gPassByRangeSq;  // pass-by range squared
extern u8 gShakeCamPosition;   // shake position
extern u8 gShakeCamRotation;   // shake rotation
extern f32 gCamTrackLookahead;  // track distance ahead of the camera
extern f32 gCamShakeMinSpeed;  // slowest speed that shakes
extern f32 gCamShakeFullSpeed;  // speed for full shake
extern f32 gCamShakePosScale;  // position shake
extern f32 gCamShakeRotScale;  // rotation shake

// Trackside camera rumble: find the car about to pass the camera (just ahead of it along the track and
// nearest in space) and shake the camera's position and orientation by its speed and closeness.
void UpdateCameraRumble(u8* self, int paused, CamPose* pose, const f32* eye, CarBody* car) {
    if (paused) {
        return;
    }
    const f32* rp;
    IdealFollower* trk = ((DeityCar*)car->src)->Ideal();  // CarBody::src (0x270): the car's DeityCar
    CamXZ xz(pose->origin.x, pose->origin.z);
    CamTrackPos at;
    fn_80136594(&at, trk, &xz);
    f32 camDist = gCamTrackLookahead + (at.seg->dist + at.seg->len * at.t);
    int n = fn_8026A2C8();
    f32 best = gPassByRangeSq;
    CarBody* near = 0;
    for (int i = 0; i < n; i++) {
        CarBody* r = (CarBody*)GetDeityCarByIndex(i)->GetCar();
        rp = (const f32*)&r->mtx.pos;
        CamXZ rxz(rp[0], rp[2]);
        CamTrackPos rat;
        fn_80136594(&rat, trk, &rxz);
        f32 d = (rat.seg->dist + rat.seg->len * rat.t) - camDist;
        if (d < 0.0f) {
            u32 lap = trk->il.seg ? trk->il.seg->type : 3;
            d += trk->line->len[lap];
        }
        if (d * d < gPassByRangeSq) {
            f32 sq = PSVECSquareDistance((const Vec*)eye, (const Vec*)rp);
            if (sq < best) {
                best = sq;
                near = r;
            }
        }
    }
    if (near) {
        f32 a = InvLerp(gCamShakeMinSpeed, gCamShakeFullSpeed, near->f25CC);
        f32 ka = Lerp(0.0f, 1.0f, ClampF(a));
        f32 b = InvLerp(gPassByRangeSq, 0.0f, best);
        f32 k = ka * Lerp(0.0f, 1.0f, ClampF(b));
        f32 move = gCamShakePosScale * k;
        f32 turn = gCamShakeRotScale * k;
        if (gShakeCamPosition) {
            RVec3 j(GetRandomFloatInRange(6, -move, move), GetRandomFloatInRange(6, -move, move), GetRandomFloatInRange(6, -move, move));
            pose->origin.x += j.x;
            pose->origin.y += j.y;
            pose->origin.z += j.z;
        }
        if (gShakeCamRotation) {
            RVec3 w(GetRandomFloatInRange(6, -turn, turn), GetRandomFloatInRange(6, -turn, turn), GetRandomFloatInRange(6, -turn, turn));
            ShakeMat rot;
            ShakeRot(&rot, w);
            ShakeMul((ShakeMat*)&pose->Mat(), (ShakeMat*)&pose->Mat(), &rot);
        }
    }
}

void UpdateCameraPose(u8* p, const f32* w, f32 fov);
int IsPhysicsPaused(void);

// Trackside camera aimed by a rotation vector, with the same pass-by rumble as UpdateCameraRumble.
void UpdateTracksideCamera(CamRec* c, const f32* w, const f32* eye, f32 fov) {
    UpdateCameraPose((u8*)c, w, fov);
    if (IsPhysicsPaused()) {
        return;
    }
    const f32* rp;
    IdealFollower* trk = ((DeityCar*)c->car->src)->Ideal();
    CamXZ xz(c->pose.origin.x, c->pose.origin.z);
    CamTrackPos at;
    fn_80136594(&at, trk, &xz);
    f32 camDist = gCamTrackLookahead + (at.seg->dist + at.seg->len * at.t);
    int n = fn_8026A2C8();
    f32 best = gPassByRangeSq;
    CarBody* near = 0;
    for (int i = 0; i < n; i++) {
        CarBody* r = (CarBody*)GetDeityCarByIndex(i)->GetCar();
        rp = (const f32*)&r->mtx.pos;
        CamXZ rxz(rp[0], rp[2]);
        CamTrackPos rat;
        fn_80136594(&rat, trk, &rxz);
        f32 d = (rat.seg->dist + rat.seg->len * rat.t) - camDist;
        if (d < 0.0f) {
            u32 lap = trk->il.seg ? trk->il.seg->type : 3;
            d += trk->line->len[lap];
        }
        if (d * d < gPassByRangeSq) {
            f32 sq = PSVECSquareDistance((const Vec*)eye, (const Vec*)rp);
            if (sq < best) {
                best = sq;
                near = r;
            }
        }
    }
    if (near) {
        f32 a = InvLerp(gCamShakeMinSpeed, gCamShakeFullSpeed, near->f25CC);
        f32 ka = Lerp(0.0f, 1.0f, ClampF(a));
        f32 b = InvLerp(gPassByRangeSq, 0.0f, best);
        f32 k = ka * Lerp(0.0f, 1.0f, ClampF(b));
        f32 move = gCamShakePosScale * k;
        f32 turn = gCamShakeRotScale * k;
        if (gShakeCamPosition) {
            RVec3 j(GetRandomFloatInRange(6, -move, move), GetRandomFloatInRange(6, -move, move), GetRandomFloatInRange(6, -move, move));
            c->pose.origin.x += j.x;
            c->pose.origin.y += j.y;
            c->pose.origin.z += j.z;
        }
        if (gShakeCamRotation) {
            RVec3 w(GetRandomFloatInRange(6, -turn, turn), GetRandomFloatInRange(6, -turn, turn), GetRandomFloatInRange(6, -turn, turn));
            ShakeMat rot;
            ShakeRot(&rot, w);
            ShakeMul((ShakeMat*)&c->pose.Mat(), (ShakeMat*)&c->pose.Mat(), &rot);
        }
    }
}


void SetSplitScreenView(CamView* p, int idx) {
    int n = GetPhysViewCount();
    int cols = (n > 1) + 1;
    int rows = (n + cols - 1) / cols;
    int w = gScreenWidth / cols;
    int h = gScreenHeight / rows;
    p->w = w;
    p->h = h;
    p->x = w * (idx / rows);
    p->y = h * (idx % rows);
}

void SetViewClipPlanes(CamView* p) {
    f32 t = InvLerp(DegToRad(22.5f), DegToRad(67.5f), p->fov);
    f32 c = (1.0f < t) ? 1.0f : t;
    c = (c > 0.0f) ? c : 0.0f;
    f32 k = -2.5f;
    p->nearZ = 3.0f + c * k;
    p->farZ = lbl_8055F484 * (GetPhysViewCount() == 1 ? 1.0f : 0.8f);
}

// KFrame: common.h's PlainValMatrix.

static inline void KMulVec(ValVec3* out, const ValVec3* in, const PlainValMatrix* m) {
    if (out == in) {
        f32 x = Dot3(in->x, m->basis.x.x, in->y, m->basis.y.x, in->z, m->basis.z.x);
        f32 y = Dot3(in->x, m->basis.x.y, in->y, m->basis.y.y, in->z, m->basis.z.y);
        f32 z = Dot3(in->x, m->basis.x.z, in->y, m->basis.y.z, in->z, m->basis.z.z);
        out->x = x;
        out->y = y;
        out->z = z;
    } else {
        out->x = Dot3(in->x, m->basis.x.x, in->y, m->basis.y.x, in->z, m->basis.z.x);
        out->y = Dot3(in->x, m->basis.x.y, in->y, m->basis.y.y, in->z, m->basis.z.y);
        out->z = Dot3(in->x, m->basis.x.z, in->y, m->basis.y.z, in->z, m->basis.z.z);
    }
}

f32 GetGroundHeightNoHint(f32 x, f32 z);  // ground height
extern f32 gWidescreenScale;        // aspect

// Keeps the camera's near plane above the ground: lifts it by the deepest corner (not in modes 17/21).
void AdjustCameraNearPlane(CamView* p) {
    ValVec3 v;
    ValVec3 w;
    f32 nearZ = p->nearZ;
    f32 s = nearZ * p->tanHalf;
    f32 hx = s / gWidescreenScale;
    f32 hy = ((f32)p->h * s) / (f32)p->w;
    f32 lift = 0.0f;
    for (int i = 0; i < 4; i++) {
        f32 cx = (i & 1) ? hx : -hx;
        f32 cy = (i & 2) ? hy : -hy;
        v.x = cx;
        v.y = cy;
        v.z = nearZ;
        KMulVec(&w, &v, (PlainValMatrix*)p);
        w.x += p->origin.x;
        w.y += p->origin.y;
        w.z += p->origin.z;
        f32 d = GetGroundHeightNoHint(w.x, w.z) - w.y;
        lift = lift > d ? lift : d;
    }
    if (p->modeB != 0x11 && p->modeB != 0x15) {
        p->origin.y = p->origin.y + lift;
    }
}

void GetPhysicsRaceOpts(void);
void ClearNamedCamTransitions(void);
void InitFixedCameraFrame(void);
void UpdateIdealFollower(void);
void InitializeScriptNodeVariables(void);
void InitializeCameraStructures(void);
void InitCamCycles(void);
void fn_8027045C(void);
u32 AllocateVolumeHandle(const char* name);  // mixer volume handle
GameSound* CreateSound2D(const char* file, int flags);  // load a sound
void RegisterEventHandler(void* handler, int type);
int fn_8026A554(s32* p);

// Camera manager start-up: initialises the four camera records, the named/fixed cameras, the crash
/// volume handle and the cheer sound, then resets. phob's start-up passes the view count (the clamp result is built
// in r3 there); nothing here reads it.
void InitializeCameraManager(int /* nViews */) {
    GetPhysicsRaceOpts();
    CamRec* c = gCameraRecords;
    for (int i = 0; i < 4;) {
        memset(c, 0, 0x228);
        c->w0 = i++;
        c->f8 = 0.0f;
        c->fC = 0.0f;
        c->nextTarget = 0;
        c->target = 0;
        c->nextMode = 10;
        c->mode = 10;
        c->v28.x = 0.0f;
        c->v28.y = 1.0f;
        c->v28.z = 0.0f;
        c->v34.x = 0.0f;
        c->v34.y = 0.0f;
        c->v34.z = 0.0f;
        c->b138 = 1;
        c->pose.basis.x.x = 1.0f;
        c->pose.basis.x.y = 0.0f;
        c->pose.basis.x.z = 0.0f;
        c->pose.basis.y.x = 0.0f;
        c->pose.basis.y.y = 1.0f;
        c->pose.basis.y.z = 0.0f;
        c->pose.basis.z.x = 0.0f;
        c->pose.basis.z.y = 0.0f;
        c->pose.basis.z.z = 1.0f;
        c->pose.origin.x = 0.0f;
        c->pose.origin.y = 0.0f;
        c->pose.origin.z = 0.0f;
        c->lastPose = c->pose;
        c->vel.x = 0.0f;
        c->vel.y = 0.0f;
        c->vel.z = 0.0f;
        c->carVel.x = 0.0f;
        c->carVel.y = 0.0f;
        c->carVel.z = 0.0f;
        c->poseF0.basis.x.x = 1.0f;
        c->poseF0.basis.x.y = 0.0f;
        c->poseF0.basis.x.z = 0.0f;
        c->poseF0.basis.y.x = 0.0f;
        c->poseF0.basis.y.y = 1.0f;
        c->poseF0.basis.y.z = 0.0f;
        c->poseF0.basis.z.x = 0.0f;
        c->poseF0.basis.z.y = 0.0f;
        c->poseF0.basis.z.z = 1.0f;
        c->poseF0.origin.x = 0.0f;
        c->poseF0.origin.y = 0.0f;
        c->poseF0.origin.z = 0.0f;
        c->carFrame.basis.x.x = 1.0f;
        c->carFrame.basis.x.y = 0.0f;
        c->carFrame.basis.x.z = 0.0f;
        c->carFrame.basis.y.x = 0.0f;
        c->carFrame.basis.y.y = 1.0f;
        c->carFrame.basis.y.z = 0.0f;
        c->carFrame.basis.z.x = 0.0f;
        c->carFrame.basis.z.y = 0.0f;
        c->carFrame.basis.z.z = 1.0f;
        c->carFrame.origin.x = 0.0f;
        c->carFrame.origin.y = 0.0f;
        c->carFrame.origin.z = 0.0f;
        c->car = 0;
        c->lastCar = 0;
        c->w4 = 10;
        c->w1C = 10;
        c->saved.basis.x.x = 1.0f;
        c->saved.basis.x.y = 0.0f;
        c->saved.basis.x.z = 0.0f;
        c->saved.basis.y.x = 0.0f;
        c->saved.basis.y.y = 1.0f;
        c->saved.basis.y.z = 0.0f;
        c->saved.basis.z.x = 0.0f;
        c->saved.basis.z.y = 0.0f;
        c->saved.basis.z.z = 1.0f;
        c->saved.origin.x = 0.0f;
        c->saved.origin.y = 0.0f;
        c->saved.origin.z = 0.0f;
        c->f1D4 = DegToRad(67.5f);
        c++;
    }
    ClearNamedCamTransitions();
    InitFixedCameraFrame();
    UpdateIdealFollower();
    InitializeScriptNodeVariables();
    InitCamCycles();
    fn_8027045C();
    gCrashVolumeHandle = AllocateVolumeHandle("crash_vol");
    gCameraCheerSound = CreateSound2D("cheer3.sfx", 0);
    RegisterEventHandler((void*)fn_8026A554, 13);
    InitializeCameraStructures();
}

void fn_802733C8(void);
int fn_801796B4(void);
void GetCurrentNamedCamPose(u8* pose, u8* fov);
void SetVolumeClamped(u32 handle, f32 vol);
void fn_80270484(void);
void fn_80268B94(s32 v);
extern f32 lbl_8055F48C;

// Resets the four players' camera records, the shake table, the split-screen rects and the shake levels.
#pragma push
#pragma opt_lifetimes off
void InitializeCameraStructures(void) {
    fn_802733C8();
    CamRec* c = gCameraRecords;
    for (int i = 0; i < 4; i++) {
        c->f8 = 0.0f;
        c->fC = 0.0f;
        c->lastCar = 0;
        c->lastFrame = -1;
        c->b138 = 1;
        c->b139 = 1;
        c->f13C = 0.0f;
        c->eye.x = 0.0f;
        c->eye.y = 0.0f;
        c->eye.z = 0.0f;
        c->v28.x = 0.0f;
        c->v28.y = 1.0f;
        c->v28.z = 0.0f;
        c->w148 = 0;
        c->f194 = DegToRad(67.5f);
        ResetCamShake((CamShake*)&c->w160);
        ResetFunkyFov((FunkyFov*)&c->w178);
        c->f158 = -100.0f;
        c->f15C = i;
        c->f198 = 0.0f;
        c->f19C = 0.0f;
        c->w14C = -1;
        c->w150 = -1;
        if (!fn_801796B4()) {
            CamPose id;
            id.basis.x.x = 1.0f;
            id.basis.x.y = 0.0f;
            id.basis.x.z = 0.0f;
            id.basis.y.x = 0.0f;
            id.basis.y.y = 1.0f;
            id.basis.y.z = 0.0f;
            id.basis.z.x = 0.0f;
            id.basis.z.y = 0.0f;
            id.basis.z.z = 1.0f;
            id.origin.x = 0.0f;
            id.origin.y = 0.0f;
            id.origin.z = 0.0f;
            GetCurrentNamedCamPose((u8*)&c->saved, (u8*)&c->f1D4);
        }
        ResetGroundHint((u8*)&c->h1EC);
        c->prev.pose.basis.x.x = 1.0f;
        c->prev.pose.basis.x.y = 0.0f;
        c->prev.pose.basis.x.z = 0.0f;
        c->prev.pose.basis.y.x = 0.0f;
        c->prev.pose.basis.y.y = 1.0f;
        c->prev.pose.basis.y.z = 0.0f;
        c->prev.pose.basis.z.x = 0.0f;
        c->prev.pose.basis.z.y = 0.0f;
        c->prev.pose.basis.z.z = 1.0f;
        c->prev.pose.origin.x = 0.0f;
        c->prev.pose.origin.y = 0.0f;
        c->prev.pose.origin.z = 0.0f;
        c->prev.fov = 1.5707964f;
        c->prev.start = -1000.0f;
        c++;
    }
    lbl_8055F488 = 0;
    lbl_8055F48C = -999.0f;
    SetVolumeClamped(gCrashVolumeHandle, 1.0f);
    InitializeShakeEntries();
    fn_80268B94(0);
    fn_80270484();
    f32* q = lbl_80499980;
    for (int i = 0; i < 8; i++) {
        *q++ = 0.0f;
    }
}
#pragma pop

void CleanupCameraManager(void) {
    EventUnInstallHandler((void*)fn_8026A554);
    FreeCameraScript();
    fn_802733F0();
    if (gCameraCheerSound) {
        delete gCameraCheerSound;
        gCameraCheerSound = 0;
    }
    ClearAudioHandle(&gCrashVolumeHandle);
}

CamPose* GetCameraPose(int i) { return &GetCameraRecord(i)->pose; }

CamRec* GetCameraRec(int i) { return GetCameraRecord(i); }

// What the sound listener follows: the target car and this camera's pose.
struct ListenerRef {
    s32 id;     // offset 0x0
    void* mtx;  // offset 0x4
    void* vel;  // offset 0x8
};

void SetSoundListener(const ListenerRef& l, int i);
int ApplyInterludeCamera(CamView* view, int idx);
void SelectJumpCam(int target, int idx);
int GetJumpCamBlend(int target, f32* out);
CarBody* GetRaceCarRec(int car);
int IsPhysicsPaused(void);
f32 fn_801B8950(int car);
double tan(double x);
double fabs(double x);
void UpdateCameraMode(CamRec* c, u8* own, int idx);
void UpdateChaseCameraShake(CamRec* c, int idx);
extern s32 gPhysicsFrame;  // frame counter
extern f32 gPhysicsTickAlpha;  // tick alpha
extern u8 lbl_8055F480;

// Blends two camera poses float by float, like the LerpMtx helpers other files have. Name unproven.
static inline void LerpPose(CamPose* out, const CamPose* a, const CamPose* b, f32 t) {
    f32* d = (f32*)out;
    const f32* x = (const f32*)a;
    const f32* y = (const f32*)b;
    for (int i = 0; i < 12; i++) {
        *d++ = *x + t * (*y - *x);
        x++;
        y++;
    }
}

/* Helper name unproven */
static inline f32 CameraRumble(CamRec* c) {
    f32 r;
    if (!IsPhysicsPaused()) {
        if (GetJumpCamBlend(c->target, &r)) {
            return r;
        }
        int m = c->mode;
        bool chase = (m >= 0 && m < 10) || m == 0xE;
        if (chase) {
            r = fn_801B8950(c->target);
            f32 k = InvLerp(0.97f, 0.87f, (f32)__fabs(PSVECDotProduct(&c->pose.basis.z, &c->carFrame.basis.z)));
            k = (1.0f < k) ? 1.0f : k;
            k = (k > 0.0f) ? k : 0.0f;
            return r * Lerp(1.0f, 0.5f, k);
        }
    }
    return 0.0f;
}

// Per-frame camera update for player idx: run the current camera type, blend from last frame's pose by the
// tick alpha, and fill the view (pose, fov, rumble, flags). The shake levels decay unless paused.
void UpdateCameraTracking(CamView* view, int idx) {
    SetSplitScreenView(view, idx);
    if (ApplyInterludeCamera(view, idx)) {
        SetViewClipPlanes(view);
        return;
    }
    CamRec* c = GetCameraRecord(idx);
    c->f1A0 = -1.0f;
    SelectJumpCam(c->target, idx);
    if (gPhysicsFrame != c->lastFrame) {
        c->lastPose = c->pose;
        c->lastFrame = gPhysicsFrame;
    }
    if (c->nextMode < 0 || c->nextMode >= 0x22) {
        c->nextMode = 4;
    }
    view->modeA = c->w1C;
    lbl_8055F480 = 0;
    c->target = c->nextTarget;
    c->mode = c->nextMode;
    c->fov = DegToRad(97.5f);
    c->car = GetRaceCarRec(c->target);
    f32 pos[3];
    pos[0] = c->pose.origin.x;
    pos[1] = c->pose.origin.y;
    pos[2] = c->pose.origin.z;
    u8 own = 0;
    int flags;
    if (c->car) {
        UpdateCameraMode(c, &own, idx);
        flags = fn_80267EE0(c->mode);
        if (c->car->f260C) {
            flags |= 0x20;
        }
    } else {
        flags = fn_80267EE0(c->mode);
    }
    UpdateChaseCameraShake(c, idx);
    ListenerRef l = {c->target, &c->pose, &c->vel};
    SetSoundListener(l, idx);
    if (c->mode != 0x11) {
        CamPose blend;
        LerpPose(&blend, &c->lastPose, &c->pose, gPhysicsTickAlpha);
        *(CamPose*)view = blend;
    } else {
        *(CamPose*)view = c->pose;
    }
    view->fov = c->fov;
    view->tanHalf = tan(0.5f * c->fov);
    view->rumble = CameraRumble(c);
    view->f54 = c->f1A0;
    if (c->b138) {
        flags |= 0x10;
    }
    c->b138 = 0;
    c->b139 = 0;
    view->modeB = c->mode;
    view->car = c->target;
    view->flags = flags;
    if (own) {
        view->carId = c->h1EC;
    } else {
        view->carId = c->car->hint[0];
    }
    if (!IsPhysicsPaused()) {
        for (int i = 0; i < 8; i++) {
            f32 v = lbl_80499980[i] - 0.016683351f;
            lbl_80499980[i] = (0.0f > v) ? 0.0f : v;
        }
    }
    SetViewClipPlanes(view);
    AdjustCameraNearPlane(view);
}

void SetCameraShake(u32 id, f32 strength) {
    f32 now = gPhysicsTime;
    for (int i = 0; i < 4; i++) {
        CamRec* c = GetCameraRecord(i);
        if ((u32)c->car == id && strength > c->f154 * (1.0f - (now - c->f158) / 0.5f)) {
            c->f158 = now;
            c->f154 = strength;
            return;
        }
    }
}

int fn_80267EE0(int mode) { return GetCameraModeFlags(mode); }

CamRec* GetCameraRecord(int i) { return &gCameraRecords[i]; }

}  // extern "C"
int IsEscapeMenuActive(void);
extern "C" {
u32 GetMilliseconds(void);
void ResumePhysics(void);
void ApplyEulerAngles(Mat3* out, const f32* euler);
extern f32 lbl_8055F48C;        // crash start time

// Crash camera: for three seconds after a crash, fade the crash volume out and back in (the cheer the
// other way) and swing the camera once round a pivot ahead of it; then restore the volume and resume.
void HandleCrashCameraEffect(CamRec* c) {
    f32 t = 0.001f * (f32)(s32)GetMilliseconds() - lbl_8055F48C;
    if (t > 3.0f) {
        lbl_8055F488 = 0;
        lbl_8055F48C = -999.0f;
        SetVolumeClamped(gCrashVolumeHandle, 1.0f);
        if (!IsEscapeMenuActive()) {
            ResumePhysics();
        }
        return;
    }
    f32 vol;
    f32 ang;
    f32 u = t / 3.0f;
    vol = 0.0f;
    if (t < 0.5f) {
        f32 fadeIn = t / 0.5f;
        vol = Lerp(1.0f, 0.0f, fadeIn);
    } else if (t > 2.5f) {
        f32 fadeOut = InvLerp(2.5f, 3.0f, t);
        vol = Lerp(0.0f, 1.0f, fadeOut);
    }
    SetVolumeClamped(gCrashVolumeHandle, vol);
    gCameraCheerSound->SetVolume(1.0f - vol);
    f32 ease = ShakeEase(u);
    ang = DegToRad(Lerp(0.0f, 360.0f, ease));
    CamPose cam;
    CamPose car;
    cam = c->pose;
    car = c->carFrame;
    f32 dist = PSVECDistance(&car.origin, &cam.origin);
    CamPose f;
    f = cam;
    f.origin.x += f.basis.z.x * dist;
    f.origin.y += f.basis.z.y * dist;
    f.origin.z += f.basis.z.z * dist;
    f32 euler[3];
    euler[0] = 0.0f;
    euler[1] = ang;
    euler[2] = 0.0f;
    Mat3 rot;
    ApplyEulerAngles(&rot, euler);
    Mat3Mul(&f.Mat(), &f.Mat(), &rot);
    f32 back = -dist;
    f.origin.x += f.basis.z.x * back;
    f.origin.y += f.basis.z.y * back;
    f.origin.z += f.basis.z.z * back;
    c->pose = f;
}

void ApplyFreeCamPose(CamRec* c) {
    if (c->b138) {
        // An int counter against the unsigned array size: IRO leaves the loop, the backend unrolls it and keeps the
        // stores in source order (FACTS BACKEND-UNROLL-KEEPS-WHOLE-OBJECT-ALIAS), as retail.
        for (int i = 0; i < sizeof(gFreeCamPose.m) / sizeof(gFreeCamPose.m[0]); i++) {
            gFreeCamPose.m[i][0] = 1.0f;
            gFreeCamPose.m[i][1] = 0.0f;
            gFreeCamPose.m[i][2] = 0.0f;
            gFreeCamPose.m[i][3] = 0.0f;
        }
    }
    TransformPointByMtx((u8*)&c->pose.origin, &gFreeCamPose.m[2][1], (u8*)&c->carFrame);
    Mat3Mul((Mat3*)&c->pose, (Mat3*)&gFreeCamPose, (Mat3*)&c->carFrame);
    c->fov = gCameraFov;
}

int GetGroundAt(void* ground, ValVec3* p, ValVec3* n, s32* hit);
extern f32 gCamMountBlendTime;  // mount blend time (aim, up, fov)
extern f32 gCamMountPosBlendTime;  // mount blend time (position)

}  // extern "C"

// A fixed camera mount: offset and look point in the car frame, field of view, enabled.
struct CamMount {
    f32 off[3];  // offset 0x0
    f32 look[3]; // offset 0xC
    f32 fov;     // offset 0x18
    u8 on;       // offset 0x1C
};

ModuleTag lbl_8055F470;
u32 lbl_8055F478 = ARGB(0xFF, 0xFF, 0, 0);
f32 gCameraFov = DegToRad(82.5f);  // default field of view
u8 lbl_8055F480;
f32 lbl_8055F484;
u8 lbl_8055F488;
f32 lbl_8055F48C;
GameSound* gCameraCheerSound;
u32 gCrashVolumeHandle;
u8 gShakeCamPosition;
Mtx34 gFreeCamPose;
CamRec gCameraRecords[4];
CamPose gFixedCameraFrame;
CamPose gTracksideCamFrame;
f32 lbl_80499980[8];
ShakeEntry gCamShakeTable[100];
s32 gPendingCameraOffsets[4];
f32 gPassByRangeSq = Sq(30.0f);
s32 lbl_8055F4A0;
s32 lbl_8055F4A4;
u8 lbl_8055F4A8[8];
extern const CamMount lbl_803467E8[3] = {
    {{0.0f, 0.7f, 0.0f}, {0.0f, 0.8f, 9.0f}, DegToRad(42.5f), 1},
    {{0.0f, -0.5f, -30.5f}, {0.0f, 2.1f, 1.0f}, DegToRad(55.0f), 1},
    {{0.1f, 1.1f, -0.2f}, {-9.5f, 2.5f, 4.2f}, DegToRad(60.0f), 0},
};

extern "C" {
// Mount camera points averaged over the ideal-line frames: two points in the frame, and its up vector.
struct MountView {
    ValVec3 a;   // offset 0x0
    ValVec3 b;   // offset 0xC
    ValVec3 up;  // offset 0x18
};

// Fixed mount camera on the ideal line: for the current and the next mount, place both mount points in
// the line's frame (an average of two samples), then blend from one mount to the other over time.

// A vector built from three values: the arguments evaluate right to left, so z loads first.
// KV3: rvec.h's RVec3.
// Helper name unproven: arguments read right to left, stores go x, y, z.
static inline void SetM3(f32* o, f32 x, f32 y, f32 z) {
    o[0] = x;
    o[1] = y;
    o[2] = z;
}


void UpdateIdealLineCamera(CamRec* c) {
    RVec3 m[2][2] = {RVec3(lbl_803467E8[lbl_8055F4A0].off[0], lbl_803467E8[lbl_8055F4A0].off[1], lbl_803467E8[lbl_8055F4A0].off[2]), RVec3(lbl_803467E8[lbl_8055F4A0].look[0], lbl_803467E8[lbl_8055F4A0].look[1], lbl_803467E8[lbl_8055F4A0].look[2]), RVec3(lbl_803467E8[lbl_8055F4A4].off[0], lbl_803467E8[lbl_8055F4A4].off[1], lbl_803467E8[lbl_8055F4A4].off[2]), RVec3(lbl_803467E8[lbl_8055F4A4].look[0], lbl_803467E8[lbl_8055F4A4].look[1], lbl_803467E8[lbl_8055F4A4].look[2])};
    MountView out[2];
    f32 zero;
    f32 t;
    f32 half = 0.5f;
    zero = 0.0f;
    int wo = 0;
    for (int i = 0; i < 2; i++, wo += sizeof(out[0])) {
        int j;
        int k;
        MountView* o = (MountView*)((u8*)out + wo);
        o->a.x = zero;
        o->a.y = zero;
        o->a.z = zero;
        o->b.x = zero;
        o->b.y = zero;
        o->b.z = zero;
        o->up.x = zero;
        o->up.y = zero;
        o->up.z = zero;
        PlainValMatrix fr[2];
        for (j = 0; j < 2; j++) {
            s32 hit;
            PlainValMatrix* r;
            IdealFollower f(0, 0);
            V2 xz;
            f.il.Pos(&xz);
            ValVec3 v;
            v.x = xz.x;
            v.y = 0.0f;
            v.z = xz.y;
            ValVec3 n;
            hit = 0;
            GetGroundAt(&lbl_8055F4A8, &v, &n, &hit);
            r = &fr[j];
            SetM3(&r->basis.z.x, f.dir.x, 0.0f, f.dir.y);
            PSVECNormalize(&r->basis.z, &r->basis.z);
            PSVECCrossProduct(&n, &r->basis.z, &r->basis.x);
            PSVECNormalize(&r->basis.x, &r->basis.x);
            PSVECCrossProduct(&r->basis.z, &r->basis.x, &r->basis.y);
            PSVECNormalize(&r->basis.y, &r->basis.y);
            r->origin = v;
        }
        RVec3 in = m[i][0];
        for (int k = 0; k < 2; k++) {
            ValVec3 res;
            KMulVec(&res, &in, &fr[k]);
            res.x += fr[k].origin.x;
            res.y += fr[k].origin.y;
            res.z += fr[k].origin.z;
            o->a.x += res.x * half;
            o->a.y += res.y * half;
            o->a.z += res.z * half;
        }
        RVec3 in2 = m[i][1];
        for (k = 0; k < 2; k++) {
            ValVec3 res2;
            KMulVec(&res2, &in2, &fr[k]);
            res2.x += fr[k].origin.x;
            res2.y += fr[k].origin.y;
            res2.z += fr[k].origin.z;
            o->b.x += res2.x * half;
            o->b.y += res2.y * half;
            o->b.z += res2.z * half;
        }
        for (k = 0; k < 2; k++) {
            f32* d = &o->up.x;
            const f32* v = &fr[k].basis.y.x;
            for (int n = 0; n < 3; n++) {
                *d++ += *v++ * half;
            }
        }
    }
    t = gPhysicsTime - c->mount.start;
    f32 ka;
    ka = lbl_803467E8[lbl_8055F4A0].on ? ShakeEase(t / gCamMountBlendTime) : t / gCamMountBlendTime;
    f32 kb;
    kb = lbl_803467E8[lbl_8055F4A0].on ? ShakeEase(t / gCamMountPosBlendTime) : t / gCamMountPosBlendTime;
    MountView* o0 = &out[0];
    MountView* o1 = &out[1];
    RVec3 bl(Lerp(o0->b.x, o1->b.x, ka), Lerp(o0->b.y, o1->b.y, ka), Lerp(o0->b.z, o1->b.z, ka));
    RVec3 al(Lerp(o0->a.x, o1->a.x, kb), Lerp(o0->a.y, o1->a.y, kb), Lerp(o0->a.z, o1->a.z, kb));
    RVec3 up(Lerp(o0->up.x, o1->up.x, ka), Lerp(o0->up.y, o1->up.y, ka), Lerp(o0->up.z, o1->up.z, ka));
    PSVECNormalize(&up, &up);
    c->fov = Lerp(lbl_803467E8[lbl_8055F4A0].fov, lbl_803467E8[lbl_8055F4A4].fov, ka);
    AimCamera(bl, al, c, up);
}

void fn_80268B94(s32 v) {
    lbl_8055F4A0 = v;
    lbl_8055F4A4 = v;
    ResetGroundHint(&lbl_8055F4A8);
}

// Mode set as a bit mask over modes 4..23 (the original tests a mask, not a switch).
#define CAM_MODE_BIT(m) (1 << ((m) - 4))

int fn_80268BA4(int mode) {
    int r = 0;
    u32 i = mode - 4;
    if (i <= 19 && ((1 << i) & (CAM_MODE_BIT(4) | CAM_MODE_BIT(5) | CAM_MODE_BIT(6) | CAM_MODE_BIT(8) | CAM_MODE_BIT(9) | CAM_MODE_BIT(23)))) {
        r = 1;
    }
    return r;
}

double sqrt(double x);
double sin(double x);
double cos(double x);
void SnapToGround(f32* pos);  // drop onto the ground

struct CamPt {
    f32 x, y;
};

static inline f32 Dot4_hm(f32 ax, f32 ay, f32 bx, f32 by) { return ax * bx + ay * by; }  /* Helper name unproven */
static inline void ScalePerpendicular(CamPt* d, f32 inv) {
    const f32 x = d->x * inv;
    d->x = d->y * inv;
    d->y = -x;
}

// Builds a fixed camera frame (rows right/up/forward + position) beside the track at path position
// (seg, t): offset sideways by the segment width, set on the ground, looking `angle` off the track.
void BuildFixedCameraFrame(CamPose* rec, const IdealPoint* seg, f32 t, f32 angle) {
    f32 inv;
    const IdealPoint* next;
    next = seg->next;
    f32 sn;
    CamPt pos;
    CamPt d;
    CamPt pt;
    pos.x = Lerp(seg->pos.x, next->pos.x, t);
    pos.y = Lerp(seg->pos.y, next->pos.y, t);
    d.x = Lerp(seg->dir.x, next->dir.x, t);
    d.y = Lerp(seg->dir.y, next->dir.y, t);
    inv = 1.0f / (f32)sqrt(Dot4_hm(d.x, d.y, d.x, d.y));
    f32 px;
    f32 c;
    f32 off;
    ScalePerpendicular(&d, inv);
    off = 0.3f * seg->width - 0.305f;
    pt.x = pos.x + d.x * off;
    pt.y = pos.y + d.y * off;
    rec->origin.y = 0.0f;
    rec->origin.x = pt.x;
    rec->origin.z = pt.y;
    SnapToGround(&rec->origin.x);
    px = d.x;
    rec->origin.y += 2.0f;
    c = (f32)cos(angle);
    sn = (f32)sin(angle);
    d.x = d.x * c - d.y * sn;
    d.y = px * sn + d.y * c;
    rec->basis.y.x = 0.0f;
    rec->basis.y.y = 1.0f;
    rec->basis.y.z = 0.0f;
    rec->basis.z.x = d.x;
    rec->basis.z.y = 0.0f;
    rec->basis.z.z = d.y;
    PSVECCrossProduct(&rec->basis.y, &rec->basis.z, &rec->basis.x);
}

void InitFixedCameraFrame(void) {
    IdealFollower f(0, 0);
    BuildFixedCameraFrame(&gFixedCameraFrame, f.line->points, 0.0f, 2.088f);
}

void UpdateIdealFollower(void) {
    IdealFollower f(0, 0);
    ILPos pos = ConvertMetersToIdealLinePos(&f, fn_80134E34(-1.0f));
    if (!pos.seg) {
        pos.seg = f.line->points;
    }
    BuildFixedCameraFrame(&gTracksideCamFrame, pos.seg, pos.t, 4.176f);
}


// One axis of the hit shake: a sine wave of the given phase plus jitter, scaled by the amplitude.
// PROVISIONAL: shared per-axis sine/jitter workspace ownership and lifetime are inferred.
static inline f32 ShakeAxisOwned(f32& sample, f32 amp, f32 phase, f32 twoPi) {
    sample = (f32)sin(phase * twoPi);
    f32 r = GetRandomFloatInRange(0, -DegToRad(3.0f), DegToRad(3.0f));
    return amp * (r + sample * DegToRad(7.0f));
}

static inline f32 ShakeAxis(f32 amp, f32 phase, f32 twoPi) {
    f32 s = (f32)sin(phase * twoPi);
    f32 r = GetRandomFloatInRange(0, -DegToRad(3.0f), DegToRad(3.0f));
    return amp * (r + s * DegToRad(7.0f));
}

// Hit shake for chase cameras: for half a second after a bump the camera wobbles about all three axes
// (a sine wave per axis plus jitter), easing out with the time since the hit.
void UpdateChaseCameraShake(CamRec* c, int idx) {
    f32 t, amp, twoPi;
    if (!fn_8026B0C0(idx) && !IsPhysicsPaused()) {
        bool chase = false;
        int m = c->mode;
        if ((m >= 0 && m < 10) || m == 0xE) {
            chase = true;
        }
        if (chase) {
            t = gPhysicsTime - c->f158;
            if (t < 0.5f) {
                amp = c->f154 * ShakeEase((0.5f - t) / 0.5f);
                if (amp > 0.05f) {
                    f32 sample;
                    twoPi = 9.0f;
                    RVec3 w(ShakeAxisOwned(sample, amp, 6.2831855f * t, twoPi), ShakeAxis(amp, 0.8f * (6.2831855f * t), twoPi),
                               ShakeAxisOwned(sample, amp, 1.2f * (6.2831855f * t), twoPi));
                    ShakeMat rot;
                    ShakeRot(&rot, w);
                    ShakeMul((ShakeMat*)&c->pose.Mat(), (ShakeMat*)&c->pose.Mat(), &rot);
                }
            }
        }
    }
}

void AdvanceCameraCycle(CamRec* c);
void CalculateCameraPoseFromCar(CamRec* c);
void fn_8027445C(CamRec* c);
void UpdateCameraFrame(CamRec* c);
void fn_802704D4(int type, CamRec* c);
int fn_8026A698(CamRec* c, int idx);
void UpdateCameraFrameFromCar(CamRec* c);
void InterpolateCameraAnimation(CamRec* c);
void UpdateChaseCameraView(CamRec* c);
void UpdateOverheadCamera(int type, CamRec* c);
void fn_8026DAA8(CamRec* c);
void RestoreSavedCameraPose(CamRec* c);
void fn_80276044(CamRec* c);
void fn_80276054(CamRec* c);
u32 GetPhysicsFlags(void);
void fn_80273490(int type, CamRec* c);
void camera_car(CamRec* c, int which);
void OrbitCameraAroundCar(CamRec* rec, f32 a, f32 b, f32 c);
void CalculateNamedCameraBlend(CamRec* c, int idx);
void PushScriptCamNode(CamRec* c);
void GamePanic(const char* fmt, ...);
int fn_80268BA4(int mode);
void ApplyFreeCamPose(CamRec* c);
void UpdateIdealLineCamera(CamRec* c);
extern f32 lbl_8055C4B0;

// Camera rumble target for a car speed: rumble per speed, capped at 1.
static inline f32 RumbleForSpeed(f32 speed) {
    f32 r = 0.030000001f * speed;
    return (1.0f < r) ? 1.0f : r;
}

// Runs camera type c->mode for one frame: follows the car's frame, flags cuts (a mode change other than
// between 4 and 25, or a new car), smooths the rumble, dispatches on the type and finally arms the hit
// shake from the car's impact speed. Sets *own for types that fill the sound pose themselves.
void UpdateCameraMode(CamRec* c, u8* own, int idx) {
    CarBody* car = c->car;
    const ValVec3* off = (const ValVec3*)&car->offset;
    c->carFrame = *(CamPose*)&car->mtx;
    c->carVel.x = car->vel.x;
    c->carVel.y = car->vel.y;
    c->carVel.z = car->vel.z;
    c->vel.x = c->carVel.x;
    c->vel.y = c->carVel.y;
    c->vel.z = c->carVel.z;
    ValVec3 d;
    KMulVec(&d, off, (const PlainValMatrix*)&c->carFrame);
    c->carFrame.origin.x += d.x;
    c->carFrame.origin.y += d.y;
    c->carFrame.origin.z += d.z;
    if (c->mode != c->w4 && !(c->mode == 4 && c->w4 == 0x19) && !(c->w4 == 4 && c->mode == 0x19)) {
        c->b138 = 1;
    }
    AdvanceCameraCycle(c);
    if (c->lastCar != c->car) {
        c->b139 = 1;
        c->lastCar = c->car;
        c->b138 = 1;
    }
    if (c->b138) {
        ResetGroundHint(&c->h1EC);
    }
    c->eye.x = c->carFrame.origin.x;
    c->eye.y = c->carFrame.origin.y;
    c->eye.z = c->carFrame.origin.z;
    if (!IsPhysicsPaused()) {
        f32 r = RumbleForSpeed(c->car->speed);
        if (!c->b138 && !c->b139) {
            c->f13C = c->f13C + 0.05f * (r - c->f13C);
        } else {
            c->f13C = r;
        }
    }
    if (!fn_8026A698(c, idx)) {
        switch (c->mode) {
        case 0:
            CalculateCameraPoseFromCar(c);
            break;
        case 1:
            fn_8027445C(c);
            break;
        case 2:
            UpdateCameraFrame(c);
            break;
        case 3:
            UpdateCameraFrameFromCar(c);
            break;
        case 0x19:
            InterpolateCameraAnimation(c);
            break;
        case 4:
        case 5:
        case 6:
        case 7:
        case 8:
        case 0x17:
            fn_802704D4(c->mode, c);
            if (lbl_8055F488) {
                HandleCrashCameraEffect(c);
            }
            break;
        case 9:
            UpdateChaseCameraView(c);
            break;
        case 0xA:
        case 0x10:
            UpdateOverheadCamera(c->mode, c);
            break;
        case 0x11:
            fn_8026DAA8(c);
            *own = 1;
            break;
        case 0x12:
            ApplyFreeCamPose(c);
            *own = 1;
            break;
        case 0x15:
        {
            RestoreSavedCameraPose(c);
            f32 zero = 0.0f;
            c->vel.x = zero;
            c->vel.y = zero;
            c->vel.z = zero;
            *own = 1;
            break;
        }
        case 0x21:
            fn_80276044(c);
            *own = 1;
            break;
        case 0x16:
            fn_80276054(c);
            break;
        case 0x18:
            if ((GetPhysicsFlags() >> 8) & 1) {
                UpdateIdealLineCamera(c);
            } else {
                fn_8027445C(c);
            }
            break;
        case 0xB:
            fn_80273490(c->mode, c);
            *own = 1;
            break;
        case 0xC:
            camera_car(c, 1);
            break;
        case 0xD:
            camera_car(c, 2);
            break;
        case 0xE:
            camera_car(c, 3);
            break;
        case 0xF:
            camera_car(c, 4);
            break;
        case 0x13:
            c->pose = gFixedCameraFrame;
            break;
        case 0x14:
            c->pose = gTracksideCamFrame;
            break;
        case 0x1A:
            OrbitCameraAroundCar(c, 8.0f, 1.6f, 0.9f);
            break;
        case 0x1E:
        {
            f32 t = 0.0f;
            f32 speed = Lerp(4.0f, 1.0f, t);
            f32 height = Lerp(300.0f, 5.0f, t);
            f32 radius = Lerp(20.0f, 5.0f, t);
            OrbitCameraAroundCar(c, radius, height, speed);
            break;
        }
        case 0x1B:
            fn_802704D4(7, c);
            break;
        case 0x1C:
            OrbitCameraAroundCar(c, 9.0f, 2.6f, 0.9f);
            break;
        case 0x1D:
            fn_802704D4(7, c);
            break;
        case 0x20:
            CalculateNamedCameraBlend(c, idx);
            break;
        default:
            GamePanic("Unrecognized camera type (%d) (id=%d)", c->mode, idx);
            break;
        }
    }
    PushScriptCamNode(c);
    c->w4 = c->mode;
    c->f194 = c->fov;
    if (fn_80268BA4(c->mode) && !c->b138 && !c->b139) {
        f32 w;
        f32 now = gPhysicsTime;
        f32 scale = 0.0014f * lbl_8055C4B0;
        f32 k = (c->prev.start - now) / ((now - 0.25f) - now);
        k = (1.0f < k) ? 1.0f : k;
        k = (k > 0.0f) ? k : 0.0f;
        w = Lerp(0.0f, 1.0f, k);
        f32 s = PSVECMag((const Vec*)&c->car->push);
        s *= scale;
        f32 value = 0.25f;
        s = (value < s) ? 0.25f : s;
        f32 bump = w * s;
        f32 curF158 = c->f158;
        f32 e = ShakeEase((0.5f - (now - curF158)) / 0.5f);
        f32 currentShake = c->f154 * e;
        if (bump > 0.04f && bump > currentShake) {
            c->f158 = now;
            c->f154 = bump;
        }
    } else {
        c->f158 = 0.0f;
        c->f154 = 0.0f;
    }
}

void CalculateCameraPoseFromCar(CamRec* c);
void fn_8027445C(CamRec* c);
void UpdateCameraFrame(CamRec* c);
void fn_802704D4(int type, CamRec* c);
void DebugPrint(const char* fmt, ...);

// Where camera type `type` would put player idx's camera right now: runs it on a copy of the record and
// returns the pose and fov, leaving the live camera alone.
void CalculateCameraPose(int idx, int type, CamPose* pose, f32* fov) {
    CamRec c = gCameraRecords[idx];
    c.w4 = 0x15;
    c.mode = type;
    c.b138 = 1;
    switch (type) {
    case 1:
        fn_8027445C(&c);
        break;
    case 0:
        CalculateCameraPoseFromCar(&c);
        break;
    case 4:
    case 5:
        fn_802704D4(type, &c);
        break;
    case 2:
        UpdateCameraFrame(&c);
        break;
    case 0xB:
    case 0x11:
        DebugPrint("Physcam: get_camera_frame: Unsupported camera to live transition to %d", type);
        break;
    }
    *pose = c.pose;
    *fov = c.fov;
}

void SetCameraNextMode(s32 a, int i, u8 b) {
    GetCameraRecord(i)->nextMode = a;
    fn_802735F4(i, b);
}

void SetCameraNextTarget(s32 a, int i) { GetCameraRecord(i)->nextTarget = a; }

s32 TakePendingCameraOffset(int i) {
    s32 v = gPendingCameraOffsets[i];
    gPendingCameraOffsets[i] = 0;
    return v;
}

void QueuePrevCameraTarget(int i) { gPendingCameraOffsets[i] = -1; }

void QueueNextCameraTarget(int i) { gPendingCameraOffsets[i] = 1; }

int fn_8026A2C8(void) { return GetHumanPlayerCount(); }

void SetSavedCameraPose(const CamPose* s, int i, f32 v) {
    CamRec* e = &gCameraRecords[i];
    e->saved = *s;
    e->f1D4 = v;
}

u32 GetCameraTarget(int i) { return GetCameraRecord(i)->target; }

u32 GetCameraMode(int i) { return GetCameraRecord(i)->mode; }

int fn_8026A38C(void) { return lbl_8055F488; }


// Starts a camera transition for the camera following `car`.
void StartCameraTransition(CarBody* car) {
    for (int i = 0; i < 4; i++) {
        CamRec* c = GetCameraRecord(i);
        if (c->car == car) {
            c->b139 = 1;
            c->b138 = 1;
            c->f13C = RumbleForSpeed(c->car->speed);
            c->f154 = 0.0f;
            c->f158 = 0.0f;
            c->prev.pose = c->pose;
            c->prev.fov = c->fov;
            c->prev.start = gPhysicsTime;
            return;
        }
    }
}

void fn_8026A49C(int idx, int type, CamPose* pose, f32* fov) { CalculateCameraPose(idx, type, pose, fov); }

void GetCameraPoseAndFov(int i, CamPose* out, f32* fov) {
    CamRec* e = &gCameraRecords[i];
    *out = e->pose;
    *fov = e->fov;
}

void fn_8026A51C(CamRec* c, u8* own, int idx) { UpdateCameraMode(c, own, idx); }

f32 fn_8026A520(int i) {
    if (i >= 0 && (u32)i < 8) {
        return lbl_80499980[i];
    }
    return 0.0f;
}

void SetCameraFarPlane(f32 v) { lbl_8055F484 = v; }

int fn_8026A554(s32* p) {
    s32 i = *p;
    if (i >= 0 && (u32)i < 8) {
        lbl_80499980[i] = 0.5f;
    }
    return 4;
}

}  // extern "C"

// Folded degree/radian constants (the initialisers are dynamic in the original, so they load these).


inline f32 Dot(f32 a, f32 b, f32 c, f32 d, f32 e, f32 f) { return e * f + (a * b + c * d); }

// .sdata2 constants the start-up code reads (0x80563CF4-0x80563D08).

// .sdata constants owned by this unit (0x8055C4B0-0x8055C4F8), in address order.
f32 lbl_8055C4B0 = 0.65f;
s32 gFunkyFovEaseStart = 1000;
s32 gFunkyFovEaseEnd = 2500;
f32 gFunkyFovScale = 3.0f;
f32 lbl_8055C4C0 = 130.0f;
f32 lbl_8055C4C4 = 30.0f;
u8 gShakeCamRotation = 1;
f32 gCamTrackLookahead = 10.0f;
f32 gCamShakeMinSpeed = 45.0f;
f32 gCamShakeFullSpeed = 46.0f;
f32 gCamShakePosScale = 0.02f;
f32 gCamShakeRotScale = 0.002f;
f32 lbl_8055C4E0 = 12.0f;
f32 lbl_8055C4E4 = 4.0f;
s32 lbl_8055C4E8 = 500;
s32 lbl_8055C4EC = 1500;
f32 gCamMountBlendTime = 4.0f;
f32 gCamMountPosBlendTime = 4.0f;


