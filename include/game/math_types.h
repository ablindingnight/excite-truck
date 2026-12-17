#ifndef GAME_MATH_TYPES_H
#define GAME_MATH_TYPES_H

// The helpers of the 3x3 matrix (Mat3, valvec3.h) that racing.cpp defines (Mat3FromEuler:
// Y, then X, then Z). One declaration for every unit (port ODR work, 2026-11-16). Names unproven.
#include "game/valvec3.h"

typedef char Vec3Size12[sizeof(ValVec3) == 12 ? 1 : -1];
typedef char Mat3Size36[sizeof(Mat3) == 36 ? 1 : -1];

void Mat3FromEuler(Mat3* m, const ValVec3& r);
#include "game/mat3_inl.h"

#endif
