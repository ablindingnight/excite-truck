#ifndef GAME_SUNELEV_H
#define GAME_SUNELEV_H

// Minimum sun elevation angle constant (45 deg in radians; used by sky/shadow lighting).
#include "game/common.h"

#include "game/mathutil.h"
static const f32 kMinSunElevation = DegToRad(45.0f);

#endif
