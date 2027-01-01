#ifndef GAME_COLLISIONSOUND_H
#define GAME_COLLISIONSOUND_H
// Physics calls these routines to handle collisions and manage crash sounds across race resets.
#include "game/common.h"

class CollShape;
struct RVec3;

void InitializeCollisionSoundManager();
void ResetCollisionSounds();
void ProcessCollisionResponse(CollShape* first, CollShape* second, const RVec3& position, const RVec3& impulse,
                              const RVec3& normal, int secondSurface);
void CollisionSoundWaterEntry(CollShape* shape, const RVec3* at, const RVec3* velocity);
void UninstallCollisionSoundHandlers();

#endif
