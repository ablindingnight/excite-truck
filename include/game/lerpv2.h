#ifndef GAME_LERPV2_H
#define GAME_LERPV2_H
// 2D point linear interpolation (used by aicar, pickup, ringchal, and tutorial).
#include "game/v2.h"
#include "game/mathutil.h"

/* Helper name unproven */
inline V2C LerpV2(const V2& a, const V2& b, f32 t) {
    return V2C(Lerp(a.x, b.x, t), Lerp(a.y, b.y, t));
}

#endif
