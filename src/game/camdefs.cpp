// Camera defaults: resets a 0x64-byte parameter block to its defaults. Names are guesses.
#include <string.h>
#include "game/common.h"
#include "game/playerlook.h"
#include "game/moduletag.h"

// Clears p, then sets unk0 to 1 and every float to 1.0 except speed_limiter_offset, boost_top_speed and
// f3C..f48, which stay 0. (GetPlayerLook uses it when no valid saved look applies.)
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
