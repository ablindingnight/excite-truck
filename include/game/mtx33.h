#ifndef GAME_MTX33_H
#define GAME_MTX33_H

#include "types.h"
#include <math.h>
#include "game/valvec3.h"

// A 3x3 rotation matrix, rows xx..xz, yx..yz, zx..zz. One declaration for every unit that names
// the elements (math_types.h's Mat3 is the indexed view). Name unproven.
struct Mtx33 {
    void SetRotX(f32 a) {
        f32 c = cos(a);
        f32 s = sin(a);
        x.x = 1.0f;
        x.y = 0.0f;
        x.z = 0.0f;
        y.x = 0.0f;
        y.y = c;
        y.z = s;
        z.x = 0.0f;
        z.y = -s;
        z.z = c;
    }
    void SetRotY(f32 a) {
        f32 c = cos(a);
        f32 s = sin(a);
        x.x = c;
        x.y = 0.0f;
        x.z = -s;
        y.x = 0.0f;
        y.y = 1.0f;
        y.z = 0.0f;
        z.x = s;
        z.y = 0.0f;
        z.z = c;
    }
    void SetRotZ(f32 a) {
        f32 c = cos(a);
        f32 s = sin(a);
        x.x = c;
        x.y = s;
        x.z = 0.0f;
        y.x = -s;
        y.y = c;
        y.z = 0.0f;
        z.x = 0.0f;
        z.y = 0.0f;
        z.z = 1.0f;
    }
    static Mtx33 RotX(f32 a) {
        Mtx33 m;
        m.SetRotX(a);
        return m;
    }
    static Mtx33 RotZ(f32 a) {
        Mtx33 m;
        m.SetRotZ(a);
        return m;
    }
    void SetEuler(f32 y, f32 x, f32 z);
    // Through row pointers, as bonemgr's code stores them (field stores schedule differently).
    void Identity(void) {
        struct Row {
            f32 x, y, z;
        };
        Row* r = (Row*)this;
        r[0].x = 1.0f;
        r[0].y = 0.0f;
        r[0].z = 0.0f;
        r[1].x = 0.0f;
        r[1].y = 1.0f;
        r[1].z = 0.0f;
        r[2].x = 0.0f;
        r[2].y = 0.0f;
        r[2].z = 1.0f;
    }
    ValVec3 x, y, z;
};

#endif
