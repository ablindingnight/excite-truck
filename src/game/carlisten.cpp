// Two listener registries (0x801D0590-0x801D0BE4): objects add themselves and get broadcast
// callbacks; car events are only forwarded for car-type objects. Names are guesses.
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
        gCarListeners.data[i]->Added(a);
    }
}

void NotifyListenersObjectRemoved(SurfBody* a) {
    for (int i = 0; i < gCarListeners.count; i++) {
        gCarListeners.data[i]->Removed(a);
    }
}

void ProcessCarEvent(SurfBody* a, const RVec3* unused, CollVolume* body, const RVec3* b) {
    if (IsCar(body)) {
        CarBody* car = (CarBody*)body;
        s32 id = car->index;
        for (int i = 0; i < gCarListeners.count; i++) {
            gCarListeners.data[i]->Hit(a, id, b);
        }
    }
}

void AddRaceListener(IPickupListener* l) { gRaceListeners.Push(l); }

void RemoveRaceListener(IPickupListener* l) { gRaceListeners.Remove(l); }

void NotifyAllListeners(Body* a) {
    for (int i = 0; i < gRaceListeners.count; i++) {
        gRaceListeners.data[i]->Added(a);
    }
}

void NotifyObstacleRemoved(Body* a) {
    for (int i = 0; i < gRaceListeners.count; i++) {
        gRaceListeners.data[i]->Removed(a);
    }
}

void NotifyObstacleHitByCar(Body* a, int b) {
    for (int i = 0; i < gRaceListeners.count; i++) {
        gRaceListeners.data[i]->Hit(a, b);
    }
}

void NotifyObstacleImpulse(Body* a, const RVec3* b) {
    for (int i = 0; i < gRaceListeners.count; i++) {
        gRaceListeners.data[i]->Impulse(a, b);
    }
}

}  // extern "C"
