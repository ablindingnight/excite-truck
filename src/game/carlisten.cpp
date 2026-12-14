// Two listener registries (0x801D0590-0x801D0BE4): objects add themselves and get broadcast
// callbacks; car events are only forwarded for car-type objects. Names are guesses.
#include "game/common.h"
#include "game/moduletag.h"
#include "game/carbody.h"
#include "game/arrayref.h"

class CarListener {
public:
    virtual void OnA(int a);                  // 0x8
    virtual void OnB(int a);                  // 0xC
    virtual void OnCar(int a, s32 id, int b);  // 0x10
};

class RaceListener {
public:
    virtual void OnA(int a);         // 0x8
    virtual void OnB(int a);         // 0xC
    virtual void OnC(int a, int b);  // 0x10
    virtual void OnD(int a, int b);  // 0x14
};

struct CarListenerList : ArrayRef<CarListener*> {
    CarListenerList(void) : ArrayRef<CarListener*>(storage, 16) {}
    void Remove(CarListener* v) {
        int i = Find(v);
        if (i != -1) {
            RemoveAt(i);
        }
    }
    CarListener* storage[16];
};

struct RaceListenerList : ArrayRef<RaceListener*> {
    RaceListenerList(void) : ArrayRef<RaceListener*>(storage, 16) {}
    void Remove(RaceListener* v) {
        int i = Find(v);
        if (i != -1) {
            RemoveAt(i);
        }
    }
    RaceListener* storage[16];
};

CarListenerList gCarListeners;
RaceListenerList gRaceListeners;

extern "C" {

void AddCarListener(CarListener* l) { *gCarListeners.Next() = l; }

void RemoveCarListener(CarListener* l) { gCarListeners.Remove(l); }

void NotifyListenersObjectAdded(int a) {
    for (int i = 0; i < gCarListeners.count; i++) {
        gCarListeners.data[i]->OnA(a);
    }
}

void NotifyListenersObjectRemoved(int a) {
    for (int i = 0; i < gCarListeners.count; i++) {
        gCarListeners.data[i]->OnB(a);
    }
}

void ProcessCarEvent(int a, int unused, CarBody* car, int b) {
    if (IsCar(car)) {
        s32 id = car->index;
        for (int i = 0; i < gCarListeners.count; i++) {
            gCarListeners.data[i]->OnCar(a, id, b);
        }
    }
}

void AddRaceListener(RaceListener* l) { *gRaceListeners.Next() = l; }

void RemoveRaceListener(RaceListener* l) { gRaceListeners.Remove(l); }

void NotifyAllListeners(int a) {
    for (int i = 0; i < gRaceListeners.count; i++) {
        gRaceListeners.data[i]->OnA(a);
    }
}

void NotifyObstacleRemoved(int a) {
    for (int i = 0; i < gRaceListeners.count; i++) {
        gRaceListeners.data[i]->OnB(a);
    }
}

void NotifyObstacleHitByCar(int a, int b) {
    for (int i = 0; i < gRaceListeners.count; i++) {
        gRaceListeners.data[i]->OnC(a, b);
    }
}

void NotifyObstacleImpulse(int a, int b) {
    for (int i = 0; i < gRaceListeners.count; i++) {
        gRaceListeners.data[i]->OnD(a, b);
    }
}

}  // extern "C"
