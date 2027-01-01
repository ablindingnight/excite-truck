#ifndef GAME_OBSTACLES_H
#define GAME_OBSTACLES_H
// Create track obstacles. Fence rope setup and sampling run but have no wobbling posts to join.
#include "game/common.h"

class CollVolume;

void SampleFenceRopes(void);
void InitObstacleParticles(void);
CollVolume* CreateTrackObstacle(void);

#endif
