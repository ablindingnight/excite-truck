#ifndef GAME_QUAT_H
#define GAME_QUAT_H
// Rotations for cameras, paths and animation.
#include "game/common.h"
#include "game/rmtx.h"
#include <math.h>

// Four floats hold a rotation. For a negative dot product, the short turn calculation reverses all four signs
// in the first quaternion itself. The new signs represent the same orientation.
struct Quat {
    // x, y, z: the rotation axis times sin(angle / 2); w: cos(angle / 2), so (0, 0, 0, 1) is no turn.
    f32 x, y, z, w;
};

// Scaling and adding rotations one component at a time.

static inline void QuatScale(Quat* d, const Quat* s, f32 k) {
    d->x = s->x * k;
    d->y = s->y * k;
    d->z = s->z * k;
    d->w = s->w * k;
}

// Adds the four quaternion components separately without normalizing the result.
static inline void QuatAdd(Quat* d, const Quat* a, const Quat* b) {
    d->x = a->x + b->x;
    d->y = a->y + b->y;
    d->z = a->z + b->z;
    d->w = a->w + b->w;
}

// Rotation in a frame basis or bone matrix.
template <class Q>
static inline void WriteQuaternionMatrix(Mat3& m, const Q* q) {
    Vec* r = &m.x;
    f32 x2 = q->x + q->x;
    f32 y2 = q->y + q->y;
    f32 z2 = q->z + q->z;
    f32 xx = q->x * x2;
    f32 yy = q->y * y2;
    f32 zz = q->z * z2;
    f32 wx = q->w * x2;
    f32 wy = q->w * y2;
    f32 wz = q->w * z2;
    f32 xy = q->x * y2;
    f32 xz = q->x * z2;
    f32 yz = q->y * z2;
    r[0].x = 1.0f - (yy + zz);
    r[1].x = xy - wz;
    r[2].x = xz + wy;
    r[0].y = xy + wz;
    r[1].y = 1.0f - (xx + zz);
    r[2].y = yz - wx;
    r[0].z = xz - wy;
    r[1].z = yz + wx;
    r[2].z = 1.0f - (xx + yy);
}

// Component-wise quaternion blend, shared by paths and skeletal animation.
template <class Q> static inline void LerpQ(Q* q, const Q* a, const Q* b, f32 f) {
    f32 g = 1.0f - f;
    q->x = a->x * g + b->x * f;
    q->y = a->y * g + b->y * f;
    q->z = a->z * g + b->z * f;
    q->w = a->w * g + b->w * f;
}

// The rotation of a matrix as a quaternion; the largest diagonal picks the axis when the trace is not positive.
template <class Q> static inline void MtxToQuat(const Mat3& r, Q* q) {
    // The classic m[i][j] form: the matrix is read through a plain float view beside the const Trace().
    f32 (*m)[3] = (f32(*)[3])&r;
    f32 tr = r.Trace();
    if (tr > 0.0f) {
        f32 s = sqrt(tr + 1.0f);
        q->w = 0.5f * s;
        s = 0.5f / s;
        q->x = (m[1][2] - m[2][1]) * s;
        q->y = (m[2][0] - m[0][2]) * s;
        q->z = (m[0][1] - m[1][0]) * s;
    } else {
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
        v[3] = (m[j][k] - m[k][j]) * s;
        v[j] = (m[i][j] + m[j][i]) * s;
        v[k] = (m[i][k] + m[k][i]) * s;
    }
}

// A rotation as axis * angle (the inverse of rotvec.h's SetRotVec).
template <class Q> static inline void QuatToRotVec(const Q& q, ValVec3* out) {
    f32 ang = acos(q.w);
    f32 sn = sin(ang);
    if ((f32)__fabs(sn) > FLT_EPSILON) {
        f32 k = 2.0f * ang / sn;
        out->x = q.x * k;
        out->y = q.y * k;
        out->z = q.z * k;
    } else {
        out->x = 0.0f;
        out->y = 0.0f;
        out->z = 0.0f;
    }
}

// Converts the rotation matrix to a quaternion and then to a rotation vector.
static inline void MtxToRotVec(const Mat3& r, ValVec3* out) {
    Quat q;
    MtxToQuat(r, &q);
    QuatToRotVec(q, out);
}

void QuatSlerp(Quat* out, const Quat* a, const Quat* b, f32 t);

#endif
