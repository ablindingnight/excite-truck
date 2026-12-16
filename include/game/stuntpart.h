#ifndef GAME_STUNTPART_H
#define GAME_STUNTPART_H

#include "game/common.h"

// Physics message 15: the airborne car's trail strength and nosedive flag.
struct StuntPowerEv {
    s32 index;
    f32 power;
    u8 hold;
};

// Physics message 17: a spinning car and the direction of its spark trail.
struct StuntSparkEv {
    s32 index;
    bool flip;
};

#ifdef __cplusplus
extern "C" {
#endif

void ApplyStuntFog(int idx);
void DrawAllStuntParts(void);
void DrawMenuParticles(void);
void FreeStuntParts(void);
void FreeUIStuntEmitters(void);
void InitUIStuntEmitters(void);
void InitializeStuntEffects(void);
void ResetStuntParts(void);

void RestoreStuntFog(void);
void RestoreUIStuntFog(void);
void SetMenuParticleTimeStep(f32 t);
void SetStuntFog(f32 z, u32 color);
void UpdateMenuParticles(void);
void UpdateMenuStuntFloorEffect(f32* t, f32* out, u32* color, f32 dt);
void UpdateStuntParts(f32 dt);

#ifdef __cplusplus
}
#endif

#endif
