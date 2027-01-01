// Reports truck collisions and changes to the fixed objects and movable obstacles on the course.
// When a truck hits an enabled fixed object with a description, the report gives the truck number
// and the strength and direction of the impact. The tree system checks whether a struck tree can shake.
// It also looks for newly created obstacles that a tree can drop when hit.
// In Excite Race, Versus and Tutorial the game checks new movable obstacles for pickups.
// In those modes, an undamaged player truck can activate a terrain morph by hitting its fixed trigger
// when the trigger is ready. A hit on a movable obstacle can collect a pickup if the player truck is
// still racing and undamaged. Both checks stop accepting hits once the current Tutorial task is complete.
// Runs but does nothing: the tree and race systems ignore reports of fixed objects appearing or disappearing,
// movable obstacles disappearing and the points where movable obstacles were pushed.
// Talks to: sphcoll, obstacles, treehit, betarace, actseq.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/carbody.h"
#include "game/simplearray.h"

#include "game/carlisten.h"



FixedSimpleArray<IHitListener*, 16> gCarListeners;
FixedSimpleArray<IPickupListener*, 16> gRaceListeners;

// Add a recipient for reports about fixed objects. The game reserves room for 16 recipients
// and adds each one without checking whether the list is full.
void AddCarListener(IHitListener* l) { gCarListeners.Push(l); }

// Remove the first matching recipient of fixed object reports. If a gap remains, fill it with the last recipient.
void RemoveCarListener(IHitListener* l) { gCarListeners.Remove(l); }

// Report a new fixed object in the current list order.
void NotifyListenersObjectAdded(SurfBody* a) {
    for (int i = 0; i < gCarListeners.count; i++) {
        gCarListeners[i]->Added(a);
    }
}

// Report the removal of a fixed object in the current list order.
void NotifyListenersObjectRemoved(SurfBody* a) {
    for (int i = 0; i < gCarListeners.count; i++) {
        gCarListeners[i]->Removed(a);
    }
}

// For a truck hit, report the truck number and the strength and direction of the impact.
// Leave out the contact point. Ignore hits by other objects.
void ProcessCarEvent(SurfBody* a, const RVec3* unused, CollVolume* body, const RVec3* b) {
    if (IsCar(body)) {
        CarBody* car = (CarBody*)body;
        s32 id = car->index;
        for (int i = 0; i < gCarListeners.count; i++) {
            gCarListeners[i]->Hit(a, id, b);
        }
    }
}

// Add a recipient for reports about movable obstacles. The game reserves room for 16 recipients
// and adds each one without checking whether the list is full.
void AddRaceListener(IPickupListener* l) { gRaceListeners.Push(l); }

// Remove the first match from the movable obstacle list and fill any gap with its last recipient.
void RemoveRaceListener(IPickupListener* l) { gRaceListeners.Remove(l); }

// Report a newly created movable obstacle.
void NotifyAllListeners(Body* a) {
    for (int i = 0; i < gRaceListeners.count; i++) {
        gRaceListeners[i]->Added(a);
    }
}

// Report a movable obstacle being removed.
void NotifyObstacleRemoved(Body* a) {
    for (int i = 0; i < gRaceListeners.count; i++) {
        gRaceListeners[i]->Removed(a);
    }
}

// Report which truck hit the obstacle.
void NotifyObstacleHitByCar(Body* a, int b) {
    for (int i = 0; i < gRaceListeners.count; i++) {
        gRaceListeners[i]->Hit(a, b);
    }
}

// Pass on where the obstacle was pushed. The strength of the push is not sent.
void NotifyObstacleImpulse(Body* a, const RVec3* b) {
    for (int i = 0; i < gRaceListeners.count; i++) {
        gRaceListeners[i]->Impulse(a, b);
    }
}
