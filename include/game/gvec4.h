#ifndef GAME_GVEC4_H
#define GAME_GVEC4_H
// The game-side 4-float vector that is built from a solver record (mvec4.h's MVec4).
// minworld, cardmg, carbody and masslist carried copies (MWV4, CDVec4, CVec4, MLVec4). Name unproven.
#include "game/mvec4.h"
#include "game/rvec.h"

struct GVec4 {
    GVec4(void) {}
    GVec4(f32 a, f32 b, f32 c, f32 d) { Set(a, b, c, d); }
    GVec4(const GVec4& v) { Set(v.x, v.y, v.z, v.w); }
    void Set(f32 a, f32 b, f32 c, f32 d) {
        x = a;
        y = b;
        z = c;
        w = d;
    }
    GVec4(MVec4 s) { Set(RVec3(s.x, s.y, s.z), s.W()); }
    GVec4& operator=(MVec4 s) {
        Set(s.W(), RVec3(s.x, s.y, s.z));
        return *this;
    }
    void Set(f32 w_, const RVec3& p) {
        x = p.x;
        y = p.y;
        z = p.z;
        w = w_;
    }
    void Set(const RVec3& p, const FloatVal w_) {
        x = p.x;
        y = p.y;
        z = p.z;
        w = w_;
    }
    f32& operator[](int i) { return (&x)[i]; }
    f32 x, y, z, w;
};

#endif
