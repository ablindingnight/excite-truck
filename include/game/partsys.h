#ifndef GAME_PARTSYS_H
#define GAME_PARTSYS_H

#include "game/partparams.h"

struct PartSys;
extern "C" {
PartSys* CreateParticleSystem(const PartParams* params, const void* owner, const char* texture);
void DestroyParticleSystem(PartSys* system);
void EmitParticles(PartSys* system, const ValVec3* position, const ValVec3* velocity);
void EmitParticleTrail(PartSys* system, const ValVec3* position, const ValVec3* velocity, f32 angularVelocity);
}

#endif
