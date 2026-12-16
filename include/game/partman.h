// Particle system creation, updates, and drawing.
#ifndef GAME_PARTMAN_H
#define GAME_PARTMAN_H

#include "game/common.h"
#include "game/plainvec.h"

struct PartParams;
struct PartSys;

#ifdef __cplusplus
extern "C" {
#endif
void ResetParticleGlobals(void);
void SortParticleSystems(void);
void BeginMenuParticles(void);
void SortPartSystems(void);
void SetParticleTimeStep(f32 time);
void UpdateAllItems(void);
void InitParticleManager(void);
void ResetAllItems(void);
void ResetParticleTime(void);
void UpdateParticleSystems(void);
void DrawParticleSystems(int unused);
PartSys* CreateParticleSystem(const PartParams* params, const char* name, const char* tex);
void DestroyParticleSystem(PartSys* sys);
PartSys* LoadParticleSystem(const char* name);
void ProcessPartSystemRelease(PartSys* sys);
void EmitParticles(PartSys* sys, const ValVec3* pos, const ValVec3* dir);
void EmitDustTrail(PartSys* sys, const V3* pos, const V3* dir, f32 size);
void EmitParticleTrail(PartSys* sys, const ValVec3* pos, const ValVec3* dir, f32 angVel);
#ifdef __cplusplus
}
#endif

#endif
