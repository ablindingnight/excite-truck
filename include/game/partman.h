// Create, share, update and draw particle effects for the race and menus.
#ifndef GAME_PARTMAN_H
#define GAME_PARTMAN_H

#include "game/common.h"
#include "game/plainvec.h"

struct PartParams;
struct PartSys;

void ResetParticleGlobals(void);
void SortParticleSystems(void);
void BeginMenuParticles(void);
void SortPartSystems(void);
void MenuParticlePreUpdate(f32 time);
void MenuParticlePostUpdate(void);
void ShutdownParticleManager(void);
void ResetParticleSystems(void);
void ParticlePreUpdate(void);
void ParticlePostUpdate(void);
void DrawParticleSystems(int );
PartSys* CreateParticleSystem(const PartParams* params, const char* name, const char* tex);
void DestroyParticleSystem(PartSys* sys);
PartSys* LoadParticleSystem(const char* name);
void ProcessPartSystemRelease(PartSys* sys);
void EmitParticles(PartSys* sys, const ValVec3* pos, const ValVec3* dir);
void EmitDustTrail(PartSys* sys, const ValVec3* pos, const ValVec3* dir, f32 alphaScale);
void EmitParticleTrail(PartSys* sys, const ValVec3* pos, const ValVec3* dir, f32 angVel);

extern u8 allow_particle_add;

#endif
