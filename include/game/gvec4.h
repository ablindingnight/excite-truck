#ifndef GAME_GVEC4_H
#define GAME_GVEC4_H
// The game-side 4-float vector that is built from, and turned back into, a solver record (mvec4.h's MVec4).
// minworld and cardmg carried their own copies (MWV4, CDVec4). Name unproven.
#include "game/mvec4.h"
#include "game/rvec.h"

struct GVec4 {
    GVec4(void) {}
    GVec4(MVec4 s) { Set(RVec3(s.x, s.y, s.z), s.W()); }
    GVec4& operator=(MVec4 s) {
        Set(RVec3(s.x, s.y, s.z), s.W());
        return *this;
    }
    void Set(const RVec3& p, f32 w_) {
        x = p.x;
        y = p.y;
        z = p.z;
        w = w_;
    }
    MVec4 Sol(void) const { return MVec4(x, y, z, w); }
    f32& operator[](int i) { return (&x)[i]; }
    f32 x, y, z, w;
};

#endif
