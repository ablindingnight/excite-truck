// Quaternion slerp. Names are guesses.
// Also copy, scale and add. Called from: camframe, namedcam, interlude, drone, artanim, blimpcam, netcar.
#include "game/common.h"
#include "game/moduletag.h"

#include <math.h>


#include "game/quat.h"
#include "game/mathutil.h"

// Spherical interpolation from a (t = 0) to b (t = 1), normalized. When their dot product is negative it negates a in
// place to take the short way round; when a and b are almost the same it returns a.
void QuatSlerp(Quat* out, const Quat* a, const Quat* b, f32 t) {
    f32 cosom = a->w * b->w + a->x * b->x + a->y * b->y + a->z * b->z;
    if (cosom < 0.0f) {
        cosom = -cosom;
        // Negates source quaternion a in place to take the shortest arc despite its const parameter.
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
