#ifndef GAME_SOEVENT_H
#define GAME_SOEVENT_H
// soevent.cpp's functions that other files use, as it defines them.
#include "game/common.h"

class CarBody;
class StaticCollObject;

extern "C" {
void LoadSoEvents(void);
void SoEventEnd(void);
void ReplayHeldEffects(void);
void HandleCarHitSObj(StaticCollObject* obj, const RVec3* pos, CarBody* car);
}

#endif
