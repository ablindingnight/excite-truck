// Sphere groups, static collision data, and collision queries.
#ifndef GAME_SPHCOLL_H
#define GAME_SPHCOLL_H

#include "game/common.h"

class RagdollShape;
struct SolGroup;
class SphereGroup;
class StaticCollObject;

extern "C" {
f32 CalculateContactImpulse(const RVec3* com, const RVec3* contact_velocity, const Mat3* iinv,
                            const RVec3* contact_point, const RVec3* normal, f32 mass, f32 restitution);
void ScaleSphereGroup(SphereGroup* group, f32 s);
void SetRagdollShapeParams(RagdollShape* ragdoll, f32 r, u32 a, u32 b);
SolGroup* LoadSolFile(const char* name);
void EnableAllStaticColl(SolGroup* group);
void NotifySolGroupAdded(SolGroup* group);
void SetStaticCollEnabled(StaticCollObject* obj, u32 enabled);
void NotifyStaticObjectRemoved(StaticCollObject* obj);
void LoadTrackMesh(void);
void UnloadTrackMesh(void);
int RaycastTrackMesh(const RVec3* from, const RVec3* dir, f32* t, RVec3* normal, s32* out);
extern u8 gSpringCarLiftEnabled;
}

#endif
