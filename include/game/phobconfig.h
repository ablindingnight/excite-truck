#ifndef GAME_PHOBCONFIG_H
#define GAME_PHOBCONFIG_H

#include "game/common.h"

// A physics-object (phob) spawn configuration: mutphob's full layout; soevent's spawn events embed one.
struct PhobConfig {
    // Unused five-second lifetime for sign chunks. The US spawn definitions have no matching collision placements.
    f32 maxLife;    // offset 0x0
    // Mass passed to SetMass with the three inertia values. The default spring scales with mass times gravity.
    f32 mass;       // offset 0x4
    f32 mx;         // offset 0x8: inertia
    // Unused Y inertia of 750. Placement would convert pounds times square feet before taking its reciprocal.
    f32 my;         // offset 0xC
    // Unused Z inertia. Both sign spawns supply 750 for the local Z diagonal, but neither event occurs on US tracks.
    f32 mz;         // offset 0x10
    // Spring value passed to the collision shape. The fallback is 1.5 times the object's weight divided by 0.03.
    f32 spring;     // offset 0x14
    // Defaults to 1 and supplies CollShape::skin for all four shapes. The cube's separate friction factor is 1.
    f32 friction;   // offset 0x18
    // Surface ID from surf_type or 100 if absent. Used for the shape and for hits applied to spawned chunks.
    s32 surf;       // offset 0x1C
    // Defaults on, but both unused sign spawns inherit ground_test off. Their shapes would skip ground collision.
    u8 groundTest;  // offset 0x20
    s32 effect;     // offset 0x24: hit effect, <= 0 = none
    // Selects the chunk's collision shape and is copied to the chunk. Hinged and ordinary tubes use different lengths.
    s32 kind;       // offset 0x28
    f32 a;          // offset 0x2C: rad (sphere, tube, hinged) or len (cube)
    f32 b;          // offset 0x30: len (tube) or hit (hinged)
};

#endif
