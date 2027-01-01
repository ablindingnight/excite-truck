// Truck setup starts every driver with the same adjustments. The game never marks a driver's custom tuning as valid.
// These defaults leave mass, grip, tire slip and boost strength unchanged. They add nothing to the truck's normal
// or boost speed limit. Gate events skip the truck's normal limit altogether and keep the 1,000 mph default.
// Talks to: driver, carbody.
#include <string.h>
#include "game/common.h"
#include "game/playerlook.h"
#include "game/moduletag.h"

// Clear all 100 bytes and set the first byte to 1. The separate mark for valid custom tuning stays clear.
// Set all the floating-point values to 1 except the two speed adjustments and the four values after tire slip,
// which stay at zero.
void SetDefaultPlayerLook(PlayerLook* p) {
    memset(p, 0, sizeof(*p));
    p->unk0 = 1;
    p->speed_limiter_offset = 0.0f;
    p->boost_duration_factor = 1.0f;
    p->boost_top_speed = 0.0f;
    p->boost_heat_factor = 1.0f;
    p->boost_strength_factor = 1.0f;
    p->engine_power_factor = 1.0f;
    p->f1C = 1.0f;
    p->torque_rpm_factor = 1.0f;
    p->power_rpm_factor = 1.0f;
    p->mass_factor = 1.0f;
    p->f2C = 1.0f;
    p->gripFactorA = 1.0f;
    p->gripFactorB = 1.0f;
    p->tire_slip_factor = 1.0f;
    p->f3C = 0.0f;
    p->f40 = 0.0f;
    p->f44 = 0.0f;
    p->f48 = 0.0f;
    p->f4C = 1.0f;
    p->damage_tweak = 1.0f;
    p->environment_damage_factor = 1.0f;
    p->f58 = 1.0f;
    p->f5C = 1.0f;
    p->f60 = 1.0f;
}
