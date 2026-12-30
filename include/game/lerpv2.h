#ifndef GAME_LERPV2_H
#define GAME_LERPV2_H
// 2D point linear interpolation.
#include "game/v2.h"
#include "game/mathutil.h"

// Interpolates x and y separately using the same t, allowing extrapolation beyond either endpoint.
inline V2C LerpV2(const V2& a, const V2& b, f32 t) {
    return V2C(Lerp(a.x, b.x, t), Lerp(a.y, b.y, t));
}

#endif
