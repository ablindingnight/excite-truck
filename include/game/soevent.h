#ifndef GAME_SOEVENT_H
#define GAME_SOEVENT_H
// Scripted hits on solid objects. See soevent.cpp for why the two sign events load but never fire.
#include "game/common.h"

class CarBody;
class StaticCollObject;

// phystask.cpp loads the table at race setup and releases the models at cleanup.
void LoadSoEvents(void);
void SoEventEnd(void);
// Each physics tick, even paused. No held effect to send in the US game.
void ReplayHeldEffects(void);
// sphcoll.cpp calls this for hits on enabled solids before the separate car event for those with a value node.
void HandleCarHitSObj(StaticCollObject* obj, const RVec3* pos, CarBody* car);

#endif
