#ifndef GAME_RVEC4_H
#define GAME_RVEC4_H

#include "game/valvec4.h"
#include "game/gvec4.h"

// A constructed four-component value (animation keys and world/body solver records).
// The default and three-component constructors leave w unspecified.
struct RVec4 : ValVec4 {
    // Leaves all lanes unset. CalcMList, unused without track.grf, fills only x, y and z for an empty debug draw.
    RVec4(void) {}
    // Sets x, y and z, leaving w unwritten. Both uses feed only the empty DebugDrawMListBox.
    RVec4(f32 a, f32 b, f32 c) {
        x = a;
        y = b;
        z = c;
    }
    // Unused four-argument overload. Stores all four components in x, y, z, w order.
    RVec4(f32 a, f32 b, f32 c, f32 d) {
        x = a;
        y = b;
        z = c;
        w = d;
    }
    // Copy the game-side lanes back to a solver record.
    RVec4& operator=(GVec4 v) {
        x = v.x;
        y = v.y;
        z = v.z;
        w = v.w;
        return *this;
    }
    // Unused conversion from ValVec3. Copies x, y and z and leaves w unwritten.
    RVec4(const ValVec3& v) {
        x = v.x;
        y = v.y;
        z = v.z;
    }
};

#endif
