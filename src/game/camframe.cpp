// Moves the camera between two views or aims it at a point such as the truck.
// Between fixed views the camera follows a straight line and takes the shorter turn.
// For a camera move behind the loading tips, the game starts slowly, speeds up and slows down at the end.
// When aiming, the camera stays at the requested position. If the target is less than one metre away,
// the camera faces along the world's positive Z axis with no tilt. The camera also faces that way
// if the target is less than one centimetre away along each of the two horizontal axes,
// regardless of the height difference.
// Talks to: loading, namedcam, camstate, cammgr, racerslot, cscript, blimpcam, quat.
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



// Use the same fraction of the straight path and of the turn. For a negligible turn keep the first orientation.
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

// Aim from the requested position, using the supplied up direction to set the tilt.
// Face along the world's positive Z axis with no tilt if the target is less than one metre away
// or both horizontal distances are below one centimetre. Test each axis separately, whatever the height.
void CalculateCameraMatrix(ValMatrix* out, const ValVec3& eye, const ValVec3& target, const ValVec3& up) {
    RVec3 d;
    out->pos = eye;
    SubtractVec3(&d, target, eye);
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

// Aim from the requested position and store the camera's position and orientation, even when the
// target is too close for the camera to turn toward it.
void AimCamera(const ValVec3& eye, const ValVec3& target, CamRec* cam, const ValVec3& up) {
    CalculateCameraMatrix(&cam->pose, eye, target, up);
}

