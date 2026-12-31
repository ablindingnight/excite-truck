// Two listener registries: objects add themselves and get broadcast callbacks; car events are only
// forwarded for car-type objects. Called by: actseq, betarace, obstacles, sphcoll, treehit.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/carbody.h"
#include "game/simplearray.h"

#include "game/carlisten.h"



FixedSimpleArray<IHitListener*, 16> gCarListeners;
FixedSimpleArray<IPickupListener*, 16> gRaceListeners;

// Appends without a capacity check to the 16 slots for surface additions, removals and car hits.
void AddCarListener(IHitListener* l) { gCarListeners.Push(l); }

// Drops the first matching surface listener, filling its slot with the last listener if needed.
void RemoveCarListener(IHitListener* l) { gCarListeners.Remove(l); }

// Passes the added surface body to each car listener in list order.
void NotifyListenersObjectAdded(SurfBody* a) {
    for (int i = 0; i < gCarListeners.count; i++) {
        gCarListeners[i]->Added(a);
    }
}

// Notifies each car listener of the removed surface body in list order.
void NotifyListenersObjectRemoved(SurfBody* a) {
    for (int i = 0; i < gCarListeners.count; i++) {
        gCarListeners[i]->Removed(a);
    }
}

// When body is a car, calls Hit(a, the car's index, b) on every car listener; other bodies are ignored.
void ProcessCarEvent(SurfBody* a, const RVec3* unused, CollVolume* body, const RVec3* b) {
    if (IsCar(body)) {
        CarBody* car = (CarBody*)body;
        s32 id = car->index;
        for (int i = 0; i < gCarListeners.count; i++) {
            gCarListeners[i]->Hit(a, id, b);
        }
    }
}

// Adds a listener for obstacle creation, removal, hits and impulses without checking the 16-slot limit.
void AddRaceListener(IPickupListener* l) { gRaceListeners.Push(l); }

// Removes one matching obstacle subscription by moving the last entry into any gap. Surface subscriptions stay intact.
void RemoveRaceListener(IPickupListener* l) { gRaceListeners.Remove(l); }

// Calls Added on every race listener.
void NotifyAllListeners(Body* a) {
    for (int i = 0; i < gRaceListeners.count; i++) {
        gRaceListeners[i]->Added(a);
    }
}

// Calls Removed on every race listener.
void NotifyObstacleRemoved(Body* a) {
    for (int i = 0; i < gRaceListeners.count; i++) {
        gRaceListeners[i]->Removed(a);
    }
}

// Calls Hit(a, b) on every race listener.
void NotifyObstacleHitByCar(Body* a, int b) {
    for (int i = 0; i < gRaceListeners.count; i++) {
        gRaceListeners[i]->Hit(a, b);
    }
}

// Calls Impulse(a, b) on every race listener.
void NotifyObstacleImpulse(Body* a, const RVec3* b) {
    for (int i = 0; i < gRaceListeners.count; i++) {
        gRaceListeners[i]->Impulse(a, b);
    }
}
