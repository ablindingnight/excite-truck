#ifndef GAME_MINWORLD_H
#define GAME_MINWORLD_H

struct CarSetup;
// The menu fills this pose directly. Its disabled track preview would supply the same fields from physics.
#include "game/common.h"
#include "game/gvec4.h"

// Truck pose, wheel heights and angles, model offset and velocities shared with the menu viewer.
struct MinWorldSlot {
    // Leaves the pose and wheel data for the caller to fill. The car menu uses the off-track setup path.
    MinWorldSlot(void) {}
    // The car's pose in the menu scene, from UpdateMinWorldSlots or InitializeCarSlotView; SetupMinWorldCar reads it.
    ValMatrix frame;  // offset 0x0
    // Setup puts an invalid slot on the ring. For a valid slot it reuses the frame three units above the terrain.
    u8 valid;              // offset 0x30
    // The menu clears this offset with the slot. Only the disabled track preview would store the model offset here.
    ValVec3 model_offset;           // offset 0x34
    // Wheel heights passed to SetPose. Only a live track scene limits each copied height to at most -12 inches.
    f32 wheelY[4];         // offset 0x40
    // Four wheel angles. Each step adds one turn, takes the remainder modulo a turn and writes it back to physics.
    GVec4 spin;            // offset 0x50
    // Mode 0 sets particle velocity to -30 mph along frame Z. The body velocity path needs a track flag never set here.
    ValVec3 vel;           // offset 0x60
    // The menu clears angular velocity with the slot. The disabled track preview would copy it from the body.
    ValVec3 avel;          // offset 0x6C
};

void ShutdownMinWorld(void);
void CreateMinWorldCar(void);
void ReleaseMinWorld(void);
void UpdateMinWorld(f32 dt);
void GetMinWorldSlot(int i, MinWorldSlot* out);
void SetupMinWorldCar(int i, const CarSetup* car);

#endif
