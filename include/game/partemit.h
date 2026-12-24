#ifndef GAME_PARTEMIT_H
#define GAME_PARTEMIT_H

#include "game/rvec.h"

class CollVolume;

// Physics message 10 fires an emitter at this position and velocity.
struct Spawn {
    RVec3 pos;   // offset 0x0
    RVec3 vel;   // offset 0xC
    s16 slot;   // offset 0x18
    s32 id;     // offset 0x1C
};

extern "C" {
void InitializeParticleEffects(void);
void CleanupParticleEffects(void);
void ResetEmittersAndTints(void);
void UpdateParticleEmitters(void);
void DrawScreenTints(void);
s32 FindParticleIdByName(const char* name);
void AttachEffectEmitter(const char* name, CollVolume* obj);
}

#endif
