#ifndef GAME_WHEELSETUP_H
#define GAME_WHEELSETUP_H

#include "game/common.h"

// One wheel's suspension setup (CarSetup::wheels[4], car setup files). carsetup's defaults set radius to 0.3556 m
// (14 in); caruimod reads it as the wheel radius.
struct WheelSetup {
    // Subtracted from wheel radius for the preview and suspension positions. Resizing scales it from setupB.
    f32 rideHeight;      // offset 0x0
    // Spring rate, N/m: 400 lbf/in front and 250 rear, times the axle's "spring_factor" and the tweak spring factor.
    f32 spring;          // offset 0x4
    // Bump damping, N s/m: 130 lbf s/ft, times Chassis "bump_factor" (else shock_factor) and the tweak bump factor.
    f32 bump;            // offset 0x8
    // Rebound damping for one wheel. Front or rear factors can override the common factor before packing all four.
    f32 rebound;         // offset 0xC
    // Bump stop height converted from inches. Both setup and the bumpstop_height fallback use 11 inches.
    f32 bumpstopHeight;  // offset 0x10
    // Bump stop rate. Setup uses 600 lbf per inch, but a missing bumpstop_rate in the node gives zero.
    f32 bumpstopRate;    // offset 0x14
    // Wheel radius, m: 14 in by default, 2 after a file load, until CarBody::Init or CarUIModel::Load set the tire's.
    f32 radius;          // offset 0x18
    // Wheel contact stiffness, initially 2000 lbf per inch. Wheel anchor height subtracts load / stiffness.
    f32 contact_stiffness;           // offset 0x1C
    // Defaults to Lbf(600.0f / kFoot) on all four wheels. Physics packs the four values in wheel index order.
    f32 contact_damping;           // offset 0x20
};

#endif
