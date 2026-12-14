// Camera frames (0x8026E22C-0x8026E870): blending two frames (orientation through quaternion slerp,
// position linearly) and building a frame looking from one point at another. Names are guesses.
// Main functions: InterpolateCameraMatrix, AimCamera. Used by the camera code (cammgr, camstate, cscript).
#include "game/quat.h"
#include "game/matrixutil.h"
#include "game/common.h"


#include "game/moduletag.h"
#include "game/rvec.h"
#include "game/camblend.h"
#include <revolution/MTX/vec.h>
#include "game/mathutil.h"
#include <math.h>


// CfVec: rvec.h's RVec3.


// The camera record (cammgr/namedcam): game/camrec.h's CamRec (its pose at 0x58).
#include "game/camrec.h"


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

extern "C" {


void InterpolateCameraMatrix(ValMatrix* out, const ValMatrix* a, const ValMatrix* b, f32 t) {
    Quat qa;
    Quat qb;
    Quat q;
    RVec3 pos;
    MtxToQuat(a, &qa);
    MtxToQuat(b, &qb);
    QuatSlerp(&q, &qa, &qb, t);
    WriteQuaternionMatrix(out->basis, &q);
    pos.Set(Lerp(a->origin.x, b->origin.x, t), Lerp(a->origin.y, b->origin.y, t), Lerp(a->origin.z, b->origin.z, t));
    out->origin = pos;
}

void CalculateCameraMatrix(ValMatrix* out, const ValVec3& eye, const ValVec3& target, const ValVec3& up) {
    RVec3 d;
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
    OrthonormalizeBasis(out->basis, up);
}

void AimCamera(const ValVec3& eye, const ValVec3& target, CamRec* cam, const ValVec3& up) {
    CalculateCameraMatrix(&cam->pose, eye, target, up);
}

}  // extern "C"

