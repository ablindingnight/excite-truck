#ifndef GAME_MTX33_H
#define GAME_MTX33_H
// Mtx33 names the same three-row Mat3 as RMat33.
// Bone transforms and moving course objects use this spelling for rotations.

#include "types.h"
#include <math.h>
#include "game/valvec3.h"

// The element-named 3x3 of older units: the same class as Mat3 (rows x, y, z).
typedef Mat3 Mtx33;

#endif
