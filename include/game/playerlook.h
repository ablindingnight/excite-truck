#ifndef GAME_PLAYERLOOK_H
#define GAME_PLAYERLOOK_H

// Per-car engine/boost/speed tuning modifiers adjusted by race modes (used by carbody and gamemode).
#include "game/common.h"

// CarBody and cardmg.cpp use these vehicle settings for mass, grip, speed limits, boost and damage.
struct PlayerLook {
    u8 unk0;  // offset 0x0
    // Always adds zero to the chassis limit in mph. Zone events bypass the addition and keep the 1000 mph default.
    f32 speed_limiter_offset;  // offset 0x4
    // Always 1. Scales the base landing time before adding air time and the starting end of the drive boost blend.
    f32 boost_duration_factor;  // offset 0x8
    // Zero mph adjustment to the boost limit. Drive boost takes priority over the heat setting.
    f32 boost_top_speed;  // offset 0xC
    // Scale 1. Held boost adds heat only below 0.1s boost, 0.2s airtime and with near-zero damage and overheat time.
    f32 boost_heat_factor;  // offset 0x10
    // Always 1. Multiplies both the strength returned by GetBoostStrength and the separate heat boost term.
    f32 boost_strength_factor;  // offset 0x14
    // Stays at 1, so the torque curve gets a scale of 1.25. The Engine Power tuning control is unreachable.
    f32 engine_power_factor;  // offset 0x18
    f32 f1C;  // offset 0x1C
    // Always 1. The torque curve keeps the configured RPM where its low and high branches meet.
    f32 torque_rpm_factor;  // offset 0x20
    // Always 1. The power point stays at the setup RPM even when a separate multiplier changes peak power.
    f32 power_rpm_factor;  // offset 0x24
    // Always 1. The tweaked mass passes unchanged to the conversion from kilograms to the body descriptor's pounds.
    f32 mass_factor;  // offset 0x28
    f32 f2C;  // offset 0x2C
    // First half of the grip average. Its fixed 1 contributes half the grip left by the vehicle tweaks.
    f32 gripFactorA;  // offset 0x30
    // The second fixed 1 brings the grip multiplier to unity. The solver setup later takes 90 percent of that grip.
    f32 gripFactorB;  // offset 0x34
    // Leaves tire slip unchanged at scale 1. The tire force calculation uses one quarter of the resulting slip.
    f32 tire_slip_factor;  // offset 0x38
    f32 f3C;  // offset 0x3C
    f32 f40;  // offset 0x40
    f32 f44;  // offset 0x44
    f32 f48;  // offset 0x48
    f32 f4C;  // offset 0x4C
    // At or above -0.0001 this scales the mass-based damage factor. Below it the magnitude replaces the factor.
    f32 damage_tweak;  // offset 0x50
    // Fixed at 1. Noncar hits except kind 0x70 take the 0.4 scale before the tenfold US damage multiplier.
    f32 environment_damage_factor;  // offset 0x54
    f32 f58;  // offset 0x58
    f32 f5C;  // offset 0x5C
    f32 f60;  // offset 0x60
};
#endif
