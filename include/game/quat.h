#ifndef GAME_QUAT_H
#define GAME_QUAT_H
// A quaternion (quat.cpp's routines; camframe, drone and path interpolate with them). Plain data.
#include "game/common.h"
#include "game/rmtx.h"
#include <math.h>

struct Quat {
    f32 x, y, z, w;
};

// quat.cpp's functions, as it defines them.
#ifdef __cplusplus
extern "C" {
#endif

void QuatSlerp(Quat* out, const Quat* a, const Quat* b, f32 t);

#ifdef __cplusplus
}
#endif

static inline void QuatScale(Quat* d, const Quat* s, f32 k) {
    d->x = s->x * k;
    d->y = s->y * k;
    d->z = s->z * k;
    d->w = s->w * k;
}

// Quaternion rotation shared by recorded paths and network-car poses.
static inline void ToMatrix(ValMatrix* m, const Quat& q) {
    f32 x2 = q.x + q.x;
    f32 y2 = q.y + q.y;
    f32 z2 = q.z + q.z;
    f32 xx = q.x * x2;
    f32 yy = q.y * y2;
    f32 zz = q.z * z2;
    f32 wx = q.w * x2;
    f32 yz = q.y * z2;
    f32 wy = q.w * y2;
    f32 wz = q.w * z2;
    f32 xy = q.x * y2;
    f32 xz = q.x * z2;
    m->rot.x.x = 1.0f - (yy + zz);
    m->rot.y.y = 1.0f - (xx + zz);
    m->rot.y.x = xy - wz;
    m->rot.z.x = xz + wy;
    m->rot.x.y = xy + wz;
    m->rot.z.y = yz - wx;
    m->rot.x.z = xz - wy;
    m->rot.y.z = yz + wx;
    m->rot.z.z = 1.0f - (xx + yy);
}

// The rotation of a unit quaternion written into a 3x3 matrix column by column, shared by the hermite drones
// and the art animations (name unproven).
static inline void WriteQuaternionMatrix(f32* dst, const Quat* q) {
    f32 x2 = q->x + q->x;
    f32 y2 = q->y + q->y;
    f32 z2 = q->z + q->z;
    f32 xx = q->x * x2;
    f32 yy = q->y * y2;
    f32 zz = q->z * z2;
    f32 wx = q->w * x2;
    f32 yz = q->y * z2;
    f32 wy = q->w * y2;
    f32 wz = q->w * z2;
    f32 xy = q->x * y2;
    f32 xz = q->x * z2;
    dst[0] = 1.0f - (yy + zz);
    dst[4] = 1.0f - (xx + zz);
    dst[3] = xy - wz;
    dst[6] = xz + wy;
    ++dst;
    dst[0] = xy + wz;
    dst[6] = yz - wx;
    ++dst;
    dst[0] = xz - wy;
    dst[3] = yz + wx;
    dst[6] = 1.0f - (xx + yy);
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
    f32 xz = q->x * z2;
    f32 yz = q->y * z2;
    f32 wz = q->w * z2;
    f32 xy = q->x * y2;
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
template<class Q>
static inline void LerpQ(Q* q, const Q* a, const Q* b, f32 f) {
    f32 g=1.0f-f;
    q->x=a->x*g+b->x*f;
    q->y=a->y*g+b->y*f;
    q->z=a->z*g+b->z*f;
    q->w=a->w*g+b->w*f;
}

// The sum of the diagonal (name unproven). This helper and its constness preserve MWCC code generation;
// they do not require a PC compiler to reload the diagonal.
static inline f32 MatrixTrace(const f32 (*m)[3]) { return m[0][0] + m[1][1] + m[2][2]; }

// The rotation of a matrix as a quaternion; the largest diagonal picks the axis when the trace is not positive
// (names unproven).
template <class Q> static inline void MtxToQuat(const Mat3& r, Q* q) {
    f32 (*m)[3] = (f32(*)[3])&r;
    f32 tr = MatrixTrace(m);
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

// A rotation as axis * angle (the inverse of rotvec.h's SetRotVec; names unproven).
template <class Q> static inline void QuatToRotVec(const Q& q, ValVec3* out) {
    f32 ang = acos(q.w);
    f32 sn = sin(ang);
    if ((f32)__fabs(sn) > __float_epsilon[0]) {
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

static inline void MtxToRotVec(const Mat3& r, ValVec3* out) {
    Quat q;
    MtxToQuat(r, &q);
    QuatToRotVec(q, out);
}

#endif
