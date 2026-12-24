#ifndef GAME_OBSTACLES_H
#define GAME_OBSTACLES_H
// obstacles.cpp's functions that other files call, as it defines them. Names are guesses.
#include "game/common.h"

class CollVolume;

extern "C" {
void SampleFenceRopes(void);
void InitObstacleParticles(void);
CollVolume* CreateTrackObstacle(void);
}

#endif
