#ifndef GAME_MVEC4_H
#define GAME_MVEC4_H
// A 4-float vector (masslist, mlist and cardyn's mass-point lists).
#include "game/common.h"
#include "game/valvec3.h"
#include "game/floatval.h"

// w is left unset by the default and three-argument constructors (the game copies it unwritten, e.g. in
// BlendCarContact). On the console that is a stack leftover; on the PC it can be any bit pattern (NaN). The PC build
// zeroes it so the solver's fourth lanes are deterministic.
struct MVec4 : ValVec3 {
#ifdef __MWERKS__
    // Leaves all four lanes unset for local Wii vectors. The PC constructor initializes w to zero.
    MVec4(void) {}
#else
    MVec4(void) { w = 0.0f; }
#endif
    // Sets x, y and z (assigning a ValVec3 uses it too). w is left unset on Wii and zeroed on PC.
    MVec4(f32 x_, f32 y_, f32 z_) {  // w left unset (PC: zero, see above)
        x = x_;
        y = y_;
        z = z_;
#ifndef __MWERKS__
        w = 0.0f;
#endif
    }
    // Sets x, y, z and w from the four arguments on both Wii and PC.
    MVec4(f32 x_, f32 y_, f32 z_, f32 w_) {
        x = x_;
        y = y_;
        z = z_;
        w = w_;
    }
    // Assigns a temporary built from x, y and z. Its fourth lane is unset on Wii and zero on PC.
    MVec4& operator=(const ValVec3& v) { return *this = MVec4(v.x, v.y, v.z); }  // w as in the constructor
    // Returns a const FloatVal containing a copy of w, so conversions leave the vector unchanged.
    const FloatVal W(void) const { return FloatVal(w); }
    f32 w;
};

#endif
