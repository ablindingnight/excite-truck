#ifndef GAME_LERPV2_H
#define GAME_LERPV2_H
// The point a fraction t of the way from a to b. aicar, pickup, ringchal and tutorial carried identical copies;
// one definition (night lane B, 2026-12-09).
#include "game/v2.h"
#include "game/mathutil.h"

/* Helper name unproven */
inline V2C LerpV2(const V2& a, const V2& b, f32 t) {
    return V2C(Lerp(a.x, b.x, t), Lerp(a.y, b.y, t));
}

#endif
