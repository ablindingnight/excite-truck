// Works out which way a camera or animated picture faces between two poses.
// When the loading tips have a camera sequence, the camera turns between the views in that sequence.
// The game takes the shorter turn. The camera or animation can adjust how fast the turn progresses.
// When the adjusted progress reaches 50 percent, the camera has turned through half the angle.
// For nearly identical rotations the game keeps the starting orientation. The single-player records
// animation after a race uses this calculation too, but the artwork keeps the same orientation throughout.
// Talks to: camframe, namedcam, artanim, drone, interlude, blimpcam, netcar.
#include "game/common.h"
#include "game/moduletag.h"

#include <math.h>


#include "game/quat.h"
#include "game/mathutil.h"

// At zero progress the turn starts at the first orientation and at full progress it reaches the second.
// If the sine of the angle between the quaternions is nearly zero, the game copies the first rotation
// at every stage instead. Otherwise the game scales the result to unit length unless its squared length
// is nearly zero.
void QuatSlerp(Quat* out, const Quat* a, const Quat* b, f32 t) {
    f32 cosom = a->w * b->w + a->x * b->x + a->y * b->y + a->z * b->z;
    if (cosom < 0.0f) {
        cosom = -cosom;
        // When the dot product is negative, the game reverses all four signs in the original first rotation
        // even though that input is marked read-only. The new signs give the shorter turn without
        // changing the starting orientation.
        QuatScale((Quat*)a, a, -1.0f);
    }
    f32 sinom = sqrtf(AbsD(1.0f - Sq(cosom)));
    if (FAbs(sinom) < FLT_EPSILON) {
        *out = *a;
    } else {
        f32 omega = atan2f(sinom, cosom);
        f32 inv = 1.0f / sinom;
        f32 s0 = inv * sinf((1.0f - t) * omega);
        f32 s1 = inv * sinf(t * omega);
        Quat t0;
        Quat t1;
        QuatScale(&t0, a, s0);
        QuatScale(&t1, b, s1);
        QuatAdd(out, &t0, &t1);
        f32 len = out->w * out->w + out->z * out->z + out->y * out->y + out->x * out->x;
        if (!(FAbs(len) <= FLT_EPSILON)) {
            f32 s = 1.0f / sqrtf(len);
            out->x *= s;
            out->y *= s;
            out->z *= s;
            out->w *= s;
        }
    }
}
