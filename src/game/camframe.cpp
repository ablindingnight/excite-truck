// Camera frames (0x8026E22C-0x8026E870): blending two frames (orientation through quaternion slerp,
// position linearly) and building a frame looking from one point at another. Names are guesses.
// Main functions: InterpolateCameraMatrix, AimCamera. Used by the camera code (cammgr, camstate, cscript).
#include "game/quat.h"
#include "game/matrixutil.h"
#include "game/common.h"
#include "game/vec3_inl.h"


#include "game/moduletag.h"
#include "game/rvec.h"
#include "game/camblend.h"
#include <revolution/MTX/vec.h>
#include "game/mathutil.h"
#include <math.h>



// The camera record (cammgr/namedcam): game/camrec.h's CamRec (its pose at 0x58).
#include "game/camrec.h"



extern "C" {


void InterpolateCameraMatrix(ValMatrix* out, const ValMatrix* a, const ValMatrix* b, f32 t) {
    Quat qa;
    Quat qb;
    Quat q;
    RVec3 pos;
    MtxToQuat(a->rot, &qa);
    MtxToQuat(b->rot, &qb);
    QuatSlerp(&q, &qa, &qb, t);
    WriteQuaternionMatrix(out->rot, &q);
    pos.Set(Lerp(a->pos.x, b->pos.x, t), Lerp(a->pos.y, b->pos.y, t), Lerp(a->pos.z, b->pos.z, t));
    out->pos = pos;
}

void CalculateCameraMatrix(ValMatrix* out, const ValVec3& eye, const ValVec3& target, const ValVec3& up) {
    RVec3 d;
    out->pos = eye;
    d.x = target.x - eye.x;
    d.y = target.y - eye.y;
    d.z = target.z - eye.z;
    out->rot.Identity();
    if (GetVec3SquaredLength(d) < 1.0f) {
        return;
    }
    if (FAbs(d.x) < 0.01f && FAbs(d.z) < 0.01f) {
        return;
    }
    out->rot.z = d;
    OrthonormalizeBasis(out->rot, up);
}

void AimCamera(const ValVec3& eye, const ValVec3& target, CamRec* cam, const ValVec3& up) {
    CalculateCameraMatrix(&cam->pose, eye, target, up);
}

}  // extern "C"

