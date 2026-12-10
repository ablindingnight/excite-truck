// Camera frames (0x8026E22C-0x8026E870): blending two frames (orientation through quaternion slerp,
// position linearly) and building a frame looking from one point at another. Names are guesses.
// Main functions: InterpolateCameraMatrix, AimCamera. Used by the camera code (cammgr, camstate, cscript).
#include "game/common.h"
#include "game/moduletag.h"
#include "game/rvec.h"
#include "game/camblend.h"
#include <revolution/MTX/vec.h>
#include "game/mathutil.h"
#include <math.h>


// CfVec: rvec.h's RVec3.
#include "game/quat.h"

// The camera record (cammgr/namedcam): game/camrec.h's CamRec (its pose at 0x58).
#include "game/camrec.h"

extern "C" {
void QuatSlerp(Quat* out, Quat* a, Quat* b, f32 t);  // slerp
}


static inline void MtxToQuatAxis(f32 (*m)[3], Quat* q) {
    f32* v = &q->x;
    int i = 0;
    if (m[1][1] > m[0][0]) {
        i = 1;
    }
    if (m[2][2] > m[i][i]) {
        i = 2;
    }
    int j = (i + 1) % 3;
    int k = (j + 1) % 3;
    f32 s = sqrt(m[i][i] - (m[j][j] + m[k][k]) + 1.0f);
    v[i] = 0.5f * s;
    s = 0.5f / s;
    q->w = (m[j][k] - m[k][j]) * s;
    v[j] = (m[i][j] + m[j][i]) * s;
    v[k] = (m[i][k] + m[k][i]) * s;
}

static inline void MtxToQuat(const ValMatrix* f, Quat* q) {
    const f32(*m)[3] = (const f32(*)[3])f;
    f32 tr = f->basis.x.x + f->basis.y.y + f->basis.z.z;
    if (tr > 0.0f) {
        f32 s = sqrt(tr + 1.0f);
        q->w = 0.5f * s;
        s = 0.5f / s;
        q->x = (m[1][2] - m[2][1]) * s;
        q->y = (m[2][0] - m[0][2]) * s;
        q->z = (m[0][1] - m[1][0]) * s;
    } else {
        MtxToQuatAxis((f32(*)[3])f, q);
    }
}

// The rotation of a unit quaternion.
static inline void QuatToMtx(ValMatrix* f, const Quat* q) {
    f32(*m)[3] = (f32(*)[3])f;
    f32 x2 = q->x + q->x;
    f32 y2 = q->y + q->y;
    f32 z2 = q->z + q->z;
    f32 xx = q->x * x2;
    f32 yy = q->y * y2;
    f32 zz = q->z * z2;
    f32 wx = q->w * x2;
    f32 wy = q->w * y2;
    f32 xz = q->x * z2;
    f32 yz = q->y * z2;
    f32 wz = q->w * z2;
    f32 xy = q->x * y2;
    m[0][0] = 1.0f - (yy + zz);
    m[1][1] = 1.0f - (xx + zz);
    m[2][0] = xz + wy;
    m[2][1] = yz - wx;
    m[1][0] = xy - wz;
    m[0][1] = xy + wz;
    m[0][2] = xz - wy;
    m[1][2] = yz + wx;
    m[2][2] = 1.0f - (xx + yy);
}


extern "C" {


void InterpolateCameraMatrix(ValMatrix* out, const ValMatrix* a, const ValMatrix* b, f32 t) {
    Quat qa;
    Quat qb;
    Quat q;
    RVec3 pos;
    MtxToQuat(a, &qa);
    MtxToQuat(b, &qb);
    QuatSlerp(&q, &qa, &qb, t);
    QuatToMtx(out, &q);
    pos.Set(Lerp(a->origin.x, b->origin.x, t), Lerp(a->origin.y, b->origin.y, t), Lerp(a->origin.z, b->origin.z, t));
    out->origin = pos;
}

void CalculateCameraMatrix(ValMatrix* out, const ValVec3& eye, const ValVec3& target, const ValVec3& up) {
    RVec3 d;
    RVec3 fwd;
    RVec3 upv;
    out->origin = eye;
    d.x = target.x - eye.x;
    d.y = target.y - eye.y;
    d.z = target.z - eye.z;
    out->basis.Identity();
    if (PSVECDotProduct(&d, &d) < 1.0f) {
        return;
    }
    if (FAbs(d.x) < 0.01f && FAbs(d.z) < 0.01f) {
        return;
    }
    out->basis.z = d;
    PSVECCrossProduct(&up, &out->basis.z, &out->basis.x);
    PSVECCrossProduct(&out->basis.z, &out->basis.x, &out->basis.y);
    RVec3 right;
    right.Set(out->basis.x.x, out->basis.x.y, out->basis.x.z);
    fwd.Set(out->basis.z.x, out->basis.z.y, out->basis.z.z);
    PSVECCrossProduct(&fwd, &right, &upv);
    PSVECNormalize(&right, &right);
    PSVECNormalize(&upv, &upv);
    PSVECCrossProduct(&right, &upv, &fwd);
    out->basis.x = right;
    out->basis.y = upv;
    out->basis.z = fwd;
}

void AimCamera(const ValVec3& eye, const ValVec3& target, CamRec* cam, const ValVec3& up) {
    CalculateCameraMatrix(&cam->pose, eye, target, up);
}

}  // extern "C"

