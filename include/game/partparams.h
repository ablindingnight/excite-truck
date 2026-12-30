#ifndef GAME_PARTPARAMS_H
#define GAME_PARTPARAMS_H
// Particle-system configuration (partman.cpp; field names from .val keys such as Max_particles and
// Spew_rate; used by fire, smoke, sparks, precip, stuntpart, trail, and waterpool).
#include "game/common.h"

// Particle system settings for emission, lifetime, motion, size and colour.
// InitializeTorchFire sets these up for gate fire.
struct PartParams {
    PartParams(void);
    void Load(ValueNode* node);
    // Draw routine index. 0 draws sprites, 1 uses animation frames and 2 uses spin and angular velocity.
    s32 type;          // offset 0x0
    // Number of slots allocated. The first add sets tail to 1. Later adds to a nonempty ring wrap it at capacity.
    s32 maxParticles;  // offset 0x4
    // Particles born before time minus maxLife expire. Its reciprocal scales age for drawing.
    f32 maxLife;       // offset 0x8
    // Added once per Update, even for an empty ring. The accumulator first spends at most one unit.
    f32 spewRate;      // offset 0xC
    // Random velocity range on each axis. The emission scale multiplies this term and the upward kick.
    ValVec3 spread;         // offset 0x10
    // Scales the direction component on each axis before the random velocity and upward kick are added.
    ValVec3 velScale;       // offset 0x1C
    // Added to Y velocity after the random spread. The emission scale multiplies this kick too.
    f32 upKick;        // offset 0x28
    // EmitSpinning adds a random offset from -angSpread to +angSpread. Add stores the result for type 2.
    f32 angSpread;     // offset 0x2C
    // Scales the vertical fall term. Drag changes the fall as well as the velocity damping.
    f32 gravity;       // offset 0x30
    // SetParams clamps the system's copy to 0 through 1 for both velocity damping and fall.
    f32 drag;          // offset 0x34
    // Random_init_rot defaults on. Type 0 randomizes rotation and type 2 spin. Off zeros only the selected member.
    u8 randomRot;      // offset 0x38
    // Far_distance defaults to 1 on load. Particle drawing divides squared distance by 1 + farDist * farDist.
    f32 farDist;       // offset 0x3C
    // Near_alpha sets the starting fade factor. Squared camera distance blends it toward 1.
    f32 nearAlpha;     // offset 0x40
    // One-based bucket number. Load defaults to 5 and the sort uses priority minus one in nine buckets.
    s32 priority;      // offset 0x44
    // DrawRotating uses half this value for the lighting applied to each vertex's red, green and blue.
    f32 shading;       // offset 0x48
    // Size_acceleration defaults to 0. Adds sizeAccel * age squared / 4 to half size before DrawRotating's 0.001 floor.
    f32 sizeAccel;     // offset 0x4C
    // Linear size change per unit of age. The draw routines halve the sum after adding acceleration.
    f32 sizeRamp;      // offset 0x50
    // Half this value gives the initial size before DrawRotating applies its minimum of 0.001.
    f32 sizeConst;     // offset 0x54
    // Change in alpha over one lifetime, before distance fade and the particle's alphaScale.
    f32 alphaRamp;     // offset 0x58
    // Alpha at birth before the distance fade, alphaScale and conversion to a byte.
    f32 alphaConst;    // offset 0x5C
    // Red change over one lifetime. Start and end colours give end.x minus start.x. A tint sets it to zero.
    f32 redRamp;       // offset 0x60
    // Red at birth before lighting. A tint override supplies this value and zeroes redRamp.
    f32 redConst;      // offset 0x64
    // Green change over one lifetime. Start and end colours give end.y minus start.y. A tint sets it to zero.
    f32 greenRamp;     // offset 0x68
    // Green at birth before lighting. A tint override supplies this value and zeroes greenRamp.
    f32 greenConst;    // offset 0x6C
    // Blue change over one lifetime. Start and end colours give end.z minus start.z. A tint sets it to zero.
    f32 blueRamp;      // offset 0x70
    // Blue at birth before lighting. A tint override supplies this value and zeroes blueRamp.
    f32 blueConst;     // offset 0x74
    // Change over one lifetime in the multiplier on angular velocity. The initial spin stays separate.
    f32 angRamp;       // offset 0x78
    // Initial multiplier on angular velocity. DrawRotating adds the starting angle separately.
    f32 angConst;      // offset 0x7C
    // Animation cycles per particle lifetime. The frame offset is truncated before wrapping.
    f32 animRamp;      // offset 0x80
    // Type 1 uses this count to size the frame grid. Animation wraps the frame number modulo this count.
    s32 frames;        // offset 0x84
    // For type 1, choose a random starting frame when set and frame zero otherwise.
    u8 randomFrame;    // offset 0x88
    // Fire and torch setups set this byte to 1. SetParams copies it with the record. No game code tests it separately.
    u8 unk89;          // offset 0x89
};

#endif
