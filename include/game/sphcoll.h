// sphcoll.cpp's calls for other files (what collides with what: its top comment): the contact impulse (corners.cpp),
// track.sol loading (physcol, trackobj) and object enabling (physcol, soevent, mutphob), and the track mesh: no
// track.msh ships, so RaycastTrackMesh never hits. gSpringCarLiftEnabled (1, never changed) gates springcar.cpp's lift.
#ifndef GAME_SPHCOLL_H
#define GAME_SPHCOLL_H

#include "game/common.h"

class RagdollShape;
struct SolGroup;
class SphereGroup;
class StaticCollObject;

f32 CalculateContactImpulse(const RVec3* com, const RVec3* contact_velocity, const Mat3* iinv,
                            const RVec3* contact_point, const RVec3* normal, f32 mass, f32 restitution);
SolGroup* LoadSolFile(const char* name);
void EnableAllStaticColl(SolGroup* group);
void NotifySolGroupAdded(SolGroup* group);
void SetStaticCollEnabled(StaticCollObject* obj, u32 enabled);
void LoadTrackMesh(void);
void UnloadTrackMesh(void);
int RaycastTrackMesh(const RVec3* from, const RVec3* dir, f32* t, RVec3* normal, s32* out);
extern u8 gSpringCarLiftEnabled;

#endif
