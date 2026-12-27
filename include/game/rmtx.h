#ifndef GAME_RMTX_H
#define GAME_RMTX_H
// RMat33 is another name for Mat3. Rigid bodies use it for inverse inertia
// and flying debris uses it for rotation.

#include "game/rvec.h"

// A 3x3 matrix as three rows (rotations, inertia tensors).
typedef Mat3 RMat33;

#endif
