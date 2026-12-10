#ifndef GAME_VEC2_H
#define GAME_VEC2_H

#include "game/v2.h"
#include "game/valvec3.h"

// The 2D vector class of aiobst, ball, boostman and xlobj (retail 0x8016025C-0x801602B0: one empty constructor, one
// (f, f) constructor and Set, a word-copy assignment and SetXZ, all kept once, in aiobst's range, and called from
// the other units). Declared here for the units that only call those copies. aiobst.cpp, which emits them, still has
// its own full declaration (a `Pt v` member and in-class bodies): this form there scores 83% (night T2, 2026-12-09).
// The (f, f) constructor and Set have their bodies here for tedash and uianime, which build points inline.
// Name unproven.
class Vec2 : public V2 {
public:
    Vec2(void);
    Vec2(f32 a, f32 b) {
        x = a;
        y = b;
    }
    Vec2(const V2& v) { *this = (const Vec2&)v; }
    Vec2& operator=(const Vec2& v);
    void Set(f32 a, f32 b) {
        x = a;
        y = b;
    }
    void SetXZ(const ValVec3& v);
};

#endif
