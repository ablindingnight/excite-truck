#ifndef GAME_COLLISIONSOUND_H
#define GAME_COLLISIONSOUND_H
// Collision sounds (collisionsound.cpp): its functions, as it defines them.
#include "game/common.h"

class CollShape;
struct RVec3;

extern "C" {
void InitializeCollisionSoundManager();
void ResetCollisionSounds();
void ProcessCollisionResponse(CollShape* first, CollShape* second, const RVec3& position, const RVec3& inputA,
                              const RVec3& inputB, int kind);
void CollisionSoundWaterEntry(CollShape* shape, const RVec3* at, const RVec3* velocity);
void UninstallCollisionSoundHandlers();
}

#endif
