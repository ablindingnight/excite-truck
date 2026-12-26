#ifndef GAME_MTX34_H
#define GAME_MTX34_H
// A plain 3x4 matrix (rows of rotation + translation). No file includes this header.
#include "game/common.h"

struct Mtx34 {
    f32 m[3][4];
};

#endif
