#ifndef GAME_ROTVEC_H
#define GAME_ROTVEC_H
// The rotation of |v| radians about v (Rodrigues' formula), identity for a tiny angle. The physics step, the
// cameras, the interludes, the network packets and the rider's bones all build their rotations with it.
// Names unproven.
#include <revolution/MTX/vec.h>
#include "game/rmtx.h"
#include "game/mathutil.h"
extern "C" {
double cos(double x);
double sin(double x);
double atan2(double y, double x);
}

inline f32 SinF(f32 x) { return (f32)sin(x); }
inline f32 CosF(f32 x) { return (f32)cos(x); }
// Four units carried identical copies (namedcam, carmodel, xraysusp, trackmap).
inline f32 Atan2F(f32 y, f32 x) { return (f32)atan2(y, x); }

inline f32 Length(const Vec& v) { return PSVECMag(&v); }
inline void SetRotVec(RMat33& m, const Vec& v) {
    f32 angle = Length(v);
    if (angle > 0.0001f) {
        f32 inv = 1.0f / angle;
        f32 x = inv * v.x;
        f32 y = inv * v.y;
        f32 z = inv * v.z;
        f32 s = SinF(angle);
        f32 c = CosF(angle);
        f32 t = 1.0f - c;
        m.x.Set(c + t * Sq(x), y * (t * x) + s * z, z * (t * x) - s * y);
        m.y.Set(y * (t * x) - s * z, c + t * Sq(y), z * (t * y) + s * x);
        m.z.Set(z * (t * x) + s * y, z * (t * y) - s * x, c + t * Sq(z));
    } else {
        m.x.Set(1.0f, 0.0f, 0.0f);
        m.y.Set(0.0f, 1.0f, 0.0f);
        m.z.Set(0.0f, 0.0f, 1.0f);
    }
}
// The same through a pointer.
inline void SetRotVec(Mat3* m, const Vec& v) { SetRotVec(*m, v); }

#endif
