#ifndef GAME_QUAT_H
#define GAME_QUAT_H
// A quaternion (quat.cpp's routines; camframe, drone and path interpolate with them). Plain data.
#include "game/common.h"
#include "game/rmtx.h"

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

// Quaternion rotation shared by recorded paths and network-car poses.
static inline void ToMatrix(RMtx* m, const Quat& q) {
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
static inline void WriteQuaternionMatrix(Mat3& m, const Quat* q) {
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
    m.x.x = 1.0f - (yy + zz);
    m.y.x = xy - wz;
    m.z.x = xz + wy;
    m.x.y = xy + wz;
    m.y.y = 1.0f - (xx + zz);
    m.z.y = yz - wx;
    m.x.z = xz - wy;
    m.y.z = yz + wx;
    m.z.z = 1.0f - (xx + yy);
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

#endif
