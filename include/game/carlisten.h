// Separate reports for fixed objects and movable obstacles.
#ifndef GAME_CARLISTEN_H
#define GAME_CARLISTEN_H

#include "game/common.h"

class Body;
class CollVolume;
class SurfBody;

// When a truck hits an enabled fixed object with a description, report the strength and direction of the impact.
class IHitListener {
public:
    virtual void Added(SurfBody* body) = 0;
    virtual void Removed(SurfBody* body) = 0;
    virtual void Hit(SurfBody* body, int car, const RVec3* impulse) = 0;
};

// Movable obstacles report truck hits separately from the point where a push landed.
class IPickupListener {
public:
    virtual void Added(Body* body) = 0;
    virtual void Removed(Body* body) = 0;
    virtual void Hit(Body* body, int car) = 0;
    virtual void Impulse(Body* body, const RVec3* point) = 0;
};

void AddCarListener(IHitListener* l);
void RemoveCarListener(IHitListener* l);
void NotifyListenersObjectAdded(SurfBody* a);
void NotifyListenersObjectRemoved(SurfBody* a);
void ProcessCarEvent(SurfBody* a, const RVec3* unused, CollVolume* body, const RVec3* b);
void AddRaceListener(IPickupListener* l);
void RemoveRaceListener(IPickupListener* l);
void NotifyAllListeners(Body* a);
void NotifyObstacleRemoved(Body* a);
void NotifyObstacleHitByCar(Body* a, int b);
void NotifyObstacleImpulse(Body* a, const RVec3* b);

#endif
