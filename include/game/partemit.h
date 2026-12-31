#ifndef GAME_PARTEMIT_H
#define GAME_PARTEMIT_H
// Declares the Spawn physics-event payload and track particle emitter / screen-tint lifecycle API.
// Implemented by partemit.cpp; used by actseq, betarace, efxman, mutphob, pathman, soevent, and treehit.

#include "game/rvec.h"

class CollVolume;

// Physics message 10 fires an emitter at this position and velocity.
struct Spawn {
    RVec3 pos;   // offset 0x0
    RVec3 vel;   // offset 0xC
    // Ground hint passed to the chunk system. A placed emitter supplies its own slot and gets it back after firing.
    s16 slot;   // offset 0x18
    // The effect (emitter definition) id; HandleEmitterSpawnEvent and FireEmitterInst look the emitter up by it.
    s32 id;     // offset 0x1C
};

void InitializeParticleEffects(void);
void CleanupParticleEffects(void);
void ResetEmittersAndTints(void);
void UpdateParticleEmitters(void);
void DrawScreenTints(void);
s32 FindEmbeddedEffectId(const char* name);
void AttachEffectEmitter(const char* name, CollVolume* obj);

#endif
