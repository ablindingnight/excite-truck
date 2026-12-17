#ifndef GAME_PARTEMIT_H
#define GAME_PARTEMIT_H

#include "game/rvec.h"

// Physics message 10 fires an emitter at this position and velocity.
struct Spawn {
    RVec3 pos;   // offset 0x0
    RVec3 vel;   // offset 0xC
    s16 slot;   // offset 0x18
    s32 id;     // offset 0x1C
};


#ifdef __cplusplus
extern "C" {
#endif
void CleanupParticleEffects(void);
void DrawScreenTints(void);
s32 FindParticleIdByName(const char* name);
void InitializeParticleEffects(void);
void ResetEmittersAndTints(void);
void UpdateParticleEmitters(void);
#ifdef __cplusplus
}
#endif

#endif
