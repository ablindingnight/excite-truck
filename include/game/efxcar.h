#ifndef GAME_EFXCAR_H
#define GAME_EFXCAR_H

// Existing effects-manager snapshot shared with its real effect consumers.
// The field names come from the effect files that read them.
#include "game/common.h"

// One of four wheel snapshots in EfxCar. Skid effects check the surface,
// contact and compression.
struct EfxWheel {
    ValVec3 pos;      // offset 0x0, on the car
    ValVec3 world;    // offset 0xC, where it touches the ground
    ValVec3 normal;   // offset 0x18, of the ground there
    // Wheel spin, rad/s (the draw state's copy); terrain chunks and the dust, mud, water, sand, asphalt trails use it.
    f32 angular_speed;        // offset 0x24
    // The wheel's tire slip despite the name (CbWheel::comp, via the draw state); skids, chunks and trails test it.
    f32 compression;         // offset 0x28
    u32 flags;        // offset 0x2C (8: knocked off the car)
    u8 contact;       // offset 0x30: on the ground
    // Offsets a skid chunk by one model tire radius along a randomized upward and backward direction.
    f32 tire_radius;  // offset 0x34
    // Copied from groundH. Sparks and trails require contact and a surface index from 0 through 7.
    s32 surface;      // offset 0x38
};

// Per-frame snapshot of a car for the effects.
struct EfxCar {
    EfxCar(void);
    // The car model's frame, copied each effects update (UpdateEfxCarData); lights and particle effects place by it.
    ValMatrix m; // offset 0x0
    // Copied from the car draw state for ring fire placement and spark spawning.
    s16 hint;        // offset 0x30
    // The draw state's velocity, copied each effects update; effects emit along it.
    ValVec3 vel;     // offset 0x34
    // Direction of the draw velocity, zero when squared speed is at most FLT_EPSILON.
    ValVec3 dir;     // offset 0x40
    // Reentry sparks need at least 1.5 s minus float epsilon. Fog checks for blinking below 3 s except in Crush.
    f32 turbo_time_left;      // offset 0x4C
    // Car speed, m/s (the full velocity's length, via the draw state); boost fire, trails and splashes scale by it.
    f32 speed;       // offset 0x50
    // Each effects update copies the draw snapshot's drive throttle. No effect reads the copy.
    f32 drive_throttle;         // offset 0x54
    // Copies the first damage value unchanged. No US chassis enables the 0.01 minimum. Effects never read this copy.
    f32 damage;       // offset 0x58
    // Read by the smoke and fire effects. Shipped events never set 11 or 12; the ground fire manager stays null.
    s32 damage_state; // offset 0x5C
    // Unused copy. Brake above 0.1 without flag 0x20 sets flag 0x20000000 in the draw state, else 0x10000000.
    s32 model_flags;         // offset 0x60
    // A change since the last skid update resets all four skid slot types to -1 before the new serial is saved.
    s32 placement_serial;         // offset 0x64
    // Effects bits are 1 for active, 2 for all wheels grounded, 4 for impairment and 8 for damage. Bit 8 skips lights.
    u32 flags;       // offset 0x68
    // UpdateEfxCarData copies the model color here. No effect reads this copy.
    s32 i6C;         // offset 0x6C
    // Per-wheel snapshot (position, ground point and contact), copied from the draw state each effects update.
    EfxWheel wheels[4];  // offset 0x70
};

// One car in the list the effect callbacks get, nearest first.
struct EfxEntry {
    // The car's effects snapshot; SortEfxCars fills the list.
    EfxCar* car;  // offset 0x0
    // The car's slot in the effects array; rain splashes index gDropSources by it.
    s32 index;    // offset 0x4
    f32 dist;     // offset 0x8, to the nearest camera, squared
    // Cleared if any view of this car hides its body. Effects can also test distance separately.
    u8 active;    // offset 0xC
};
typedef void (*EfxCallback)(const EfxEntry* e, int n);

EfxCar* GetEfxCar(s32 i);
void RegisterEfxCallback(EfxCallback cb);

#endif
