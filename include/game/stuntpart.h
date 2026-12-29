#ifndef GAME_STUNTPART_H
#define GAME_STUNTPART_H
// Declares stunt particle event payloads (StuntPowerEv, StuntSparkEv), in-race/menu stunt emitters and fog controls.
// Implemented by stuntpart.cpp; used by carbody, carmodel, caruimod, and efxman.

#include "game/common.h"

// Physics message 15: the airborne car's trail strength and nosedive flag.
struct StuntPowerEv {
    s32 index;  // Car index into gStuntParts for the trail's power and hold.
    f32 power;  // Lean clamped to -1 through 1. Trail growth requires at least 0.35, a trigger and no hold.
    u8 hold;  // The nosedive flag makes the trail fade even when power reaches 0.35 and trig is set.
};

// Physics message 17: a spinning car and the direction of its spark trail.
struct StuntSparkEv {
    // Car index into gStuntParts. The spark and its direction go to the same entry.
    s32 index;
    bool flip;  // True for air_spin_direction 1. The spark draw negates the angle for both arcs.
};

void InitializeStuntEffects(void);
void FreeStuntParts(void);
void ResetStuntParts(void);
void UpdateStuntParts(f32 dt);
void DrawAllStuntParts(void);
void ApplyStuntFog(int idx);
void RestoreStuntFog(void);
void SetMenuParticleTimeStep(f32 t);
void UpdateMenuParticles(void);
void InitUIStuntEmitters(void);
void FreeUIStuntEmitters(void);
void DrawMenuParticles(void);
void UpdateMenuStuntFloorEffect(f32* t, f32* out, u32* color, f32 dt);
void SetStuntFog(f32 z, u32 color);
void RestoreUIStuntFog(void);
void EmitUIStuntSpin(const ValMatrix* frame, const ValVec3* vel, f32 radius_x, f32 radius_y, f32 radius_z);

#endif
