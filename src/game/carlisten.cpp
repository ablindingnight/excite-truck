// Two listener registries: objects add themselves and get broadcast callbacks; car events are only
// forwarded for car-type objects. Called by: actseq, betarace, modeinl, obstacles, sphcoll, treehit.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/carbody.h"
#include "game/simplearray.h"

#include "game/carlisten.h"



FixedSimpleArray<IHitListener*, 16> gCarListeners;
FixedSimpleArray<IPickupListener*, 16> gRaceListeners;

extern "C" {

void AddCarListener(IHitListener* l) { gCarListeners.Push(l); }

void RemoveCarListener(IHitListener* l) { gCarListeners.Remove(l); }

void NotifyListenersObjectAdded(SurfBody* a) {
    for (int i = 0; i < gCarListeners.count; i++) {
        gCarListeners[i]->Added(a);
    }
}

void NotifyListenersObjectRemoved(SurfBody* a) {
    for (int i = 0; i < gCarListeners.count; i++) {
        gCarListeners[i]->Removed(a);
    }
}

void ProcessCarEvent(SurfBody* a, const RVec3* unused, CollVolume* body, const RVec3* b) {
    if (IsCar(body)) {
        CarBody* car = (CarBody*)body;
        s32 id = car->index;
        for (int i = 0; i < gCarListeners.count; i++) {
            gCarListeners[i]->Hit(a, id, b);
        }
    }
}

void AddRaceListener(IPickupListener* l) { gRaceListeners.Push(l); }

void RemoveRaceListener(IPickupListener* l) { gRaceListeners.Remove(l); }

void NotifyAllListeners(Body* a) {
    for (int i = 0; i < gRaceListeners.count; i++) {
        gRaceListeners[i]->Added(a);
    }
}

void NotifyObstacleRemoved(Body* a) {
    for (int i = 0; i < gRaceListeners.count; i++) {
        gRaceListeners[i]->Removed(a);
    }
}

void NotifyObstacleHitByCar(Body* a, int b) {
    for (int i = 0; i < gRaceListeners.count; i++) {
        gRaceListeners[i]->Hit(a, b);
    }
}

void NotifyObstacleImpulse(Body* a, const RVec3* b) {
    for (int i = 0; i < gRaceListeners.count; i++) {
        gRaceListeners[i]->Impulse(a, b);
    }
}

}  // extern "C"
