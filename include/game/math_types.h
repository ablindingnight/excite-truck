#ifndef GAME_MATH_TYPES_H
#define GAME_MATH_TYPES_H

// 3x3 matrix helpers (Mat3 from valvec3.h; Mat3FromEuler Y-X-Z defined in racing.cpp). Names unproven.
#include "game/valvec3.h"

typedef char Vec3Size12[sizeof(ValVec3) == 12 ? 1 : -1];
typedef char Mat3Size36[sizeof(Mat3) == 36 ? 1 : -1];

void Mat3FromEuler(Mat3* m, const ValVec3& r);
#include "game/mat3_inl.h"

#endif
